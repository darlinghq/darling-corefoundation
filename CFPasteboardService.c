#if !defined(__ppc__) /* the pasteboard (10.13 and later) is built on libdispatch and blocks */
/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// The service side of CFPasteboard: the request handler shared with the in-process store, and the pboard service
// loop (the daemon binary only calls __CFPasteboardRunService). The service answers clients over XPC, and clients
// without XPC over the Mach transport of CFPasteboardMach.h; the requests of both go through the same handler.
//
// The service answers every client that can reach its name: in Darling's container the job runs as root while the
// user's processes do not, and the container has a single user, so the peer's user says nothing about whether it
// may share the pasteboards. Every request field is checked for type and size before it is used; the store
// enforces the limits on names, flavors and data again.

#include "CFPasteboardProtocol.h"
#include "CFPasteboardMach.h"
#include <CoreFoundation/CFString.h>
#include <CoreFoundation/CFSet.h>
#include <CoreFoundation/CFDictionary.h>
#include <CoreFoundation/CFURL.h>
#include <CoreFoundation/CFNumber.h>
#include <Block.h>
#include <mach/notify.h>
#include <servers/bootstrap.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define PROMISE_TIMEOUT_SECONDS 10

static CFStringRef copyStringArg(xpc_object_t request, const char *key, size_t maxBytes) {
	xpc_object_t value = xpc_dictionary_get_value(request, key);
	if (value == NULL || xpc_get_type(value) != XPC_TYPE_STRING) return NULL;
	size_t length = xpc_string_get_length(value);
	if (length == 0 || length > maxBytes) return NULL;
	return CFStringCreateWithBytes(kCFAllocatorSystemDefault, (const UInt8 *)xpc_string_get_string_ptr(value), length, kCFStringEncodingUTF8, false);
}

static bool getUInt(xpc_object_t request, const char *key, uint64_t *out) {
	xpc_object_t value = xpc_dictionary_get_value(request, key);
	if (value == NULL || xpc_get_type(value) != XPC_TYPE_UINT64) return false;
	*out = xpc_uint64_get_value(value);
	return true;
}

static bool getInt(xpc_object_t request, const char *key, int64_t *out) {
	xpc_object_t value = xpc_dictionary_get_value(request, key);
	if (value == NULL || xpc_get_type(value) != XPC_TYPE_INT64) return false;
	*out = xpc_int64_get_value(value);
	return true;
}

static bool getBool(xpc_object_t request, const char *key) {
	xpc_object_t value = xpc_dictionary_get_value(request, key);
	return value != NULL && xpc_get_type(value) == XPC_TYPE_BOOL && xpc_bool_get_value(value);
}

static xpc_object_t statusReply(CFPasteboardStatus status) {
	xpc_object_t reply = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_int64(reply, CFPB_KEY_STATUS, status);
	return reply;
}

// Reads the flavor data of a request into a no-copy CFData; *present tells whether the request carried data at all.
// Returns false if the request is malformed.
static bool getDataArg(xpc_object_t request, CFDataRef *out, bool *present) {
	xpc_object_t value = xpc_dictionary_get_value(request, CFPB_KEY_DATA);
	*out = NULL;
	*present = value != NULL;
	if (value == NULL) return true;
	if (xpc_get_type(value) != XPC_TYPE_DATA) return false;
	size_t length = xpc_data_get_length(value);
	if (length > CFPB_MAX_FLAVOR_DATA) return false;
	*out = CFDataCreateWithBytesNoCopy(kCFAllocatorSystemDefault, length ? xpc_data_get_bytes_ptr(value) : (const UInt8 *)"", (CFIndex)length, kCFAllocatorNull);
	return *out != NULL;
}

static CFPasteboardStatus readDataForRequest(CFPBStore *store, CFStringRef name, CFPasteboardItemID item, CFStringRef flavor,
		bool useNativeKey, uint64_t generation, CFDataRef *data, CFPBPromiseInfo *promise) {
	if (useNativeKey) return _CFPBStoreReadNativeFlavor(store, name, generation, (CFIndex)item, flavor, data, promise);
	return _CFPBStoreReadFlavor(store, name, item, flavor, NULL, NULL, data, promise);
}

static xpc_object_t dataReply(CFPasteboardStatus status, uint64_t generation, CFDataRef data) {
	xpc_object_t reply = statusReply(status);
	xpc_dictionary_set_uint64(reply, CFPB_KEY_COUNT, generation);
	if (status == kCFPasteboardSuccess && data != NULL)
		xpc_dictionary_set_data(reply, CFPB_KEY_DATA, CFDataGetBytePtr(data), (size_t)CFDataGetLength(data));
	return reply;
}

