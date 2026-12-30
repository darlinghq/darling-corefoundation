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

// Client side of CFPasteboard (see CFPasteboard_Private.h). Every operation is one request to a board store, built
// as a message that the store's handler (CFPasteboardService.c) answers. The store is either the user's pboard
// service, reached over its Mach service, or an in-process store (only when no service answers); which one a
// pasteboard uses is decided when it is created. Code without XPC (the ppc slice) reaches the service over the plain Mach
// transport of CFPasteboardMach.h, and has no in-process store. The promise providers are kept here, in the process that made the promises: the service asks the owner
// to resolve a promise when another process reads it.

#include "CFPasteboardProtocol.h"
#include "CFOnce.h"
#include "CFPasteboardMach.h"
#include <CoreFoundation/CFRuntime.h>
#include <CoreFoundation/CFDictionary.h>
#include <CoreFoundation/CFString.h>
#if CFPB_USE_MACH_TRANSPORT
#include <servers/bootstrap.h>
#else
#include <Block.h>
#endif
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

const CFStringRef kCFPasteboardGeneral = CFSTR("Apple CFPasteboard general");
const CFStringRef kCFPasteboardFind = CFSTR("Apple CFPasteboard find");
const CFStringRef __kCFPasteboardDrag = CFSTR("Apple CFPasteboard drag");

struct __CFPasteboard {
	CFRuntimeBase _base;
	CFStringRef name;
	Boolean remote;     // the board lives in the service
	Boolean bridged;    // a host bridge mirrors it
};

// ---- the promise provider of this process, per board ----

typedef struct {
	CFPasteboardRef pasteboard;   // retained
	uint64_t changeCount;
	CFPasteboardProviderCallbacks callbacks;
	void *info;
	Boolean allProvidedSent;
	uint32_t references;          // the table's and one per provider call that runs; under gLock
} ProviderEntry;

static pthread_mutex_t gLock = PTHREAD_MUTEX_INITIALIZER;
static CFMutableDictionaryRef gProviders;   // name -> ProviderEntry *
static Boolean gBridgeRegistered;
static CFPasteboardHostBridgeCallbacks gBridge;

// ---- messages ----

// A request or a reply: an XPC dictionary, or over the Mach transport (CFPasteboardMach.h) a CFDictionary with the
// same keys
#if CFPB_USE_MACH_TRANSPORT
typedef CFMutableDictionaryRef CFPBMessage;

static CFPBMessage msgCreate(void) {
	return CFDictionaryCreateMutable(kCFAllocatorSystemDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
}

static void msgRelease(CFPBMessage message) {
	CFRelease(message);
}

static void msgSet(CFPBMessage message, const char *key, CFTypeRef value) {
	CFStringRef name = CFStringCreateWithCString(kCFAllocatorSystemDefault, key, kCFStringEncodingUTF8);
	if (name != NULL && value != NULL) CFDictionarySetValue(message, name, value);
	if (name != NULL) CFRelease(name);
	if (value != NULL) CFRelease(value);
}

static CFTypeRef msgGet(CFPBMessage message, const char *key, CFTypeID type) {
	CFStringRef name = CFStringCreateWithCString(kCFAllocatorSystemDefault, key, kCFStringEncodingUTF8);
	CFTypeRef value = name != NULL ? CFDictionaryGetValue(message, name) : NULL;
	if (name != NULL) CFRelease(name);
	return value != NULL && CFGetTypeID(value) == type ? value : NULL;
}

static void msgSetInt(CFPBMessage message, const char *key, int64_t value) {
	msgSet(message, key, CFNumberCreate(kCFAllocatorSystemDefault, kCFNumberSInt64Type, &value));
}

// (a property list has signed integers: the service reads the value back as an unsigned one)
static void msgSetUInt(CFPBMessage message, const char *key, uint64_t value) {
	msgSetInt(message, key, (int64_t)value);
}

static void msgSetBool(CFPBMessage message, const char *key, bool value) {
	msgSet(message, key, CFRetain(value ? kCFBooleanTrue : kCFBooleanFalse));
}

static void msgSetString(CFPBMessage message, const char *key, const char *value) {
	msgSet(message, key, CFStringCreateWithCString(kCFAllocatorSystemDefault, value, kCFStringEncodingUTF8));
}

static void msgSetData(CFPBMessage message, const char *key, const void *bytes, size_t length) {
	msgSet(message, key, CFDataCreate(kCFAllocatorSystemDefault, bytes, (CFIndex)length));
}

static int64_t msgGetInt(CFPBMessage message, const char *key) {
	int64_t value = 0;
	CFNumberRef number = msgGet(message, key, CFNumberGetTypeID());
	if (number == NULL || !CFNumberGetValue(number, kCFNumberSInt64Type, &value)) return 0;
	return value;
}

static uint64_t msgGetUInt(CFPBMessage message, const char *key) {
	return (uint64_t)msgGetInt(message, key);
}

static bool msgGetBool(CFPBMessage message, const char *key) {
	CFBooleanRef value = msgGet(message, key, CFBooleanGetTypeID());
	return value != NULL && CFBooleanGetValue(value);
}

static CFStringRef msgCopyString(CFPBMessage message, const char *key) {
	CFStringRef value = msgGet(message, key, CFStringGetTypeID());
	return value != NULL ? CFRetain(value) : NULL;
}

static CFDataRef msgCopyData(CFPBMessage message, const char *key) {
	CFDataRef value = msgGet(message, key, CFDataGetTypeID());
	return value != NULL ? CFRetain(value) : NULL;
}

static CFArrayRef msgCopyStringArray(CFPBMessage message, const char *key) {
	CFArrayRef value = msgGet(message, key, CFArrayGetTypeID());
	CFMutableArrayRef strings = CFArrayCreateMutable(kCFAllocatorSystemDefault, 0, &kCFTypeArrayCallBacks);
	for (CFIndex i = 0; value != NULL && i < CFArrayGetCount(value); ++i) {
		CFTypeRef element = CFArrayGetValueAtIndex(value, i);
		if (CFGetTypeID(element) == CFStringGetTypeID()) CFArrayAppendValue(strings, element);
	}
	return strings;
}
#if __LP64__
static CFArrayRef msgCopyItemArray(CFPBMessage message) {
	CFArrayRef values = msgGet(message, CFPB_KEY_ITEM_KEYS, CFArrayGetTypeID());
	if (values == NULL) return NULL;
	CFMutableArrayRef keys = CFArrayCreateMutable(kCFAllocatorSystemDefault, 0, NULL);
	if (keys == NULL) return NULL;
	for (CFIndex i = 0; i < CFArrayGetCount(values); ++i) {
		CFNumberRef value = CFArrayGetValueAtIndex(values, i);
		int64_t key;
		if (CFGetTypeID(value) != CFNumberGetTypeID() || !CFNumberGetValue(value, kCFNumberSInt64Type, &key)) {
			CFRelease(keys);
			return NULL;
		}
		CFArrayAppendValue(keys, (const void *)(intptr_t)key);
	}
	return keys;
}
#endif
#else
typedef xpc_object_t CFPBMessage;

static CFPBMessage msgCreate(void) {
	return xpc_dictionary_create(NULL, NULL, 0);
}

static void msgRelease(CFPBMessage message) {
	xpc_release(message);
}

#define msgSetInt xpc_dictionary_set_int64
#define msgSetUInt xpc_dictionary_set_uint64
#define msgSetBool xpc_dictionary_set_bool
#define msgSetString xpc_dictionary_set_string
#define msgSetData xpc_dictionary_set_data
#define msgGetInt xpc_dictionary_get_int64
#define msgGetUInt xpc_dictionary_get_uint64
#define msgGetBool xpc_dictionary_get_bool

static CFStringRef msgCopyString(CFPBMessage message, const char *key) {
	const char *text = xpc_dictionary_get_string(message, key);
	return text != NULL ? CFStringCreateWithCString(kCFAllocatorSystemDefault, text, kCFStringEncodingUTF8) : NULL;
}

static CFDataRef msgCopyData(CFPBMessage message, const char *key) {
	xpc_object_t value = xpc_dictionary_get_value(message, key);
	if (value == NULL || xpc_get_type(value) != XPC_TYPE_DATA) return NULL;
	return CFDataCreate(kCFAllocatorSystemDefault, xpc_data_get_length(value) ? xpc_data_get_bytes_ptr(value) : (const UInt8 *)"", (CFIndex)xpc_data_get_length(value));
}

static CFArrayRef msgCopyStringArray(CFPBMessage message, const char *key) {
	xpc_object_t array = xpc_dictionary_get_value(message, key);
	CFMutableArrayRef strings = CFArrayCreateMutable(kCFAllocatorSystemDefault, 0, &kCFTypeArrayCallBacks);
	size_t count = array != NULL && xpc_get_type(array) == XPC_TYPE_ARRAY ? xpc_array_get_count(array) : 0;
	for (size_t i = 0; i < count; ++i) {
		const char *text = xpc_array_get_string(array, i);
		CFStringRef string = text ? CFStringCreateWithCString(kCFAllocatorSystemDefault, text, kCFStringEncodingUTF8) : NULL;
		if (string != NULL) {
			CFArrayAppendValue(strings, string);
			CFRelease(string);
		}
	}
	return strings;
}
#if __LP64__
static CFArrayRef msgCopyItemArray(CFPBMessage message) {
	xpc_object_t array = xpc_dictionary_get_value(message, CFPB_KEY_ITEM_KEYS);
	if (array == NULL || xpc_get_type(array) != XPC_TYPE_ARRAY) return NULL;
	CFMutableArrayRef keys = CFArrayCreateMutable(kCFAllocatorSystemDefault, 0, NULL);
	if (keys == NULL) return NULL;
	for (size_t i = 0; i < xpc_array_get_count(array); ++i) {
		xpc_object_t value = xpc_array_get_value(array, i);
		if (xpc_get_type(value) != XPC_TYPE_INT64) {
			CFRelease(keys);
			return NULL;
		}
		CFArrayAppendValue(keys, (const void *)(intptr_t)xpc_int64_get_value(value));
	}
	return keys;
}
#endif
#endif

// ---- backends ----

static int gRemoteState;                 // 0 unknown, 1 reachable, 2 not reachable
static Boolean nameIsBridged(CFStringRef name);
// What the service tells this process: a promise to keep (the status is the answer), a generation it lost, a change
static CFPasteboardStatus pushReceived(int64_t op, CFStringRef name, CFStringRef flavor, uint64_t item,
	uint64_t generation, uint64_t token, bool host);

#define HELLO_TIMEOUT_SECONDS 5

#if CFPB_USE_MACH_TRANSPORT
// The Mach transport has no in-process store: without the service there is no pasteboard.
#define REQUEST_TIMEOUT_MS 30000

static __CFOnceToken gOnce;
static mach_port_t gServicePort;
static mach_port_t gPushPort;            // where the service's messages to this process arrive; also names the client

static void lookUpService(void) {
	mach_port_t port = MACH_PORT_NULL;
	if (bootstrap_look_up(bootstrap_port, CFPB_MACH_SERVICE_NAME, &port) != KERN_SUCCESS) port = MACH_PORT_NULL;
	mach_port_t old = gServicePort;
	gServicePort = port;
	if (old != MACH_PORT_NULL) mach_port_deallocate(mach_task_self(), old);
}

// Answers the messages of the service, one at a time, on a thread of its own: a provider runs while the process may be
// waiting for the service itself (a reader in another process asked for the data).
static void *pushThread(void *unused) {
	union {
		mach_msg_header_t header;
		uint8_t bytes[1024];
	} buffer;
	for (;;) {
		kern_return_t kr = mach_msg(&buffer.header, MACH_RCV_MSG, 0, sizeof(buffer), gPushPort, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
		if (kr != MACH_MSG_SUCCESS) {
			if (kr == MACH_RCV_TOO_LARGE || kr == MACH_RCV_INTERRUPTED) continue;
			break;
		}
		if (buffer.header.msgh_id != CFPB_MACH_MSGID_PUSH) {
			mach_msg_destroy(&buffer.header);
			continue;
		}
		mach_port_t replyPort = buffer.header.msgh_remote_port;
		mach_msg_id_t id = buffer.header.msgh_id;
		CFDictionaryRef message = NULL;
		if (!_CFPBMachConsume(&buffer.header, &message, NULL)) continue;
		CFStringRef name = msgCopyString((CFPBMessage)message, CFPB_KEY_NAME);
		CFStringRef flavor = msgCopyString((CFPBMessage)message, CFPB_KEY_FLAVOR);
		CFPasteboardStatus status = kCFPasteboardInvalid;
		if (name != NULL) {
			status = pushReceived(msgGetInt((CFPBMessage)message, CFPB_KEY_OP), name, flavor,
				msgGetUInt((CFPBMessage)message, CFPB_KEY_ITEM), msgGetUInt((CFPBMessage)message, CFPB_KEY_COUNT),
				msgGetUInt((CFPBMessage)message, CFPB_KEY_PROMISE_TOKEN), msgGetBool((CFPBMessage)message, CFPB_KEY_HOST));
		}
		if (replyPort != MACH_PORT_NULL) {
			CFPBMessage answer = msgCreate();
			msgSetInt(answer, CFPB_KEY_STATUS, status);
			_CFPBMachReply(replyPort, id, answer);
			msgRelease(answer);
		}
		if (name != NULL) CFRelease(name);
		if (flavor != NULL) CFRelease(flavor);
		CFRelease(message);
	}
	return NULL;
}

static void setupOnce(void) {
	lookUpService();
	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &gPushPort) != KERN_SUCCESS) {
		gPushPort = MACH_PORT_NULL;
		return;
	}
	pthread_attr_t attributes;
	pthread_t thread;
	pthread_attr_init(&attributes);
	pthread_attr_setdetachstate(&attributes, PTHREAD_CREATE_DETACHED);
	if (pthread_create(&thread, &attributes, pushThread, NULL) != 0) {
		mach_port_mod_refs(mach_task_self(), gPushPort, MACH_PORT_RIGHT_RECEIVE, -1);
		gPushPort = MACH_PORT_NULL;
	}
	pthread_attr_destroy(&attributes);
}

static void ensureSetup(void) {
	CF_ONCE_BEGIN(gOnce)
	setupOnce();
	CF_ONCE_END(gOnce);
}

static CFPBMessage callService(CFPBMessage request, int64_t timeoutMs) {
	return (CFPBMessage)_CFPBMachCall(gServicePort, CFPB_MACH_MSGID_REQUEST, request, gPushPort, MACH_MSG_TYPE_MAKE_SEND, timeoutMs);
}

static Boolean remoteAvailable(void) {
	ensureSetup();
	pthread_mutex_lock(&gLock);
	if (gRemoteState == 0) {
		gRemoteState = 2;
		if (gServicePort != MACH_PORT_NULL && gPushPort != MACH_PORT_NULL) {
			CFPBMessage hello = msgCreate();
			msgSetInt(hello, CFPB_KEY_OP, CFPB_OP_HELLO);
			// a service that is not there, or does not answer, must not hold the process up for ever
			CFPBMessage answer = callService(hello, HELLO_TIMEOUT_SECONDS * 1000);
			msgRelease(hello);
			if (answer != NULL) {
				if (msgGetInt(answer, CFPB_KEY_STATUS) == kCFPasteboardSuccess) gRemoteState = 1;
				msgRelease(answer);
			}
		}
	}
	Boolean available = gRemoteState == 1;
	pthread_mutex_unlock(&gLock);
	return available;
}

// Sends the request to the service and returns the reply (to be released), or NULL if the service does not answer.
// Consumes the request.
static CFPBMessage transact(CFPasteboardRef pasteboard, CFPBMessage request) {
	CFPBMessage reply = NULL;
	if (pasteboard->remote) {
		reply = callService(request, REQUEST_TIMEOUT_MS);
		if (reply == NULL) {
			// a restarted service has a new port; one retry
			pthread_mutex_lock(&gLock);
			lookUpService();
			pthread_mutex_unlock(&gLock);
			reply = callService(request, REQUEST_TIMEOUT_MS);
		}
	}
	msgRelease(request);
	return reply;
}
#else
static __CFOnceToken gOnce;
static CFPBStore *gLocalStore;
static int gLocalClientToken;
static xpc_connection_t gConnection;
static dispatch_queue_t gQueue;          // events of the connection to the service
static dispatch_queue_t gProviderQueue;  // where providers run on behalf of the service
static xpc_endpoint_t gEndpoint;         // set by tests: the service to use instead of the Mach service

static void handlePush(xpc_object_t message);