static void replyData(CFPBStore *store, CFPBClient client, CFStringRef name, CFPasteboardItemID item, CFStringRef flavor,
		bool resolve, bool useNativeKey, uint64_t generation, const CFPBServiceHooks *hooks, void (^complete)(xpc_object_t reply)) {
	CFDataRef data = NULL;
	CFPBPromiseInfo promise = {0};
	CFPasteboardStatus status = readDataForRequest(store, name, item, flavor, useNativeKey, generation, &data, &promise);
	if (status != kCFPasteboardSuccess || data != NULL) {
		complete(dataReply(status, promise.generation, data));
		if (data != NULL) CFRelease(data);
		return;
	}

	// A promised flavor has no data until its owner supplies it.
	CFPBClient owner = promise.owner;
	if (!resolve || owner == NULL) {
		complete(dataReply(owner == NULL ? kCFPasteboardNoProvider : kCFPasteboardSuccess, promise.generation, NULL));
		return;
	}
	if (owner == client || hooks == NULL || hooks->askOwner == NULL) {
		xpc_object_t reply = dataReply(kCFPasteboardSuccess, promise.generation, NULL);
		xpc_dictionary_set_bool(reply, CFPB_KEY_SELF, true);
		xpc_dictionary_set_uint64(reply, CFPB_KEY_ITEM, promise.item);
		if (promise.token != 0) xpc_dictionary_set_uint64(reply, CFPB_KEY_PROMISE_TOKEN, promise.token);
		complete(reply);
		return;
	}

	CFRetain(name);
	CFRetain(flavor);
	hooks->askOwner(owner, name, promise.item, flavor, promise.token, ^(CFPasteboardStatus askStatus) {
		CFDataRef resolved = NULL;
		CFPBPromiseInfo current = {0};
		CFPasteboardStatus got = readDataForRequest(store, name, item, flavor, useNativeKey, generation, &resolved, &current);
		if (got == kCFPasteboardSuccess && (resolved == NULL || (promise.token != 0 &&
			(askStatus != kCFPasteboardSuccess || current.generation != promise.generation)))) got = kCFPasteboardNoProvider;
		complete(dataReply(got, current.generation, resolved));
		if (resolved != NULL) CFRelease(resolved);
		CFRelease(name);
		CFRelease(flavor);
	});
}