static void ensureSetup(void) {
	CF_ONCE_BEGIN(gOnce)
	gLocalStore = _CFPBStoreCreate(1);
	gQueue = dispatch_queue_create("com.apple.pasteboard.client", DISPATCH_QUEUE_SERIAL);
	gProviderQueue = dispatch_queue_create("com.apple.pasteboard.client.providers", DISPATCH_QUEUE_CONCURRENT);
	CF_ONCE_END(gOnce);
}

static Boolean remoteAvailable(void) {
	ensureSetup();
	pthread_mutex_lock(&gLock);
	if (gRemoteState == 0) {
		gRemoteState = 2;
		xpc_connection_t connection;
		if (gEndpoint != NULL) {
			connection = xpc_connection_create_from_endpoint(gEndpoint);
			if (connection != NULL) xpc_connection_set_target_queue(connection, gQueue);
		} else {
			connection = xpc_connection_create_mach_service(CFPB_SERVICE_NAME, gQueue, 0);
		}
		if (connection != NULL) {
			xpc_connection_set_event_handler(connection, ^(xpc_object_t event) {
				if (xpc_get_type(event) == XPC_TYPE_DICTIONARY) handlePush(event);
			});
			xpc_connection_resume(connection);
			xpc_object_t hello = xpc_dictionary_create(NULL, NULL, 0);
			xpc_dictionary_set_int64(hello, CFPB_KEY_OP, CFPB_OP_HELLO);
			// a service that is not there, or does not answer, must not hold the process up for ever
			__block int64_t status = -1;
			dispatch_semaphore_t answered = dispatch_semaphore_create(0);
			xpc_connection_send_message_with_reply(connection, hello, gQueue, ^(xpc_object_t answer) {
				if (xpc_get_type(answer) == XPC_TYPE_DICTIONARY) status = xpc_dictionary_get_int64(answer, CFPB_KEY_STATUS);
				dispatch_semaphore_signal(answered);
			});
			xpc_release(hello);
			if (dispatch_semaphore_wait(answered, dispatch_time(DISPATCH_TIME_NOW, HELLO_TIMEOUT_SECONDS * NSEC_PER_SEC)) != 0) {
				// the late answer may still signal the semaphore, so it is not released
				status = -1;
			} else {
				dispatch_release(answered);
			}
			if (status == kCFPasteboardSuccess) {
				gConnection = connection;
				gRemoteState = 1;
			} else {
				xpc_connection_cancel(connection);
				xpc_release(connection);
			}
		}
	}
	Boolean available = gRemoteState == 1;
	pthread_mutex_unlock(&gLock);
	return available;
}

// Sends the request to the pasteboard's store and returns the reply (to be released), or NULL if the service does
// not answer. Consumes the request.
static xpc_object_t transact(CFPasteboardRef pasteboard, xpc_object_t request) {
	__block xpc_object_t reply = NULL;
	if (pasteboard->remote) {
		reply = xpc_connection_send_message_with_reply_sync(gConnection, request);
		if (xpc_get_type(reply) != XPC_TYPE_DICTIONARY) {
			// a restarted service answers a repeated request; one retry
			if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
				xpc_release(reply);
				reply = xpc_connection_send_message_with_reply_sync(gConnection, request);
			}
			if (xpc_get_type(reply) != XPC_TYPE_DICTIONARY) {
				xpc_release(reply);
				reply = NULL;
			}
		}
	} else {
		_CFPBServiceHandle(gLocalStore, &gLocalClientToken, request, NULL, ^(xpc_object_t result) {
			reply = result;
		});
	}
	xpc_release(request);
	return reply;
}

#endif

static CFPBMessage newRequest(int op, CFStringRef name) {
	CFPBMessage request = msgCreate();
	msgSetInt(request, CFPB_KEY_OP, op);
	if (name != NULL) {
		char buffer[CFPB_MAX_NAME_BYTES + 1];
		if (CFStringGetCString(name, buffer, sizeof(buffer), kCFStringEncodingUTF8)) msgSetString(request, CFPB_KEY_NAME, buffer);
	}
	return request;
}

static void setFlavorArg(CFPBMessage request, CFStringRef flavor) {
	char buffer[CFPB_MAX_FLAVOR_BYTES + 1];
	if (flavor != NULL && CFStringGetCString(flavor, buffer, sizeof(buffer), kCFStringEncodingUTF8)) msgSetString(request, CFPB_KEY_FLAVOR, buffer);
}

// Performs the request and returns the status, with the reply in *out when the caller wants it
static CFPasteboardStatus perform(CFPasteboardRef pasteboard, CFPBMessage request, CFPBMessage *out) {
	CFPBMessage reply = transact(pasteboard, request);
	if (reply == NULL) return kCFPasteboardUnavailable;
	CFPasteboardStatus status = (CFPasteboardStatus)msgGetInt(reply, CFPB_KEY_STATUS);
	if (out != NULL) *out = reply; else msgRelease(reply);
	return status;
}

// ---- providers ----

#if __LP64__ && __BLOCKS__
typedef struct {
	CFPasteboardRef pasteboard;
	CFIndex itemKey;
	CFPasteboardPromiseBlock block;
	Boolean calling;
} BlockPromise;

typedef struct BlockPromiseGeneration {
	uint64_t count;
	CFMutableDictionaryRef promises;
	struct BlockPromiseGeneration *next;
} BlockPromiseGeneration;

// A service-issued resolve request names a client token, so replacing a flavor cannot run the new block for an
// old request. Entries are registered before the promise becomes visible on the service.
static CFMutableDictionaryRef gBlockPromiseBoards; // name -> BlockPromiseGeneration list
static uint64_t gNextPromiseToken;

static BlockPromiseGeneration *blockPromiseBoard(CFStringRef name) {
	return gBlockPromiseBoards == NULL ? NULL : (BlockPromiseGeneration *)CFDictionaryGetValue(gBlockPromiseBoards, name);
}

static void releaseBlockPromise(const void *key, const void *value, void *context) {
	(void)key;
	(void)context;
	BlockPromise *promise = (BlockPromise *)value;
	Block_release(promise->block);
	CFRelease(promise->pasteboard);
	free(promise);
}

static uint64_t registerBlockPromise(CFPasteboardRef pasteboard, uint64_t count, CFIndex key, CFPasteboardPromiseBlock block) {
	BlockPromise *promise = malloc(sizeof(*promise));
	if (promise == NULL) return 0;
	*promise = (BlockPromise){ .pasteboard = (CFPasteboardRef)CFRetain(pasteboard), .itemKey = key, .block = Block_copy(block) };
	if (promise->block == NULL) {
		CFRelease(promise->pasteboard);
		free(promise);
		return 0;
	}
	pthread_mutex_lock(&gLock);
	if (gBlockPromiseBoards == NULL)
		gBlockPromiseBoards = CFDictionaryCreateMutable(kCFAllocatorSystemDefault, 0, &kCFTypeDictionaryKeyCallBacks, NULL);
	BlockPromiseGeneration *head = blockPromiseBoard(pasteboard->name);
	BlockPromiseGeneration *generation = head;
	while (generation != NULL && generation->count != count) generation = generation->next;
	if (generation == NULL && gBlockPromiseBoards != NULL) {
		generation = malloc(sizeof(*generation));
		if (generation != NULL) {
			*generation = (BlockPromiseGeneration){ count, CFDictionaryCreateMutable(kCFAllocatorSystemDefault, 0, NULL, NULL), head };
			if (generation->promises == NULL) {
				free(generation);
				generation = NULL;
			} else {
				CFDictionarySetValue(gBlockPromiseBoards, pasteboard->name, generation);
			}
		}
	}
	uint64_t token = 0;
	if (generation != NULL) {
		token = ++gNextPromiseToken;
		if (token == 0) token = ++gNextPromiseToken;
		CFDictionarySetValue(generation->promises, (const void *)(uintptr_t)token, promise);
	}
	pthread_mutex_unlock(&gLock);
	if (token == 0) releaseBlockPromise(NULL, promise, NULL);
	return token;
}

static void dropBlockPromise(CFStringRef name, uint64_t count, uint64_t token) {
	if (token == 0) return;
	const void *key = (const void *)(uintptr_t)token;
	BlockPromise *promise = NULL;
	BlockPromiseGeneration *empty = NULL;
	pthread_mutex_lock(&gLock);
	BlockPromiseGeneration *head = blockPromiseBoard(name);
	BlockPromiseGeneration **link = &head;
	while (*link != NULL && (*link)->count != count) link = &(*link)->next;
	if (*link != NULL) {
		BlockPromiseGeneration *entry = *link;
		promise = (BlockPromise *)CFDictionaryGetValue(entry->promises, key);
		if (promise != NULL) CFDictionaryRemoveValue(entry->promises, key);
		if (CFDictionaryGetCount(entry->promises) == 0) {
			*link = entry->next;
			empty = entry;
			if (head == NULL) CFDictionaryRemoveValue(gBlockPromiseBoards, name);
			else CFDictionarySetValue(gBlockPromiseBoards, name, head);
		}
	}
	pthread_mutex_unlock(&gLock);
	if (promise != NULL) releaseBlockPromise(NULL, promise, NULL);
	if (empty != NULL) {
		CFRelease(empty->promises);
		free(empty);
	}
}

static void discardBlockPromises(CFStringRef name, uint64_t nextGeneration) {
	BlockPromiseGeneration *expired = NULL;
	pthread_mutex_lock(&gLock);
	BlockPromiseGeneration *head = blockPromiseBoard(name);
	BlockPromiseGeneration **link = &head;
	while (*link != NULL) {
		BlockPromiseGeneration *current = *link;
		if (nextGeneration != 0 && current->count >= nextGeneration) {
			link = &current->next;
			continue;
		}
		*link = current->next;
		current->next = expired;
		expired = current;
	}
	if (head != NULL) CFDictionarySetValue(gBlockPromiseBoards, name, head);
	else if (gBlockPromiseBoards != NULL) CFDictionaryRemoveValue(gBlockPromiseBoards, name);
	pthread_mutex_unlock(&gLock);
	while (expired != NULL) {
		BlockPromiseGeneration *next = expired->next;
		CFDictionaryApplyFunction(expired->promises, releaseBlockPromise, NULL);
		CFRelease(expired->promises);
		free(expired);
		expired = next;
	}
}

static CFPasteboardStatus invokeBlockPromise(CFStringRef name, CFStringRef flavor, uint64_t token) {
	const void *key = (const void *)(uintptr_t)token;
	CFPasteboardPromiseBlock block = NULL;
	CFPasteboardRef pasteboard = NULL;
	CFIndex count = 0, itemKey = 0;
	pthread_mutex_lock(&gLock);
	for (BlockPromiseGeneration *entry = blockPromiseBoard(name); entry != NULL; entry = entry->next) {
		BlockPromise *promise = (BlockPromise *)CFDictionaryGetValue(entry->promises, key);
		if (promise == NULL) continue;
		if (!promise->calling) {
			promise->calling = true;
			block = Block_copy(promise->block);
			pasteboard = (CFPasteboardRef)CFRetain(promise->pasteboard);
			count = (CFIndex)entry->count;
			itemKey = promise->itemKey;
		}
		break;
	}
	pthread_mutex_unlock(&gLock);
	if (block == NULL) return kCFPasteboardNoProvider;
	Boolean provided = block(pasteboard, count, itemKey, flavor);
	pthread_mutex_lock(&gLock);
	for (BlockPromiseGeneration *entry = blockPromiseBoard(name); entry != NULL; entry = entry->next) {
		if (entry->count != (uint64_t)count) continue;
		BlockPromise *promise = (BlockPromise *)CFDictionaryGetValue(entry->promises, key);
		if (promise != NULL) promise->calling = false;
		break;
	}
	pthread_mutex_unlock(&gLock);
	Block_release(block);
	CFRelease(pasteboard);
	return provided ? kCFPasteboardSuccess : kCFPasteboardNoProvider;
}
#endif

// Gives up a reference; the last one releases the provider
static void providerEntryRelease(ProviderEntry *entry) {
	pthread_mutex_lock(&gLock);
	Boolean last = --entry->references == 0;
	pthread_mutex_unlock(&gLock);
	if (!last) return;
	if (entry->callbacks.release != NULL) entry->callbacks.release(entry->info);
	CFRelease(entry->pasteboard);
	free(entry);
}

static void providerEntryDrop(ProviderEntry *entry, Boolean notifyOwnerChanged) {
	if (notifyOwnerChanged && entry->callbacks.ownerChanged != NULL) entry->callbacks.ownerChanged(entry->pasteboard, entry->info);
	providerEntryRelease(entry);
}

// Removes and returns the board's provider entry (NULL if none), optionally only if it is of an older generation
static ProviderEntry *providerEntryTake(CFStringRef name, uint64_t nextGeneration) {
	ProviderEntry *entry = NULL;
	pthread_mutex_lock(&gLock);
	if (gProviders != NULL) {
		entry = (ProviderEntry *)CFDictionaryGetValue(gProviders, name);
		if (entry != NULL && (nextGeneration == 0 || entry->changeCount < nextGeneration))
			CFDictionaryRemoveValue(gProviders, name);
		else
			entry = NULL;
	}
	pthread_mutex_unlock(&gLock);
	return entry;
}

// The provider of the board, or NULL. It has to be given back with providerEntryRelease: the board may get new contents
// (from another thread, or from the provider itself) while the provider is called.
static ProviderEntry *providerEntryRetain(CFStringRef name) {
	pthread_mutex_lock(&gLock);
	ProviderEntry *entry = gProviders != NULL ? (ProviderEntry *)CFDictionaryGetValue(gProviders, name) : NULL;
	if (entry != NULL) ++entry->references;
	pthread_mutex_unlock(&gLock);
	return entry;
}

// A new generation began for the board (here or elsewhere): the promises of the old one are void
static void generationEnded(CFStringRef name, uint64_t nextGeneration) {
#if __LP64__ && __BLOCKS__
	discardBlockPromises(name, nextGeneration);
#endif
	ProviderEntry *entry = providerEntryTake(name, nextGeneration);
	if (entry != NULL) providerEntryDrop(entry, true);
}

static void notifyBridge(CFPasteboardRef pasteboard) {
	if (!pasteboard->bridged) return;
	pthread_mutex_lock(&gLock);
	CFPasteboardHostBridgeCallbacks bridge = gBridge;
	pthread_mutex_unlock(&gLock);
	if (bridge.boardChanged != NULL) bridge.boardChanged(pasteboard->name, pasteboard, bridge.info);
}

static CFPasteboardStatus pushReceived(int64_t op, CFStringRef name, CFStringRef flavor, uint64_t item,
		uint64_t generation, uint64_t token, bool host) {
	if (op == CFPB_OP_PUSH_OWNER_LOST) {
		generationEnded(name, generation);
		return kCFPasteboardSuccess;
	}
	if (op == CFPB_OP_PUSH_CHANGED) {
		// another process changed a board this process bridges; imports from the host are not exported back
		if (!host && nameIsBridged(name)) {
			CFPasteboardRef pasteboard = CFPasteboardCreate(kCFAllocatorSystemDefault, name);
			if (pasteboard != NULL) {
				notifyBridge(pasteboard);
				CFRelease(pasteboard);
			}
		}
		return kCFPasteboardSuccess;
	}
	if (op != CFPB_OP_PUSH_RESOLVE) return kCFPasteboardInvalid;
#if __LP64__ && __BLOCKS__
	if (token != 0) return flavor != NULL ? invokeBlockPromise(name, flavor, token) : kCFPasteboardInvalid;
#else
	(void)token;
#endif
	CFPasteboardStatus status = kCFPasteboardNoProvider;
	ProviderEntry *entry = flavor != NULL ? providerEntryRetain(name) : NULL;
	if (entry != NULL) {
		status = entry->callbacks.provide(entry->pasteboard, item, flavor, entry->info);
		providerEntryRelease(entry);
	}
	return status;
}