void _CFPBServiceHandle(CFPBStore *store, CFPBClient client, xpc_object_t request, const CFPBServiceHooks *hooks,
		void (^complete)(xpc_object_t reply)) {
	int64_t op;
	if (xpc_get_type(request) != XPC_TYPE_DICTIONARY || !getInt(request, CFPB_KEY_OP, &op) || op < 0 || op >= CFPB_OP_LAST) {
		complete(statusReply(kCFPasteboardInvalid));
		return;
	}

	if (op == CFPB_OP_HELLO) {
		complete(statusReply(kCFPasteboardSuccess));
		return;
	}
	if (op == CFPB_OP_UNIQUE) {
		CFStringRef name = NULL;
		CFPasteboardStatus status = _CFPBStoreCreateUnique(store, client, &name);
		xpc_object_t reply = statusReply(status);
		if (status == kCFPasteboardSuccess) {
			char buffer[CFPB_MAX_NAME_BYTES + 1];
			if (CFStringGetCString(name, buffer, sizeof(buffer), kCFStringEncodingUTF8)) xpc_dictionary_set_string(reply, CFPB_KEY_NAME_RESULT, buffer);
			CFRelease(name);
		}
		complete(reply);
		return;
	}

	CFStringRef name = copyStringArg(request, CFPB_KEY_NAME, CFPB_MAX_NAME_BYTES);
	if (name == NULL) {
		complete(statusReply(kCFPasteboardInvalid));
		return;
	}

	CFStringRef flavor = NULL;
	uint64_t item = 0;
	CFDataRef data = NULL;
	xpc_object_t reply = NULL;
	CFPasteboardStatus status = kCFPasteboardInvalid;
	bool async = false;

	switch (op) {
		case CFPB_OP_OPEN:
			status = _CFPBStoreOpen(store, name);
			reply = statusReply(status);
			break;
		case CFPB_OP_RELEASE:
			status = _CFPBStoreReleaseUnique(store, name, client);
			reply = statusReply(status);
			break;
		case CFPB_OP_BEGIN: {
			uint64_t count = 0;
			CFPBClient previous = NULL;
			status = _CFPBStoreBegin(store, name, client, &count, &previous);
			reply = statusReply(status);
			if (status == kCFPasteboardSuccess) {
				xpc_dictionary_set_uint64(reply, CFPB_KEY_COUNT, count);
				xpc_dictionary_set_bool(reply, CFPB_KEY_PREVIOUS_SELF, previous == client);
				if (previous != NULL && previous != client && hooks != NULL && hooks->ownerLost != NULL) hooks->ownerLost(previous, name, count);
				if (hooks != NULL && hooks->changed != NULL) hooks->changed(client, name, count, getBool(request, CFPB_KEY_HOST));
			}
			break;
		}
		case CFPB_OP_INFO: {
			uint64_t count = 0;
			CFIndex items = 0;
			CFPBClient owner = NULL;
			status = _CFPBStoreGetInfo(store, name, &count, &items, &owner);
			reply = statusReply(status);
			if (status == kCFPasteboardSuccess) {
				CFIndex left = 0;
				_CFPBStorePromisesLeft(store, name, &left);
				xpc_dictionary_set_uint64(reply, CFPB_KEY_COUNT, count);
				xpc_dictionary_set_int64(reply, CFPB_KEY_ITEMS, items);
				xpc_dictionary_set_int64(reply, CFPB_KEY_LEFT, left);
				xpc_dictionary_set_bool(reply, CFPB_KEY_OWNED, owner != NULL && owner == client);
			}
			break;
		}
		case CFPB_OP_ITEM_AT: {
			int64_t index;
			CFPasteboardItemID id = 0;
			if (!getInt(request, CFPB_KEY_INDEX, &index)) break;
			status = _CFPBStoreItemAt(store, name, (CFIndex)index, &id);
			reply = statusReply(status);
			if (status == kCFPasteboardSuccess) xpc_dictionary_set_uint64(reply, CFPB_KEY_ITEM, id);
			break;
		}
		case CFPB_OP_ADD_ITEM: {
			CFPasteboardItemID id = 0;
			status = _CFPBStoreAddItem(store, name, client, &id);
			reply = statusReply(status);
			if (status == kCFPasteboardSuccess) {
				xpc_dictionary_set_uint64(reply, CFPB_KEY_ITEM, id);
				uint64_t count = 0;
				if (hooks != NULL && hooks->changed != NULL && _CFPBStoreGetInfo(store, name, &count, NULL, NULL) == kCFPasteboardSuccess) {
					hooks->changed(client, name, count, getBool(request, CFPB_KEY_HOST));
				}
			}
			break;
		}
		case CFPB_OP_FLAVORS: {
			CFArrayRef types = NULL;
			if (!getUInt(request, CFPB_KEY_ITEM, &item)) break;
			status = _CFPBStoreCopyFlavors(store, name, item, &types);
			reply = statusReply(status);
			if (status == kCFPasteboardSuccess) {
				xpc_object_t array = xpc_array_create(NULL, 0);
				for (CFIndex i = 0; i < CFArrayGetCount(types); ++i) {
					char buffer[CFPB_MAX_FLAVOR_BYTES + 1];
					if (CFStringGetCString(CFArrayGetValueAtIndex(types, i), buffer, sizeof(buffer), kCFStringEncodingUTF8)) xpc_array_set_string(array, XPC_ARRAY_APPEND, buffer);
				}
				xpc_dictionary_set_value(reply, CFPB_KEY_FLAVORS, array);
				xpc_release(array);
				CFRelease(types);
			}
			break;
		}
		case CFPB_OP_FLAVOR_INFO: {
			uint32_t flags = 0;
			flavor = copyStringArg(request, CFPB_KEY_FLAVOR, CFPB_MAX_FLAVOR_BYTES);
			if (flavor == NULL || !getUInt(request, CFPB_KEY_ITEM, &item)) break;
			Boolean promised = false;
			status = _CFPBStoreGetFlavor(store, name, item, flavor, &flags, &promised, NULL);
			reply = statusReply(status);
			if (status == kCFPasteboardSuccess) {
				xpc_dictionary_set_uint64(reply, CFPB_KEY_FLAGS, flags);
				xpc_dictionary_set_bool(reply, CFPB_KEY_PROMISED, promised);
			}
			break;
		}
		case CFPB_OP_NEXT_FLAVOR: {
			uint64_t generation;
			int64_t itemPosition, flavorPosition;
			if (!getUInt(request, CFPB_KEY_COUNT, &generation) ||
					!getInt(request, CFPB_KEY_INDEX, &itemPosition) ||
					!getInt(request, CFPB_KEY_FLAVOR_INDEX, &flavorPosition) ||
					itemPosition < 0 || itemPosition > CFPB_MAX_ITEMS ||
					flavorPosition < 0 || flavorPosition > CFPB_MAX_FLAVORS) break;
			CFIndex itemIndex = (CFIndex)itemPosition;
			CFIndex flavorIndex = (CFIndex)flavorPosition;
			CFIndex itemKey = 0;
			uint32_t flags = 0;
			status = _CFPBStoreNextFlavor(store, name, generation, &itemIndex, &flavorIndex, &itemKey, &flavor, &data, &flags);
			reply = statusReply(status);
			if (flavor != NULL) {
				char buffer[CFPB_MAX_FLAVOR_BYTES + 1];
				if (CFStringGetCString(flavor, buffer, sizeof(buffer), kCFStringEncodingUTF8)) {
					xpc_dictionary_set_string(reply, CFPB_KEY_FLAVOR, buffer);
					xpc_dictionary_set_int64(reply, CFPB_KEY_INDEX, itemIndex);
					xpc_dictionary_set_int64(reply, CFPB_KEY_FLAVOR_INDEX, flavorIndex);
					xpc_dictionary_set_uint64(reply, CFPB_KEY_ITEM, (uint64_t)itemKey);
					xpc_dictionary_set_bool(reply, CFPB_KEY_NATIVE_KEY, true);
					xpc_dictionary_set_uint64(reply, CFPB_KEY_FLAGS, flags);
					if (data != NULL)
						xpc_dictionary_set_data(reply, CFPB_KEY_DATA, CFDataGetBytePtr(data), (size_t)CFDataGetLength(data));
				}
			}
			break;
		}
		case CFPB_OP_COPY_ITEMS_AND_FLAVORS: {
			int64_t requestedGeneration;
			if (!getInt(request, CFPB_KEY_GENERATION, &requestedGeneration)) break;
			uint64_t observedGeneration = 0;
			CFArrayRef keys = NULL, types = NULL;
			status = _CFPBStoreCopyItemsAndFlavors(store, name, requestedGeneration, &observedGeneration, &keys, &types);
			reply = statusReply(status);
			xpc_dictionary_set_uint64(reply, CFPB_KEY_COUNT, observedGeneration);
			if (status != kCFPasteboardSuccess) break;

			xpc_object_t items = xpc_array_create(NULL, 0);
			xpc_object_t flavors = xpc_array_create(NULL, 0);
			for (CFIndex i = 0; i < CFArrayGetCount(types); ++i) {
				int64_t key;
				char buffer[CFPB_MAX_FLAVOR_BYTES + 1];
				if (!CFNumberGetValue(CFArrayGetValueAtIndex(keys, i), kCFNumberSInt64Type, &key) ||
						!CFStringGetCString(CFArrayGetValueAtIndex(types, i), buffer, sizeof(buffer), kCFStringEncodingUTF8)) {
					xpc_dictionary_set_int64(reply, CFPB_KEY_STATUS, kCFPasteboardInvalid);
					break;
				}
				xpc_object_t number = xpc_int64_create(key);
				xpc_array_append_value(items, number);
				xpc_release(number);
				xpc_array_set_string(flavors, XPC_ARRAY_APPEND, buffer);
			}
			if (xpc_array_get_count(flavors) == (size_t)CFArrayGetCount(types)) {
				xpc_dictionary_set_value(reply, CFPB_KEY_ITEM_KEYS, items);
				xpc_dictionary_set_value(reply, CFPB_KEY_FLAVORS, flavors);
			}
			xpc_release(items);
			xpc_release(flavors);
			CFRelease(keys);
			CFRelease(types);
			break;
		}
		case CFPB_OP_DATA:
		case CFPB_OP_COPY_NATIVE: {
			bool useNativeKey = op == CFPB_OP_COPY_NATIVE;
			uint64_t generation = 0;
			flavor = copyStringArg(request, CFPB_KEY_FLAVOR, CFPB_MAX_FLAVOR_BYTES);
			if (flavor == NULL || !getUInt(request, CFPB_KEY_ITEM, &item)) break;
			if (useNativeKey && !getUInt(request, CFPB_KEY_COUNT, &generation)) break;
			replyData(store, client, name, item, flavor, getBool(request, CFPB_KEY_RESOLVE), useNativeKey, generation, hooks, complete);
			async = true;
			break;
		}
		case CFPB_OP_SET:
		case CFPB_OP_SET_NATIVE: {
			uint64_t flags = 0;
			bool present;
			flavor = copyStringArg(request, CFPB_KEY_FLAVOR, CFPB_MAX_FLAVOR_BYTES);
			if (flavor == NULL || !getUInt(request, CFPB_KEY_ITEM, &item) || !getUInt(request, CFPB_KEY_FLAGS, &flags) || flags > UINT32_MAX) break;
			if (!getDataArg(request, &data, &present)) break;
			bool promised = getBool(request, CFPB_KEY_PROMISED);
			CFPBFlavorWrite write = { .usesNativeKey = op == CFPB_OP_SET_NATIVE };
			if (write.usesNativeKey && !getUInt(request, CFPB_KEY_COUNT, &write.generation)) break;
			if (write.usesNativeKey && promised &&
				(!getUInt(request, CFPB_KEY_PROMISE_TOKEN, &write.promiseToken) || write.promiseToken == 0)) break;
			Boolean promisesLeft = false;
			uint64_t count = 0;
			status = _CFPBStoreWriteFlavor(store, name, client, item, flavor, data, (uint32_t)flags, promised, &count, &promisesLeft, &write);
			reply = statusReply(status);
			xpc_dictionary_set_uint64(reply, CFPB_KEY_COUNT, count);
			if (write.replacedPromiseToken != 0)
				xpc_dictionary_set_uint64(reply, CFPB_KEY_PROMISE_TOKEN, write.replacedPromiseToken);
			xpc_dictionary_set_int64(reply, CFPB_KEY_LEFT, promisesLeft ? 1 : 0);
			if (status == kCFPasteboardSuccess && hooks != NULL && hooks->changed != NULL) hooks->changed(client, name, count, getBool(request, CFPB_KEY_HOST));
			break;
		}
		case CFPB_OP_SUBSCRIBE:
			if (hooks != NULL && hooks->subscribe != NULL) hooks->subscribe(client, name);
			status = kCFPasteboardSuccess;
			reply = statusReply(status);
			break;
		case CFPB_OP_SET_LOCATION: {
			CFStringRef text = copyStringArg(request, CFPB_KEY_LOCATION, 8192);
			if (text == NULL) break;
			CFURLRef url = CFURLCreateWithString(kCFAllocatorSystemDefault, text, NULL);
			CFRelease(text);
			if (url == NULL) break;
			status = _CFPBStoreSetPasteLocation(store, name, url);
			CFRelease(url);
			reply = statusReply(status);
			break;
		}
		case CFPB_OP_GET_LOCATION: {
			CFURLRef url = NULL;
			status = _CFPBStoreCopyPasteLocation(store, name, &url);
			reply = statusReply(status);
			if (url != NULL) {
				CFStringRef text = CFURLGetString(url);
				char buffer[8193];
				if (text != NULL && CFStringGetCString(text, buffer, sizeof(buffer), kCFStringEncodingUTF8)) xpc_dictionary_set_string(reply, CFPB_KEY_LOCATION, buffer);
				CFRelease(url);
			}
			break;
		}
	}

	if (flavor != NULL) CFRelease(flavor);
	if (data != NULL) CFRelease(data);
	CFRelease(name);
	if (!async) complete(reply != NULL ? reply : statusReply(kCFPasteboardInvalid));
}