#if !CFPB_USE_MACH_TRANSPORT
// Runs on a provider queue: the service asks this process to supply a promised flavor, or tells it its generation ended
static void handlePush(xpc_object_t message) {
	int64_t op = xpc_dictionary_get_int64(message, CFPB_KEY_OP);
	const char *nameText = xpc_dictionary_get_string(message, CFPB_KEY_NAME);
	if ((op != CFPB_OP_PUSH_RESOLVE && op != CFPB_OP_PUSH_OWNER_LOST && op != CFPB_OP_PUSH_CHANGED) || nameText == NULL) {
		xpc_object_t answer = xpc_dictionary_create_reply(message);
		if (answer != NULL) {
			xpc_dictionary_set_int64(answer, CFPB_KEY_STATUS, kCFPasteboardInvalid);
			xpc_connection_send_message(xpc_dictionary_get_remote_connection(message), answer);
			xpc_release(answer);
		}
		return;
	}
	xpc_retain(message);
	dispatch_async(gProviderQueue, ^{
		CFStringRef name = CFStringCreateWithCString(kCFAllocatorSystemDefault, nameText, kCFStringEncodingUTF8);
		if (name == NULL) {
			xpc_release(message);
			return;
		}
		CFStringRef flavor = msgCopyString(message, CFPB_KEY_FLAVOR);
		CFPasteboardStatus status = pushReceived(op, name, flavor, xpc_dictionary_get_uint64(message, CFPB_KEY_ITEM),
			xpc_dictionary_get_uint64(message, CFPB_KEY_COUNT), xpc_dictionary_get_uint64(message, CFPB_KEY_PROMISE_TOKEN),
			xpc_dictionary_get_bool(message, CFPB_KEY_HOST));
		if (op == CFPB_OP_PUSH_RESOLVE) {
			xpc_object_t answer = xpc_dictionary_create_reply(message);
			if (answer != NULL) {
				xpc_dictionary_set_int64(answer, CFPB_KEY_STATUS, status);
				xpc_connection_send_message(xpc_dictionary_get_remote_connection(message), answer);
				xpc_release(answer);
			}
		}
		if (flavor != NULL) CFRelease(flavor);
		CFRelease(name);
		xpc_release(message);
	});
}
#endif

// ---- the object ----

static void __CFPasteboardDeallocate(CFTypeRef cf) {
	CFPasteboardRef pasteboard = (CFPasteboardRef)cf;
	CFRelease(pasteboard->name);
}

static CFTypeID gTypeID = _kCFRuntimeNotATypeID;
static const CFRuntimeClass gClass = {
	0,
	"CFPasteboard",
	NULL,   // init
	NULL,   // copy
	__CFPasteboardDeallocate,
	NULL,
	NULL,
	NULL,
	NULL
};

static void registerClass(void *unused) {
	gTypeID = _CFRuntimeRegisterClass(&gClass);
}

CFTypeID CFPasteboardGetTypeID(void) {
	static __CFOnceToken once;
	CF_ONCE_BEGIN(once)
	registerClass(NULL);
	CF_ONCE_END(once);
	return gTypeID;
}

static CFPasteboardRef pasteboardAllocate(CFAllocatorRef allocator, CFStringRef name, Boolean remote, Boolean bridged) {
	CFPasteboardRef pasteboard = (CFPasteboardRef)_CFRuntimeCreateInstance(allocator, CFPasteboardGetTypeID(), sizeof(struct __CFPasteboard) - sizeof(CFRuntimeBase), NULL);
	if (pasteboard == NULL) return NULL;
	pasteboard->name = CFStringCreateCopy(kCFAllocatorSystemDefault, name);
	pasteboard->remote = remote;
	pasteboard->bridged = bridged;
	return pasteboard;
}

// Whether a change of the board is the bridge's business: the general and the drag board once a bridge is registered
static Boolean nameIsBridged(CFStringRef name) {
	if (!CFEqual(name, kCFPasteboardGeneral) && !CFEqual(name, __kCFPasteboardDrag)) return false;
	pthread_mutex_lock(&gLock);
	Boolean bridged = gBridgeRegistered;
	pthread_mutex_unlock(&gLock);
	return bridged;
}

CFPasteboardRef CFPasteboardCreate(CFAllocatorRef allocator, CFStringRef name) {
	if (name == NULL || CFGetTypeID(name) != CFStringGetTypeID()) return NULL;
	Boolean bridged = nameIsBridged(name);
	Boolean remote = remoteAvailable();
	CFPasteboardRef pasteboard = pasteboardAllocate(allocator, name, remote, bridged);
	if (pasteboard == NULL) return NULL;
	ensureSetup();
	if (perform(pasteboard, newRequest(CFPB_OP_OPEN, name), NULL) != kCFPasteboardSuccess) {
		CFRelease(pasteboard);
		return NULL;
	}
	// a bridge hears about other processes' changes through the service
	if (bridged && remote) perform(pasteboard, newRequest(CFPB_OP_SUBSCRIBE, name), NULL);
	return pasteboard;
}

CFPasteboardRef CFPasteboardCreateUnique(CFAllocatorRef allocator) {
	Boolean remote = remoteAvailable();
	CFPasteboardRef pasteboard = pasteboardAllocate(allocator, CFSTR(""), remote, false);
	if (pasteboard == NULL) return NULL;
	CFPBMessage reply = NULL;
	if (perform(pasteboard, newRequest(CFPB_OP_UNIQUE, NULL), &reply) != kCFPasteboardSuccess) {
		CFRelease(pasteboard);
		return NULL;
	}
	CFStringRef name = msgCopyString(reply, CFPB_KEY_NAME_RESULT);
	msgRelease(reply);
	if (name == NULL) {
		CFRelease(pasteboard);
		return NULL;
	}
	CFRelease(pasteboard->name);
	pasteboard->name = name;
	return pasteboard;
}

void CFPasteboardReleaseGlobally(CFPasteboardRef pasteboard) {
	generationEnded(pasteboard->name, 0);
	perform(pasteboard, newRequest(CFPB_OP_RELEASE, pasteboard->name), NULL);
}

CFStringRef CFPasteboardCopyName(CFPasteboardRef pasteboard) {
	return CFRetain(pasteboard->name);
}

CFIndex CFPasteboardGetChangeCount(CFPasteboardRef pasteboard) {
	CFPBMessage reply = NULL;
	if (perform(pasteboard, newRequest(CFPB_OP_INFO, pasteboard->name), &reply) != kCFPasteboardSuccess) return 0;
	CFIndex count = (CFIndex)msgGetUInt(reply, CFPB_KEY_COUNT);
	msgRelease(reply);
	return count;
}

CFIndex CFPasteboardGetGenerationCount(CFPasteboardRef pasteboard) {
	return CFPasteboardGetChangeCount(pasteboard);
}

#if __LP64__
CFPasteboardItemsAndFlavorsResult CFPasteboardCopyItemsAndFlavors(CFPasteboardRef pasteboard, CFIndex generation) {
	CFPasteboardItemsAndFlavorsResult result = { .status = -1 };
	if (pasteboard == NULL) return result;

	CFPBMessage request = newRequest(CFPB_OP_COPY_ITEMS_AND_FLAVORS, pasteboard->name);
	msgSetInt(request, CFPB_KEY_GENERATION, generation);
	CFPBMessage reply = NULL;
	CFPasteboardStatus status = perform(pasteboard, request, &reply);
	if (reply == NULL) return result;
	result.generation = (CFIndex)msgGetUInt(reply, CFPB_KEY_COUNT);
	if (status == kCFPasteboardStaleGeneration) result.status = -6;
	if (status == kCFPasteboardSuccess) {
		CFArrayRef items = msgCopyItemArray(reply);
		CFArrayRef flavors = msgCopyStringArray(reply, CFPB_KEY_FLAVORS);
		if (items != NULL && flavors != NULL && CFArrayGetCount(items) == CFArrayGetCount(flavors)) {
			result.status = 0;
			result.items = items;
			result.flavors = flavors;
		} else {
			if (items != NULL) CFRelease(items);
			if (flavors != NULL) CFRelease(flavors);
		}
	}
	msgRelease(reply);
	return result;
}
#endif

#if __BLOCKS__
SInt32 CFPasteboardEnumeratePasteboardUsingBlock(CFPasteboardRef pasteboard, CFIndex generation,
		CFPasteboardEnumerationBlock block) {
	// QUIRK: the native entry point returns -6 for a stale generation, and visits each flavor without
	// resolving promises. Native black-box observation on macOS 26.7.3. Test: tests/cfpasteboard-enumerate.c.
	const SInt32 invalidGeneration = -6;
	if (pasteboard == NULL || block == NULL || generation < 0) return invalidGeneration;

	CFIndex itemIndex = 0, flavorIndex = 0;
	for (;;) {
		CFPBMessage request = newRequest(CFPB_OP_NEXT_FLAVOR, pasteboard->name);
		msgSetUInt(request, CFPB_KEY_COUNT, (uint64_t)generation);
		msgSetInt(request, CFPB_KEY_INDEX, itemIndex);
		msgSetInt(request, CFPB_KEY_FLAVOR_INDEX, flavorIndex);

		CFPBMessage reply = NULL;
		if (perform(pasteboard, request, &reply) != kCFPasteboardSuccess) return invalidGeneration;
		CFStringRef flavor = msgCopyString(reply, CFPB_KEY_FLAVOR);
		if (flavor == NULL) {
			msgRelease(reply);
			return 0;
		}
		itemIndex = (CFIndex)msgGetInt(reply, CFPB_KEY_INDEX);
		flavorIndex = (CFIndex)msgGetInt(reply, CFPB_KEY_FLAVOR_INDEX);
		CFIndex itemKey = (CFIndex)msgGetUInt(reply, CFPB_KEY_ITEM);
		if (itemKey == 0 && !msgGetBool(reply, CFPB_KEY_NATIVE_KEY)) itemKey = itemIndex + 1;
		CFDataRef data = msgCopyData(reply, CFPB_KEY_DATA);
		CFPasteboardFlavorFlags flags = (CFPasteboardFlavorFlags)msgGetUInt(reply, CFPB_KEY_FLAGS);
		msgRelease(reply);

		block(generation, itemKey, flavor, data, flags);
		if (data != NULL) CFRelease(data);
		CFRelease(flavor);
		++flavorIndex;
	}
}
#endif

static CFIndex beginGeneration(CFPasteboardRef pasteboard, Boolean notify, Boolean host) {
	CFPBMessage reply = NULL;
	CFPBMessage request = newRequest(CFPB_OP_BEGIN, pasteboard->name);
	if (host) msgSetBool(request, CFPB_KEY_HOST, true);
	if (perform(pasteboard, request, &reply) != kCFPasteboardSuccess) return 0;
	CFIndex count = (CFIndex)msgGetUInt(reply, CFPB_KEY_COUNT);
	msgRelease(reply);
	// whatever this process promised for the board in the earlier generation is void now
	generationEnded(pasteboard->name, (uint64_t)count);
	if (notify) notifyBridge(pasteboard);
	return count;
}

#if __LP64__
SInt32 CFPasteboardBeginGeneration(CFPasteboardRef pasteboard) {
	// The native entry point returns a status. The new generation is read separately.
	return pasteboard != NULL && DarlingPasteboardBeginGeneration(pasteboard) != 0 ? 0 : -1;
}
#else
CFIndex CFPasteboardBeginGeneration(CFPasteboardRef pasteboard) {
	return DarlingPasteboardBeginGeneration(pasteboard);
}
#endif

CFIndex DarlingPasteboardBeginGeneration(CFPasteboardRef pasteboard) {
	return beginGeneration(pasteboard, true, false);
}

CFPasteboardStatus CFPasteboardGetItemCount(CFPasteboardRef pasteboard, CFIndex *count) {
	CFPBMessage reply = NULL;
	CFPasteboardStatus status = perform(pasteboard, newRequest(CFPB_OP_INFO, pasteboard->name), &reply);
	if (status == kCFPasteboardSuccess) {
		*count = (CFIndex)msgGetInt(reply, CFPB_KEY_ITEMS);
		msgRelease(reply);
	}
	return status;
}

CFPasteboardStatus CFPasteboardGetItemAtIndex(CFPasteboardRef pasteboard, CFIndex index, CFPasteboardItemID *item) {
	CFPBMessage request = newRequest(CFPB_OP_ITEM_AT, pasteboard->name);
	msgSetInt(request, CFPB_KEY_INDEX, index);
	CFPBMessage reply = NULL;
	CFPasteboardStatus status = perform(pasteboard, request, &reply);
	if (status == kCFPasteboardSuccess) {
		*item = msgGetUInt(reply, CFPB_KEY_ITEM);
		msgRelease(reply);
	}
	return status;
}

CFPasteboardStatus CFPasteboardAddItem(CFPasteboardRef pasteboard, CFPasteboardItemID *item) {
	CFPBMessage reply = NULL;
	CFPasteboardStatus status = perform(pasteboard, newRequest(CFPB_OP_ADD_ITEM, pasteboard->name), &reply);
	if (status == kCFPasteboardSuccess) {
		*item = msgGetUInt(reply, CFPB_KEY_ITEM);
		msgRelease(reply);
		notifyBridge(pasteboard);
	}
	return status;
}

CFPasteboardStatus CFPasteboardCopyFlavorsForItem(CFPasteboardRef pasteboard, CFPasteboardItemID item, CFArrayRef *flavors) {
	CFPBMessage request = newRequest(CFPB_OP_FLAVORS, pasteboard->name);
	msgSetUInt(request, CFPB_KEY_ITEM, item);
	CFPBMessage reply = NULL;
	CFPasteboardStatus status = perform(pasteboard, request, &reply);
	if (status != kCFPasteboardSuccess) return status;
	*flavors = msgCopyStringArray(reply, CFPB_KEY_FLAVORS);
	msgRelease(reply);
	return kCFPasteboardSuccess;
}

static CFPasteboardStatus flavorInfo(CFPasteboardRef pasteboard, CFPasteboardItemID item, CFStringRef flavor, CFPasteboardFlavorFlags *flags, Boolean *promised) {
	CFPBMessage request = newRequest(CFPB_OP_FLAVOR_INFO, pasteboard->name);
	msgSetUInt(request, CFPB_KEY_ITEM, item);
	setFlavorArg(request, flavor);
	CFPBMessage reply = NULL;
	CFPasteboardStatus status = perform(pasteboard, request, &reply);
	if (status == kCFPasteboardSuccess) {
		if (flags != NULL) *flags = (CFPasteboardFlavorFlags)msgGetUInt(reply, CFPB_KEY_FLAGS);
		if (promised != NULL) *promised = msgGetBool(reply, CFPB_KEY_PROMISED);
		msgRelease(reply);
	}
	return status;
}

CFPasteboardStatus CFPasteboardGetDataFlags(CFPasteboardRef pasteboard, CFPasteboardItemID item, CFStringRef flavor, CFPasteboardFlavorFlags *flags) {
	return flavorInfo(pasteboard, item, flavor, flags, NULL);
}

Boolean CFPasteboardIsDataPromised(CFPasteboardRef pasteboard, CFPasteboardItemID item, CFStringRef flavor) {
	Boolean promised = false;
	return flavorInfo(pasteboard, item, flavor, NULL, &promised) == kCFPasteboardSuccess && promised;
}

// Fires allProvided once, after the last promise of the generation was kept
static void promiseKept(CFPasteboardRef pasteboard, Boolean promisesLeft) {
	if (promisesLeft) return;
	pthread_mutex_lock(&gLock);
	ProviderEntry *entry = gProviders ? (ProviderEntry *)CFDictionaryGetValue(gProviders, pasteboard->name) : NULL;
	if (entry != NULL && !entry->allProvidedSent) {
		entry->allProvidedSent = true;
		++entry->references;
	} else {
		entry = NULL;
	}
	pthread_mutex_unlock(&gLock);
	if (entry == NULL) return;
	if (entry->callbacks.allProvided != NULL) entry->callbacks.allProvided(entry->pasteboard, entry->info);
	providerEntryRelease(entry);
}

static CFPasteboardStatus copyData(CFPasteboardRef pasteboard, CFPasteboardItemID item, CFStringRef flavor, Boolean resolve,
		CFDataRef *data, Boolean *self, CFPBPromiseInfo *promise, const CFIndex *expected) {
	CFPBMessage request = newRequest(expected == NULL ? CFPB_OP_DATA : CFPB_OP_COPY_NATIVE, pasteboard->name);
	msgSetUInt(request, CFPB_KEY_ITEM, item);
	if (expected != NULL) msgSetUInt(request, CFPB_KEY_COUNT, (uint64_t)*expected);
	msgSetBool(request, CFPB_KEY_RESOLVE, resolve);
	setFlavorArg(request, flavor);
	CFPBMessage reply = NULL;
	CFPasteboardStatus status = perform(pasteboard, request, &reply);
	*data = NULL;
	*self = false;
	*promise = (CFPBPromiseInfo){0};
	if (reply != NULL) {
		promise->generation = msgGetUInt(reply, CFPB_KEY_COUNT);
		if (status == kCFPasteboardSuccess) {
			*data = msgCopyData(reply, CFPB_KEY_DATA);
			if (*data == NULL) *self = msgGetBool(reply, CFPB_KEY_SELF);
			promise->token = msgGetUInt(reply, CFPB_KEY_PROMISE_TOKEN);
			promise->item = expected == NULL ? item : msgGetUInt(reply, CFPB_KEY_ITEM);
		}
		msgRelease(reply);
	}
	return status;
}