// ---- the service loop ----

static CFPBStore *serviceStore;
static dispatch_queue_t serviceQueue;
static CFMutableDictionaryRef serviceSubscribers;   // board name -> set of subscribed clients (serviceQueue only)
static CFPBServiceHooks serviceHooks;

// ---- the Mach transport (CFPasteboardMach.h), for clients without XPC ----

// The client of a request over the Mach transport: its push port, of which the service keeps one send right
typedef struct {
	mach_port_t port;
} MachPeer;

static CFMutableDictionaryRef machPeers;   // port name -> MachPeer * (serviceQueue only)
static mach_port_t machNotifyPort;         // where the dead-name notifications of the push ports arrive

static bool isMachPeer(CFPBClient client) {
	if (machPeers == NULL || client == NULL) return false;
	return CFDictionaryGetValue(machPeers, (const void *)(uintptr_t)((MachPeer *)client)->port) == client;
}

// The integers the protocol has as uint64 (CFPasteboardProtocol.h); the others are int64
static bool keyIsUnsigned(const char *key) {
	return strcmp(key, CFPB_KEY_ITEM) == 0 || strcmp(key, CFPB_KEY_COUNT) == 0 ||
		strcmp(key, CFPB_KEY_FLAGS) == 0 || strcmp(key, CFPB_KEY_PROMISE_TOKEN) == 0;
}