static CFPasteboardStatus copyResolvedData(CFPasteboardRef pasteboard, CFPasteboardItemID item, CFStringRef flavor,
		CFDataRef *data, const CFIndex *expected, CFIndex *observed) {
	Boolean self;
	CFPBPromiseInfo promise;
	CFPasteboardStatus status = copyData(pasteboard, item, flavor, true, data, &self, &promise, expected);
	if (observed != NULL) *observed = (CFIndex)promise.generation;
	if (status != kCFPasteboardSuccess || *data != NULL) return status;
	if (!self) return kCFPasteboardNoProvider;

	// A local provider has to be called on this thread before the store can supply its data.
	Boolean providerRefused = false;
#if __LP64__ && __BLOCKS__
	if (promise.token != 0) {
		providerRefused = invokeBlockPromise(pasteboard->name, flavor, promise.token) != kCFPasteboardSuccess;
	} else
#endif
	{
		ProviderEntry *entry = providerEntryRetain(pasteboard->name);
		if (entry == NULL) return kCFPasteboardNoProvider;
		entry->callbacks.provide(entry->pasteboard, promise.item, flavor, entry->info);
		providerEntryRelease(entry);
	}

	CFPBPromiseInfo current;
	status = copyData(pasteboard, item, flavor, false, data, &self, &current, expected);
	if (observed != NULL) *observed = (CFIndex)current.generation;
	if (status == kCFPasteboardSuccess && (providerRefused ||
		(promise.token != 0 && current.generation != promise.generation))) {
		if (*data != NULL) CFRelease(*data);
		*data = NULL;
		return kCFPasteboardNoProvider;
	}
	return status == kCFPasteboardSuccess && *data == NULL ? kCFPasteboardNoProvider : status;
}

#if __LP64__
CFPasteboardDataResult CFPasteboardCopyData(CFPasteboardRef pasteboard, CFIndex generation, CFIndex itemKey, CFStringRef flavor) {
	CFPasteboardDataResult result = {0};
	CFPasteboardStatus status = kCFPasteboardInvalid;
	if (pasteboard != NULL && flavor != NULL) {
		status = copyResolvedData(pasteboard, (CFPasteboardItemID)itemKey, flavor, &result.data, &generation, &result.generation);
	}
	// The native result contains a status, the observed generation, and a retained data reference.
	switch (status) {
		case kCFPasteboardSuccess: result.status = 0; break;
		case kCFPasteboardStaleGeneration: result.status = -6; break;
		case kCFPasteboardBadItem: result.status = -8; break;
		case kCFPasteboardBadFlavor: result.status = -9; break;
		case kCFPasteboardNoProvider: result.status = -11; break;
		default: result.status = -1; break;
	}
	return result;
}
#else
CFPasteboardStatus CFPasteboardCopyData(CFPasteboardRef pasteboard, CFPasteboardItemID item, CFStringRef flavor, CFDataRef *data) {
	return DarlingPasteboardCopyData(pasteboard, item, flavor, data);
}
#endif

CFPasteboardStatus DarlingPasteboardCopyData(CFPasteboardRef pasteboard, CFPasteboardItemID item, CFStringRef flavor, CFDataRef *data) {
	return copyResolvedData(pasteboard, item, flavor, data, NULL, NULL);
}

static CFPasteboardStatus setFlavor(CFPasteboardRef pasteboard, CFPasteboardItemID item, CFStringRef flavor, CFDataRef data, CFPasteboardFlavorFlags flags, Boolean promised, Boolean host, uint64_t *changeCount, Boolean *promisesLeft, const CFPBFlavorWrite *nativeWrite) {
	CFPBMessage request = newRequest(nativeWrite == NULL ? CFPB_OP_SET : CFPB_OP_SET_NATIVE, pasteboard->name);
	if (nativeWrite != NULL) {
		msgSetUInt(request, CFPB_KEY_COUNT, nativeWrite->generation);
		if (nativeWrite->promiseToken != 0) msgSetUInt(request, CFPB_KEY_PROMISE_TOKEN, nativeWrite->promiseToken);
	}
	if (host) msgSetBool(request, CFPB_KEY_HOST, true);
	msgSetUInt(request, CFPB_KEY_ITEM, item);
	msgSetUInt(request, CFPB_KEY_FLAGS, flags);
	msgSetBool(request, CFPB_KEY_PROMISED, promised);
	setFlavorArg(request, flavor);
	if (data != NULL) msgSetData(request, CFPB_KEY_DATA, CFDataGetLength(data) ? CFDataGetBytePtr(data) : (const void *)"", (size_t)CFDataGetLength(data));
	CFPBMessage reply = NULL;
	CFPasteboardStatus status = perform(pasteboard, request, &reply);
	if (status == kCFPasteboardSuccess) {
		*changeCount = msgGetUInt(reply, CFPB_KEY_COUNT);
		*promisesLeft = msgGetInt(reply, CFPB_KEY_LEFT) != 0;
#if __LP64__ && __BLOCKS__
		dropBlockPromise(pasteboard->name, *changeCount, msgGetUInt(reply, CFPB_KEY_PROMISE_TOKEN));
#endif
	}
	if (reply != NULL) msgRelease(reply);
	return status;
}

static CFPasteboardStatus setData(CFPasteboardRef pasteboard, CFPasteboardItemID item, CFStringRef flavor, CFDataRef data, CFPasteboardFlavorFlags flags, Boolean notify, Boolean host, const CFPBFlavorWrite *nativeWrite) {
	if (data == NULL) data = CFDataCreate(kCFAllocatorSystemDefault, NULL, 0);
	else CFRetain(data);
	if (data == NULL) return kCFPasteboardTooLarge;
	uint64_t count = 0;
	Boolean promisesLeft = false;
	CFPasteboardStatus status = setFlavor(pasteboard, item, flavor, data, flags, false, host, &count, &promisesLeft, nativeWrite);
	CFRelease(data);
	if (status == kCFPasteboardSuccess) {
		promiseKept(pasteboard, promisesLeft);
		if (notify) notifyBridge(pasteboard);
	}
	return status;
}

#if __LP64__
static SInt32 nativeWriteStatus(CFPasteboardStatus status) {
	if (status == kCFPasteboardSuccess) return 0;
	if (status == kCFPasteboardStaleGeneration) return -6;
	return -1;
}

SInt32 CFPasteboardSetData(CFPasteboardRef pasteboard, CFIndex generation, CFIndex itemKey, CFStringRef flavor,
		CFDataRef data, CFPasteboardFlavorFlags flags) {
	if (pasteboard == NULL || generation < 0 || flavor == NULL) return -6;
	CFPBFlavorWrite write = { .generation = (uint64_t)generation };
	return nativeWriteStatus(setData(pasteboard, (CFPasteboardItemID)itemKey, flavor, data, flags, true, false, &write));
}
#else
CFPasteboardStatus CFPasteboardSetData(CFPasteboardRef pasteboard, CFPasteboardItemID item, CFStringRef flavor, CFDataRef data, CFPasteboardFlavorFlags flags) {
	return DarlingPasteboardSetData(pasteboard, item, flavor, data, flags);
}
#endif

#if __LP64__ && __BLOCKS__
SInt32 CFPasteboardPromiseDataUsingBlock(CFPasteboardRef pasteboard, CFIndex generation, CFIndex itemKey,
		CFStringRef flavor, CFPasteboardPromiseBlock block) {
	if (pasteboard == NULL || generation < 0 || flavor == NULL || block == NULL) return -6;
	uint64_t token = registerBlockPromise(pasteboard, (uint64_t)generation, itemKey, block);
	if (token == 0) return -1;
	CFPBFlavorWrite write = { .generation = (uint64_t)generation, .promiseToken = token };
	uint64_t count = 0;
	Boolean promisesLeft = false;
	CFPasteboardStatus status = setFlavor(pasteboard, (CFPasteboardItemID)itemKey, flavor, NULL, 0, true, false,
		&count, &promisesLeft, &write);
	if (status != kCFPasteboardSuccess) dropBlockPromise(pasteboard->name, (uint64_t)generation, token);
	else notifyBridge(pasteboard);
	return nativeWriteStatus(status);
}
#endif

CFPasteboardStatus DarlingPasteboardSetData(CFPasteboardRef pasteboard, CFPasteboardItemID item, CFStringRef flavor, CFDataRef data, CFPasteboardFlavorFlags flags) {
	return setData(pasteboard, item, flavor, data, flags, true, false, NULL);
}