static void addToXPC(const void *key, const void *value, void *context) {
	xpc_object_t dictionary = context;
	char name[64];
	if (CFGetTypeID(key) != CFStringGetTypeID() || !CFStringGetCString(key, name, sizeof(name), kCFStringEncodingUTF8)) return;
	CFTypeID type = CFGetTypeID(value);
	if (type == CFStringGetTypeID()) {
		CFIndex size = CFStringGetMaximumSizeForEncoding(CFStringGetLength(value), kCFStringEncodingUTF8) + 1;
		char *text = malloc(size);
		if (text != NULL && CFStringGetCString(value, text, size, kCFStringEncodingUTF8)) xpc_dictionary_set_string(dictionary, name, text);
		free(text);
	} else if (type == CFDataGetTypeID()) {
		xpc_dictionary_set_data(dictionary, name, CFDataGetLength(value) ? CFDataGetBytePtr(value) : (const UInt8 *)"", (size_t)CFDataGetLength(value));
	} else if (type == CFBooleanGetTypeID()) {
		xpc_dictionary_set_bool(dictionary, name, CFBooleanGetValue(value));
	} else if (type == CFNumberGetTypeID()) {
		int64_t number = 0;
		CFNumberGetValue(value, kCFNumberSInt64Type, &number);
		if (keyIsUnsigned(name)) xpc_dictionary_set_uint64(dictionary, name, (uint64_t)number);
		else xpc_dictionary_set_int64(dictionary, name, number);
	} else if (type == CFArrayGetTypeID()) {
		xpc_object_t array = xpc_array_create(NULL, 0);
		for (CFIndex i = 0; i < CFArrayGetCount(value); ++i) {
			CFTypeRef element = CFArrayGetValueAtIndex(value, i);
			char text[CFPB_MAX_FLAVOR_BYTES + 1];
			if (CFGetTypeID(element) == CFStringGetTypeID() && CFStringGetCString(element, text, sizeof(text), kCFStringEncodingUTF8)) xpc_array_set_string(array, XPC_ARRAY_APPEND, text);
		}
		xpc_dictionary_set_value(dictionary, name, array);
		xpc_release(array);
	}
}

// A request of the Mach transport as the XPC dictionary the handler takes
static xpc_object_t createXPCFromCF(CFDictionaryRef dictionary) {
	xpc_object_t result = xpc_dictionary_create(NULL, NULL, 0);
	CFDictionaryApplyFunction(dictionary, addToXPC, result);
	return result;
}

// A reply or a push of the handler as the dictionary of the Mach transport
static CFDictionaryRef createCFFromXPC(xpc_object_t dictionary) {
	CFMutableDictionaryRef result = CFDictionaryCreateMutable(kCFAllocatorSystemDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	xpc_dictionary_apply(dictionary, ^bool(const char *key, xpc_object_t value) {
		CFTypeRef converted = NULL;
		xpc_type_t type = xpc_get_type(value);
		if (type == XPC_TYPE_STRING) {
			converted = CFStringCreateWithCString(kCFAllocatorSystemDefault, xpc_string_get_string_ptr(value), kCFStringEncodingUTF8);
		} else if (type == XPC_TYPE_DATA) {
			converted = CFDataCreate(kCFAllocatorSystemDefault, xpc_data_get_bytes_ptr(value), (CFIndex)xpc_data_get_length(value));
		} else if (type == XPC_TYPE_BOOL) {
			converted = CFRetain(xpc_bool_get_value(value) ? kCFBooleanTrue : kCFBooleanFalse);
		} else if (type == XPC_TYPE_INT64 || type == XPC_TYPE_UINT64) {
			int64_t number = type == XPC_TYPE_INT64 ? xpc_int64_get_value(value) : (int64_t)xpc_uint64_get_value(value);
			converted = CFNumberCreate(kCFAllocatorSystemDefault, kCFNumberSInt64Type, &number);
		} else if (type == XPC_TYPE_ARRAY) {
			CFMutableArrayRef array = CFArrayCreateMutable(kCFAllocatorSystemDefault, 0, &kCFTypeArrayCallBacks);
			for (size_t i = 0; i < xpc_array_get_count(value); ++i) {
				xpc_object_t entry = xpc_array_get_value(value, i);
				CFTypeRef element = NULL;
				if (xpc_get_type(entry) == XPC_TYPE_STRING) {
					element = CFStringCreateWithCString(kCFAllocatorSystemDefault, xpc_string_get_string_ptr(entry), kCFStringEncodingUTF8);
				} else if (xpc_get_type(entry) == XPC_TYPE_INT64) {
					int64_t number = xpc_int64_get_value(entry);
					element = CFNumberCreate(kCFAllocatorSystemDefault, kCFNumberSInt64Type, &number);
				}
				if (element != NULL) {
					CFArrayAppendValue(array, element);
					CFRelease(element);
				}
			}
			converted = array;
		}
		CFStringRef name = CFStringCreateWithCString(kCFAllocatorSystemDefault, key, kCFStringEncodingUTF8);
		if (name != NULL && converted != NULL) CFDictionarySetValue(result, name, converted);
		if (name != NULL) CFRelease(name);
		if (converted != NULL) CFRelease(converted);
		return true;
	});
	return result;
}

// Sends a push to a client of the Mach transport, with a reply port or without
static kern_return_t machPush(CFPBClient client, xpc_object_t message, mach_port_t replyPort) {
	CFDictionaryRef dictionary = createCFFromXPC(message);
	kern_return_t kr = _CFPBMachSend(((MachPeer *)client)->port, CFPB_MACH_MSGID_PUSH, dictionary, replyPort);
	CFRelease(dictionary);
	return kr;
}

// Asks a client of the Mach transport to keep a promise; done(status) once, on serviceQueue
static void machAskOwner(CFPBClient owner, xpc_object_t message, void (^done)(CFPasteboardStatus status)) {
	mach_port_t replyPort = MACH_PORT_NULL;
	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &replyPort) != KERN_SUCCESS) {
		done(kCFPasteboardNoProvider);
		return;
	}
	if (machPush(owner, message, replyPort) != MACH_MSG_SUCCESS) {
		mach_port_mod_refs(mach_task_self(), replyPort, MACH_PORT_RIGHT_RECEIVE, -1);
		done(kCFPasteboardNoProvider);
		return;
	}
	dispatch_source_t source = dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_RECV, replyPort, 0, serviceQueue);
	if (source == NULL) {
		mach_port_mod_refs(mach_task_self(), replyPort, MACH_PORT_RIGHT_RECEIVE, -1);
		done(kCFPasteboardNoProvider);
		return;
	}
	__block bool finished = false;
	void (^finish)(CFPasteboardStatus) = Block_copy(^(CFPasteboardStatus status) {
		if (finished) return;
		finished = true;
		dispatch_source_cancel(source);
		done(status);
	});
	dispatch_source_set_event_handler(source, ^{
		union {
			mach_msg_header_t header;
			uint8_t bytes[1024];
		} buffer;
		if (mach_msg(&buffer.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof(buffer), replyPort, 0, MACH_PORT_NULL) != MACH_MSG_SUCCESS) return;
		int64_t status = kCFPasteboardNoProvider;
		CFDictionaryRef answer = NULL;
		if (buffer.header.msgh_id == CFPB_MACH_MSGID_PUSH + CFPB_MACH_MSGID_REPLY_OFFSET && _CFPBMachConsume(&buffer.header, &answer, NULL)) {
			CFNumberRef number = CFDictionaryGetValue(answer, CFSTR(CFPB_KEY_STATUS));
			if (number != NULL && CFGetTypeID(number) == CFNumberGetTypeID()) CFNumberGetValue(number, kCFNumberSInt64Type, &status);
			CFRelease(answer);
		} else if (buffer.header.msgh_id != CFPB_MACH_MSGID_PUSH + CFPB_MACH_MSGID_REPLY_OFFSET) {
			mach_msg_destroy(&buffer.header);
		}
		finish((CFPasteboardStatus)status);
	});
	dispatch_source_set_cancel_handler(source, ^{
		mach_port_mod_refs(mach_task_self(), replyPort, MACH_PORT_RIGHT_RECEIVE, -1);
		dispatch_release(source);
	});
	dispatch_resume(source);
	// a stuck or dead owner must not hold a reader up for ever
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, PROMISE_TIMEOUT_SECONDS * NSEC_PER_SEC), serviceQueue, ^{
		finish(kCFPasteboardNoProvider);
		Block_release(finish);
	});
}

// The client named by the push port of a request (whose send right it takes), or NULL
static MachPeer *machPeerFor(mach_port_t port) {
	if (port == MACH_PORT_NULL) return NULL;
	if (machPeers == NULL) machPeers = CFDictionaryCreateMutable(kCFAllocatorSystemDefault, 0, NULL, NULL);
	MachPeer *peer = (MachPeer *)CFDictionaryGetValue(machPeers, (const void *)(uintptr_t)port);
	if (peer != NULL) {
		// one send right per client: the name got a reference for this request's right
		mach_port_deallocate(mach_task_self(), port);
		return peer;
	}
	mach_port_t previous = MACH_PORT_NULL;
	if (mach_port_request_notification(mach_task_self(), port, MACH_NOTIFY_DEAD_NAME, 0, machNotifyPort, MACH_MSG_TYPE_MAKE_SEND_ONCE, &previous) != KERN_SUCCESS) {
		// already gone
		mach_port_deallocate(mach_task_self(), port);
		return NULL;
	}
	if (previous != MACH_PORT_NULL) mach_port_deallocate(mach_task_self(), previous);
	peer = malloc(sizeof(*peer));
	if (peer == NULL) return NULL;
	peer->port = port;
	CFDictionarySetValue(machPeers, (const void *)(uintptr_t)port, peer);
	return peer;
}

static void subscribersRemove(CFPBClient client);

static void machPeerGone(mach_port_t name) {
	MachPeer *peer = machPeers ? (MachPeer *)CFDictionaryGetValue(machPeers, (const void *)(uintptr_t)name) : NULL;
	if (peer != NULL) {
		_CFPBStoreClientGone(serviceStore, peer);
		subscribersRemove(peer);
		CFDictionaryRemoveValue(machPeers, (const void *)(uintptr_t)name);
		free(peer);
	}
	// the dead name has a reference for the right the service kept and one for the notification
	mach_port_urefs_t references = 0;
	if (mach_port_get_refs(mach_task_self(), name, MACH_PORT_RIGHT_DEAD_NAME, &references) == KERN_SUCCESS && references > 0) {
		mach_port_mod_refs(mach_task_self(), name, MACH_PORT_RIGHT_DEAD_NAME, -(mach_port_delta_t)references);
	}
}