static CFPasteboardStatus promiseData(CFPasteboardRef pasteboard, CFPasteboardItemID item, CFStringRef flavor, CFPasteboardFlavorFlags flags,
		const CFPasteboardProviderCallbacks *provider, void *info, Boolean notify, Boolean host) {
	if (provider == NULL || provider->provide == NULL || provider->version != 0) return kCFPasteboardNoProvider;
	uint64_t count = 0;
	Boolean promisesLeft = false;
	CFPasteboardStatus status = setFlavor(pasteboard, item, flavor, NULL, flags, true, host, &count, &promisesLeft, NULL);
	if (status != kCFPasteboardSuccess) return status;

	ProviderEntry *fresh = malloc(sizeof(*fresh));
	if (fresh == NULL) return kCFPasteboardTooLarge;
	fresh->pasteboard = (CFPasteboardRef)CFRetain(pasteboard);
	fresh->changeCount = count;
	fresh->callbacks = *provider;
	fresh->info = info;
	fresh->allProvidedSent = false;
	fresh->references = 1;

	ProviderEntry *old = NULL;
	pthread_mutex_lock(&gLock);
	if (gProviders == NULL) gProviders = CFDictionaryCreateMutable(kCFAllocatorSystemDefault, 0, &kCFTypeDictionaryKeyCallBacks, NULL);
	old = (ProviderEntry *)CFDictionaryGetValue(gProviders, pasteboard->name);
	Boolean same = old != NULL && old->changeCount == count && old->info == info && old->callbacks.provide == provider->provide;
	if (same) old->allProvidedSent = false;
	else CFDictionarySetValue(gProviders, pasteboard->name, fresh);
	pthread_mutex_unlock(&gLock);
	if (same) {
		// the same provider promising another flavor: its entry stays
		CFRelease(fresh->pasteboard);
		free(fresh);
	} else if (old != NULL) {
		// another provider takes over the generation (the replaced one is only released), or the entry is of an
		// older generation that has ended
		providerEntryDrop(old, old->changeCount != count);
	}
	if (notify) notifyBridge(pasteboard);
	return kCFPasteboardSuccess;
}

CFPasteboardStatus CFPasteboardPromiseData(CFPasteboardRef pasteboard, CFPasteboardItemID item, CFStringRef flavor, CFPasteboardFlavorFlags flags,
		const CFPasteboardProviderCallbacks *provider, void *info) {
	return promiseData(pasteboard, item, flavor, flags, provider, info, true, false);
}

CFPasteboardStatus CFPasteboardResolveAllPromisedData(CFPasteboardRef pasteboard) {
	ProviderEntry *entry = providerEntryRetain(pasteboard->name);
	if (entry == NULL) return kCFPasteboardSuccess;
	CFIndex items = 0;
	CFPasteboardStatus status = CFPasteboardGetItemCount(pasteboard, &items);
	for (CFIndex i = 0; status == kCFPasteboardSuccess && i < items; ++i) {
		CFPasteboardItemID item;
		CFArrayRef flavors = NULL;
		if (CFPasteboardGetItemAtIndex(pasteboard, i, &item) != kCFPasteboardSuccess || CFPasteboardCopyFlavorsForItem(pasteboard, item, &flavors) != kCFPasteboardSuccess) continue;
		for (CFIndex k = 0; k < CFArrayGetCount(flavors); ++k) {
			CFStringRef flavor = CFArrayGetValueAtIndex(flavors, k);
			if (CFPasteboardIsDataPromised(pasteboard, item, flavor)) {
				entry->callbacks.provide(entry->pasteboard, item, flavor, entry->info);
			}
		}
		CFRelease(flavors);
	}
	providerEntryRelease(entry);
	return status;
}

CFPasteboardStatus CFPasteboardSetPasteLocation(CFPasteboardRef pasteboard, CFURLRef location) {
	CFPBMessage request = newRequest(CFPB_OP_SET_LOCATION, pasteboard->name);
	char buffer[8193];
	CFStringRef text = location ? CFURLGetString(location) : NULL;
	if (text == NULL || !CFStringGetCString(text, buffer, sizeof(buffer), kCFStringEncodingUTF8)) {
		msgRelease(request);
		return kCFPasteboardInvalid;
	}
	msgSetString(request, CFPB_KEY_LOCATION, buffer);
	return perform(pasteboard, request, NULL);
}

CFPasteboardStatus CFPasteboardCopyPasteLocation(CFPasteboardRef pasteboard, CFURLRef *location) {
	CFPBMessage reply = NULL;
	CFPasteboardStatus status = perform(pasteboard, newRequest(CFPB_OP_GET_LOCATION, pasteboard->name), &reply);
	if (status != kCFPasteboardSuccess) return status;
	CFStringRef string = msgCopyString(reply, CFPB_KEY_LOCATION);
	*location = NULL;
	if (string != NULL) {
		*location = CFURLCreateWithString(kCFAllocatorSystemDefault, string, NULL);
		CFRelease(string);
	}
	msgRelease(reply);
	return kCFPasteboardSuccess;
}

// ---- host bridge ----

Boolean CFPasteboardRegisterHostBridge(const CFPasteboardHostBridgeCallbacks *callbacks) {
	if (callbacks == NULL || callbacks->version != 0) return false;
	Boolean registered = false;
	pthread_mutex_lock(&gLock);
	if (!gBridgeRegistered) {
		gBridge = *callbacks;
		gBridgeRegistered = true;
		registered = true;
	}
	pthread_mutex_unlock(&gLock);
	return registered;
}

static CFPasteboardStatus bridgeProvide(CFPasteboardRef pasteboard, CFPasteboardItemID item, CFStringRef flavor, void *info) {
	pthread_mutex_lock(&gLock);
	CFPasteboardHostBridgeCallbacks bridge = gBridge;
	pthread_mutex_unlock(&gLock);
	if (bridge.copyData == NULL) return kCFPasteboardNoProvider;
	// the item's position is its identifier minus the first one handed out by ReplaceContents
	CFDataRef data = bridge.copyData(pasteboard->name, (CFIndex)(item - 1), flavor, bridge.info);
	if (data == NULL) return kCFPasteboardNoProvider;
	CFPasteboardStatus status = setData(pasteboard, item, flavor, data, kCFPasteboardFlavorNoFlags, false, true, NULL);
	CFRelease(data);
	return status;
}

CFIndex CFPasteboardHostBridgeReplaceContents(CFStringRef name, CFArrayRef items) {
	if (name == NULL || items == NULL || !nameIsBridged(name)) return 0;
	CFPasteboardRef pasteboard = CFPasteboardCreate(kCFAllocatorSystemDefault, name);
	if (pasteboard == NULL) return 0;
	CFIndex count = beginGeneration(pasteboard, false, true);
	static const CFPasteboardProviderCallbacks provider = { 0, bridgeProvide, NULL, NULL, NULL };
	for (CFIndex i = 0; count != 0 && i < CFArrayGetCount(items); ++i) {
		CFDictionaryRef flavors = CFArrayGetValueAtIndex(items, i);
		if (CFGetTypeID(flavors) != CFDictionaryGetTypeID()) continue;
		CFIndex flavorCount = CFDictionaryGetCount(flavors);
		const void **keys = malloc((flavorCount ? flavorCount : 1) * sizeof(void *));
		const void **values = malloc((flavorCount ? flavorCount : 1) * sizeof(void *));
		if (keys != NULL && values != NULL) {
			CFDictionaryGetKeysAndValues(flavors, keys, values);
			for (CFIndex k = 0; k < flavorCount; ++k) {
				if (CFGetTypeID(keys[k]) != CFStringGetTypeID()) continue;
				// items of a replaced board are numbered from 1 in array order so that a lazy flavor can be
				// mapped back to its position
				if (values[k] == kCFNull) promiseData(pasteboard, (CFPasteboardItemID)(i + 1), keys[k], kCFPasteboardFlavorNoFlags, &provider, NULL, false, true);
				else if (CFGetTypeID(values[k]) == CFDataGetTypeID()) setData(pasteboard, (CFPasteboardItemID)(i + 1), keys[k], values[k], kCFPasteboardFlavorNoFlags, false, true, NULL);
			}
		}
		free(keys);
		free(values);
	}
	CFRelease(pasteboard);
	return count;
}

#if !CFPB_USE_MACH_TRANSPORT
void __CFPasteboardAdoptServiceEndpoint(xpc_endpoint_t endpoint) {
	pthread_mutex_lock(&gLock);
	if (gEndpoint == NULL && gRemoteState == 0) gEndpoint = xpc_retain(endpoint);
	pthread_mutex_unlock(&gLock);
}
#endif