static void machHandleRequest(mach_msg_header_t *header) {
	mach_port_t replyPort = header->msgh_remote_port;
	mach_msg_id_t msgid = header->msgh_id;
	CFDictionaryRef dictionary = NULL;
	mach_port_t port = MACH_PORT_NULL;
	if (msgid != CFPB_MACH_MSGID_REQUEST) {
		mach_msg_destroy(header);
		return;
	}
	if (!_CFPBMachConsume(header, &dictionary, &port)) return;
	MachPeer *peer = machPeerFor(port);
	xpc_object_t request = createXPCFromCF(dictionary);
	CFRelease(dictionary);
	if (peer == NULL) {
		// a request that does not name its client
		xpc_object_t reply = statusReply(kCFPasteboardInvalid);
		CFDictionaryRef answer = createCFFromXPC(reply);
		_CFPBMachReply(replyPort, msgid, answer);
		CFRelease(answer);
		xpc_release(reply);
		xpc_release(request);
		return;
	}
	_CFPBServiceHandle(serviceStore, peer, request, &serviceHooks, ^(xpc_object_t result) {
		CFDictionaryRef answer = createCFFromXPC(result);
		_CFPBMachReply(replyPort, msgid, answer);
		CFRelease(answer);
		xpc_release(result);
	});
	xpc_release(request);
}

// Takes every message waiting on the port
static void machDrain(mach_port_t port, void (^handler)(mach_msg_header_t *message)) {
	union {
		mach_msg_header_t header;
		uint8_t bytes[1024];
	} buffer;
	for (;;) {
		kern_return_t kr = mach_msg(&buffer.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof(buffer), port, 0, MACH_PORT_NULL);
		if (kr == MACH_RCV_TOO_LARGE) continue;
		if (kr != MACH_MSG_SUCCESS) break;
		handler(&buffer.header);
	}
}

static void machStart(void) {
	mach_port_t service = MACH_PORT_NULL;
	if (bootstrap_check_in(bootstrap_port, CFPB_MACH_SERVICE_NAME, &service) != KERN_SUCCESS) return;
	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &machNotifyPort) != KERN_SUCCESS) return;
	dispatch_source_t notifications = dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_RECV, machNotifyPort, 0, serviceQueue);
	dispatch_source_set_event_handler(notifications, ^{
		machDrain(machNotifyPort, ^(mach_msg_header_t *message) {
			if (message->msgh_id == MACH_NOTIFY_DEAD_NAME) machPeerGone(((mach_dead_name_notification_t *)message)->not_port);
			else mach_msg_destroy(message);
		});
	});
	dispatch_resume(notifications);
	dispatch_source_t requests = dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_RECV, service, 0, serviceQueue);
	dispatch_source_set_event_handler(requests, ^{
		machDrain(service, ^(mach_msg_header_t *message) {
			machHandleRequest(message);
		});
	});
	dispatch_resume(requests);
}

// Forgets a client that is gone as a subscriber
static void subscribersRemove(CFPBClient client) {
	if (serviceSubscribers == NULL) return;
	CFIndex n = CFDictionaryGetCount(serviceSubscribers);
	const void **sets = malloc((n ? n : 1) * sizeof(void *));
	if (sets == NULL) return;
	CFDictionaryGetKeysAndValues(serviceSubscribers, NULL, sets);
	for (CFIndex i = 0; i < n; ++i) CFSetRemoveValue((CFMutableSetRef)sets[i], client);
	free(sets);
}

static void serviceStart(xpc_connection_t listener) {
	serviceHooks.askOwner = Block_copy(^(CFPBClient owner, CFStringRef name, CFPasteboardItemID item, CFStringRef flavor,
			uint64_t token, void (^done)(CFPasteboardStatus)) {
		xpc_connection_t ownerConnection = (xpc_connection_t)owner;
		xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
		xpc_dictionary_set_int64(message, CFPB_KEY_OP, CFPB_OP_PUSH_RESOLVE);
		char buffer[CFPB_MAX_NAME_BYTES + 1];
		if (CFStringGetCString(name, buffer, sizeof(buffer), kCFStringEncodingUTF8)) xpc_dictionary_set_string(message, CFPB_KEY_NAME, buffer);
		if (CFStringGetCString(flavor, buffer, sizeof(buffer), kCFStringEncodingUTF8)) xpc_dictionary_set_string(message, CFPB_KEY_FLAVOR, buffer);
		xpc_dictionary_set_uint64(message, CFPB_KEY_ITEM, item);
		if (token != 0) xpc_dictionary_set_uint64(message, CFPB_KEY_PROMISE_TOKEN, token);
		if (isMachPeer(owner)) {
			machAskOwner(owner, message, done);
			xpc_release(message);
			return;
		}
		__block bool finished = false;
		void (^finish)(CFPasteboardStatus) = ^(CFPasteboardStatus status) {
			if (!finished) {
				finished = true;
				done(status);
			}
		};
		xpc_connection_send_message_with_reply(ownerConnection, message, serviceQueue, ^(xpc_object_t answer) {
			int64_t status = kCFPasteboardNoProvider;
			if (xpc_get_type(answer) == XPC_TYPE_DICTIONARY) getInt(answer, CFPB_KEY_STATUS, &status);
			finish((CFPasteboardStatus)status);
		});
		xpc_release(message);
		// a stuck or dead owner must not hold a reader up for ever
		dispatch_after(dispatch_time(DISPATCH_TIME_NOW, PROMISE_TIMEOUT_SECONDS * NSEC_PER_SEC), serviceQueue, ^{
			finish(kCFPasteboardNoProvider);
		});
	});
	serviceHooks.ownerLost = Block_copy(^(CFPBClient previous, CFStringRef name, uint64_t nextGeneration) {
		xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
		xpc_dictionary_set_int64(message, CFPB_KEY_OP, CFPB_OP_PUSH_OWNER_LOST);
		xpc_dictionary_set_uint64(message, CFPB_KEY_COUNT, nextGeneration);
		char buffer[CFPB_MAX_NAME_BYTES + 1];
		if (CFStringGetCString(name, buffer, sizeof(buffer), kCFStringEncodingUTF8)) xpc_dictionary_set_string(message, CFPB_KEY_NAME, buffer);
		if (isMachPeer(previous)) machPush(previous, message, MACH_PORT_NULL);
		else xpc_connection_send_message((xpc_connection_t)previous, message);
		xpc_release(message);
	});

	serviceHooks.subscribe = Block_copy(^(CFPBClient client, CFStringRef name) {
		if (serviceSubscribers == NULL) serviceSubscribers = CFDictionaryCreateMutable(kCFAllocatorSystemDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		CFMutableSetRef set = (CFMutableSetRef)CFDictionaryGetValue(serviceSubscribers, name);
		if (set == NULL) {
			set = CFSetCreateMutable(kCFAllocatorSystemDefault, 0, NULL);
			CFDictionarySetValue(serviceSubscribers, name, set);
			CFRelease(set);
		}
		CFSetAddValue(set, client);
	});
	serviceHooks.changed = Block_copy(^(CFPBClient origin, CFStringRef name, uint64_t count, bool host) {
		CFSetRef set = serviceSubscribers ? CFDictionaryGetValue(serviceSubscribers, name) : NULL;
		if (set == NULL) return;
		CFIndex n = CFSetGetCount(set);
		const void **peers = malloc((n ? n : 1) * sizeof(void *));
		if (peers == NULL) return;
		CFSetGetValues(set, peers);
		char buffer[CFPB_MAX_NAME_BYTES + 1];
		if (CFStringGetCString(name, buffer, sizeof(buffer), kCFStringEncodingUTF8)) {
			for (CFIndex i = 0; i < n; ++i) {
				if (peers[i] == origin) continue;
				xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
				xpc_dictionary_set_int64(message, CFPB_KEY_OP, CFPB_OP_PUSH_CHANGED);
				xpc_dictionary_set_string(message, CFPB_KEY_NAME, buffer);
				xpc_dictionary_set_uint64(message, CFPB_KEY_COUNT, count);
				xpc_dictionary_set_bool(message, CFPB_KEY_HOST, host);
				if (isMachPeer((CFPBClient)peers[i])) machPush((CFPBClient)peers[i], message, MACH_PORT_NULL);
				else xpc_connection_send_message((xpc_connection_t)peers[i], message);
				xpc_release(message);
			}
		}
		free(peers);
	});

	xpc_connection_set_event_handler(listener, ^(xpc_object_t event) {
		if (xpc_get_type(event) != XPC_TYPE_CONNECTION) return;
		xpc_connection_t peer = event;
		// Every process that can reach the service name may use it: in Darling's container, whose single user is the
		// host user, launchd runs the job as root while the user's processes are not, so the user of a peer says
		// nothing about whether it may share the pasteboards.
		xpc_retain(peer);
		xpc_connection_set_target_queue(peer, serviceQueue);
		xpc_connection_set_event_handler(peer, ^(xpc_object_t message) {
			if (xpc_get_type(message) == XPC_TYPE_DICTIONARY) {
				// the answer may be sent after this handler returned (promises), so the request outlives it
				xpc_retain(message);
				_CFPBServiceHandle(serviceStore, peer, message, &serviceHooks, ^(xpc_object_t result) {
					xpc_object_t answer = xpc_dictionary_create_reply(message);
					if (answer == NULL) {
						xpc_release(result);
						xpc_release(message);
						return;
					}
					xpc_dictionary_apply(result, ^bool(const char *key, xpc_object_t value) {
						xpc_dictionary_set_value(answer, key, value);
						return true;
					});
					xpc_connection_send_message(peer, answer);
					xpc_release(answer);
					xpc_release(result);
					xpc_release(message);
				});
			} else if (message == XPC_ERROR_CONNECTION_INVALID) {
				// the client is gone (the connection is invalid for good after this)
				_CFPBStoreClientGone(serviceStore, peer);
				subscribersRemove(peer);
				// libxpc may still touch the connection for a reply it was waiting for (a promise the service asked the
				// peer to keep) when the connection became invalid, and releasing it at once left the service with a
				// freed object (it crashed). The connection is given up a little later, by when such replies are done.
				dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 3 * PROMISE_TIMEOUT_SECONDS * NSEC_PER_SEC), serviceQueue, ^{
					xpc_release(peer);
				});
			}
		});
		xpc_connection_resume(peer);
	});
	xpc_connection_resume(listener);
}

static void serviceSetup(void) {
	serviceQueue = dispatch_queue_create("com.apple.pasteboard.service", DISPATCH_QUEUE_SERIAL);
	// A change count that does not repeat across restarts of the service, so a client's remembered count is never
	// mistaken for a current one.
	serviceStore = _CFPBStoreCreate((uint64_t)time(NULL));
}

void __CFPasteboardRunService(void) {
	serviceSetup();
	xpc_connection_t listener = xpc_connection_create_mach_service(CFPB_SERVICE_NAME, serviceQueue, XPC_CONNECTION_MACH_SERVICE_LISTENER);
	if (listener == NULL) exit(1);
	serviceStart(listener);
	// and for the clients without XPC
	dispatch_sync(serviceQueue, ^{
		machStart();
	});
	dispatch_main();
}

xpc_endpoint_t __CFPasteboardStartInProcessService(void) {
	serviceSetup();
	xpc_connection_t listener = xpc_connection_create(NULL, serviceQueue);
	serviceStart(listener);
	return xpc_endpoint_create(listener);
}
#endif /* !defined(__ppc__) */
