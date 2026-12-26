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

#if !defined(__ppc__) /* distributed notifications are post-10.5 and are built on XPC and libdispatch */

// The distributed notification center: notifications posted to CFNotificationCenterGetDistributedCenter() reach the
// matching observers of every process of the container, through the distributed notification daemon (see
// CFDistributedNotification_Private.h). If the daemon cannot be reached, the center delivers within the process only.
//
// Delivery follows what macOS does for a plain process: callbacks run on the main thread's run loop whichever thread
// added the observer, a posting process receives its own notifications, and the userInfo must be a property list.

#include "CFDistributedNotificationInternal.h"
#include "CFOnce.h"
#include <CoreFoundation/CFArray.h>
#include <CoreFoundation/CFData.h>
#include <CoreFoundation/CFDictionary.h>
#include <CoreFoundation/CFNumber.h>
#include <CoreFoundation/CFPropertyList.h>
#include <CoreFoundation/CFRunLoop.h>
#include <CoreFoundation/CFString.h>
#include <CoreFoundation/CFPriv.h>
#if !DARLING_NO_LIBDISPATCH
#include <dispatch/dispatch.h>
#endif
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <xpc/xpc.h>

typedef struct {
	int64_t id;
	const void *observer;
	CFNotificationCallback callBack;
	CFStringRef name;     // retained, or NULL for any
	CFStringRef object;   // retained, or NULL for any
	CFNotificationSuspensionBehavior behavior;
} DistributedObserver;

static pthread_mutex_t gLock = PTHREAD_MUTEX_INITIALIZER;
static CFMutableArrayRef gObservers;     // DistributedObserver *
static int64_t gNextID = 1;
static Boolean gSuspended;
static int gState;                       // 0 not tried, 1 daemon reachable, 2 not reachable
static xpc_connection_t gConnection;
static dispatch_queue_t gQueue;
static __CFOnceToken gOnce;

static CFNotificationCenterRef centerRef(void) { return CFNotificationCenterGetDistributedCenter(); }

static void freeObserver(DistributedObserver *o) {
	if (o->name != NULL) CFRelease(o->name);
	if (o->object != NULL) CFRelease(o->object);
	free(o);
}

static void setupOnce(void *unused) {
	gObservers = CFArrayCreateMutable(kCFAllocatorDefault, 0, NULL);
	gQueue = dispatch_queue_create("com.apple.distributed_notifications.client", DISPATCH_QUEUE_SERIAL);
}

static Boolean stringsEqual(CFStringRef a, CFStringRef b) {
	return CFStringCompare(a, b, 0) == kCFCompareEqualTo;
}

static void setString(xpc_object_t message, const char *key, CFStringRef s) {
	char buffer[CFDN_MAX_STRING];
	if (s != NULL && CFStringGetCString(s, buffer, sizeof(buffer), kCFStringEncodingUTF8)) xpc_dictionary_set_string(message, key, buffer);
}

static CFStringRef copyString(xpc_object_t message, const char *key) {
	const char *text = xpc_dictionary_get_string(message, key);
	return text != NULL ? CFStringCreateWithCString(kCFAllocatorDefault, text, kCFStringEncodingUTF8) : NULL;
}

// Runs the callbacks of the observers with the given ids, on the main run loop.
static void deliverLocally(CFArrayRef ids, CFStringRef name, CFStringRef object, CFDictionaryRef userInfo) {
	CFRetain(ids);
	CFRetain(name);
	if (object != NULL) CFRetain(object);
	if (userInfo != NULL) CFRetain(userInfo);
	CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopCommonModes, ^{
		CFIndex count = CFArrayGetCount(ids);
		for (CFIndex i = 0; i < count; i++) {
			int64_t id = 0;
			CFNumberGetValue(CFArrayGetValueAtIndex(ids, i), kCFNumberSInt64Type, &id);
			DistributedObserver copy;
			Boolean found = false;
			pthread_mutex_lock(&gLock);
			CFIndex n = CFArrayGetCount(gObservers);
			for (CFIndex j = 0; j < n; j++) {
				DistributedObserver *o = (DistributedObserver *)CFArrayGetValueAtIndex(gObservers, j);
				if (o->id == id) { copy = *o; found = true; break; }
			}
			pthread_mutex_unlock(&gLock);
			if (found) copy.callBack(centerRef(), (void *)copy.observer, name, object, userInfo);
		}
		CFRelease(ids);
		CFRelease(name);
		if (object != NULL) CFRelease(object);
		if (userInfo != NULL) CFRelease(userInfo);
	});
	CFRunLoopWakeUp(CFRunLoopGetMain());
}

static void handleDeliver(xpc_object_t message) {
	xpc_object_t idArray = xpc_dictionary_get_value(message, CFDN_KEY_IDS);
	CFStringRef name = copyString(message, CFDN_KEY_NAME);
	if (idArray == NULL || xpc_get_type(idArray) != XPC_TYPE_ARRAY || name == NULL) {
		if (name != NULL) CFRelease(name);
		return;
	}
	CFMutableArrayRef ids = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
	for (size_t i = 0; i < xpc_array_get_count(idArray); i++) {
		int64_t id = xpc_array_get_int64(idArray, i);
		CFNumberRef number = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt64Type, &id);
		CFArrayAppendValue(ids, number);
		CFRelease(number);
	}
	CFStringRef object = copyString(message, CFDN_KEY_OBJECT);
	CFDictionaryRef userInfo = NULL;
	size_t length = 0;
	const void *bytes = xpc_dictionary_get_data(message, CFDN_KEY_USERINFO, &length);
	if (bytes != NULL && length > 0) {
		CFDataRef data = CFDataCreate(kCFAllocatorDefault, bytes, (CFIndex)length);
		CFPropertyListRef plist = CFPropertyListCreateWithData(kCFAllocatorDefault, data, kCFPropertyListImmutable, NULL, NULL);
		CFRelease(data);
		if (plist != NULL && CFGetTypeID(plist) == CFDictionaryGetTypeID()) userInfo = plist;
		else if (plist != NULL) CFRelease(plist);
	}
	deliverLocally(ids, name, object, userInfo);
	CFRelease(ids);
	CFRelease(name);
	if (object != NULL) CFRelease(object);
	if (userInfo != NULL) CFRelease(userInfo);
}

static void sendAdd(xpc_connection_t connection, DistributedObserver *o) {
	xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_int64(message, CFDN_KEY_OP, CFDN_OP_ADD);
	xpc_dictionary_set_int64(message, CFDN_KEY_ID, o->id);
	xpc_dictionary_set_int64(message, CFDN_KEY_BEHAVIOR, o->behavior);
	setString(message, CFDN_KEY_NAME, o->name);
	setString(message, CFDN_KEY_OBJECT, o->object);
	xpc_connection_send_message(connection, message);
	xpc_release(message);
}

// After the daemon was restarted its state is gone: register everything again.
static void resubscribe(xpc_connection_t connection) {
	pthread_mutex_lock(&gLock);
	CFIndex count = CFArrayGetCount(gObservers);
	for (CFIndex i = 0; i < count; i++) sendAdd(connection, (DistributedObserver *)CFArrayGetValueAtIndex(gObservers, i));
	if (gSuspended) {
		xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
		xpc_dictionary_set_int64(message, CFDN_KEY_OP, CFDN_OP_SUSPEND);
		xpc_dictionary_set_bool(message, CFDN_KEY_SUSPENDED, true);
		xpc_connection_send_message(connection, message);
		xpc_release(message);
	}
	pthread_mutex_unlock(&gLock);
}

// The connection to the daemon, or NULL when it is not there. Decided once per process.
static xpc_connection_t connection(void) {
	dispatch_once_f(&gOnce, NULL, setupOnce);
	pthread_mutex_lock(&gLock);
	if (gState == 0) {
		gState = 2;
		xpc_connection_t c = xpc_connection_create_mach_service(CFDN_SERVICE_NAME, gQueue, 0);
		if (c != NULL) {
			xpc_connection_set_event_handler(c, ^(xpc_object_t event) {
				if (xpc_get_type(event) == XPC_TYPE_DICTIONARY) {
					if (xpc_dictionary_get_int64(event, CFDN_KEY_OP) == CFDN_OP_DELIVER) handleDeliver(event);
				} else if (event == XPC_ERROR_CONNECTION_INTERRUPTED) {
					resubscribe(gConnection);
				}
			});
			xpc_connection_resume(c);
			xpc_object_t hello = xpc_dictionary_create(NULL, NULL, 0);
			xpc_dictionary_set_int64(hello, CFDN_KEY_OP, CFDN_OP_HELLO);
			xpc_object_t reply = xpc_connection_send_message_with_reply_sync(c, hello);
			xpc_release(hello);
			if (xpc_get_type(reply) == XPC_TYPE_DICTIONARY) {
				gConnection = c;
				gState = 1;
			} else {
				xpc_connection_cancel(c);
				xpc_release(c);
			}
			xpc_release(reply);
		}
	}
	xpc_connection_t c = gState == 1 ? gConnection : NULL;
	pthread_mutex_unlock(&gLock);
	return c;
}

void _CFDistributedAddObserver(const void *observer, CFNotificationCallback callBack, CFStringRef name,
                               CFStringRef object, CFNotificationSuspensionBehavior behavior) {
	if (callBack == NULL) return;
	xpc_connection_t c = connection();
	DistributedObserver *o = calloc(1, sizeof(*o));
	o->observer = observer;
	o->callBack = callBack;
	o->name = name != NULL ? CFStringCreateCopy(kCFAllocatorDefault, name) : NULL;
	o->object = object != NULL ? CFStringCreateCopy(kCFAllocatorDefault, object) : NULL;
	o->behavior = behavior;
	pthread_mutex_lock(&gLock);
	o->id = gNextID++;
	CFArrayAppendValue(gObservers, o);
	pthread_mutex_unlock(&gLock);
	if (c != NULL) sendAdd(c, o);
}

static Boolean observerMatches(const DistributedObserver *o, const void *observer, CFStringRef name, CFStringRef object) {
	if (o->observer != observer) return false;
	if (name != NULL && (o->name == NULL || !stringsEqual(o->name, name))) return false;
	if (object != NULL && (o->object == NULL || !stringsEqual(o->object, object))) return false;
	return true;
}

void _CFDistributedRemoveObserver(const void *observer, CFStringRef name, CFStringRef object) {
	xpc_connection_t c = connection();
	pthread_mutex_lock(&gLock);
	for (CFIndex i = CFArrayGetCount(gObservers) - 1; i >= 0; i--) {
		DistributedObserver *o = (DistributedObserver *)CFArrayGetValueAtIndex(gObservers, i);
		if (!observerMatches(o, observer, name, object)) continue;
		if (c != NULL) {
			xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
			xpc_dictionary_set_int64(message, CFDN_KEY_OP, CFDN_OP_REMOVE);
			xpc_dictionary_set_int64(message, CFDN_KEY_ID, o->id);
			xpc_connection_send_message(c, message);
			xpc_release(message);
		}
		CFArrayRemoveValueAtIndex(gObservers, i);
		freeObserver(o);
	}
	pthread_mutex_unlock(&gLock);
}

void _CFDistributedSetSuspended(Boolean suspended) {
	xpc_connection_t c = connection();
	pthread_mutex_lock(&gLock);
	gSuspended = suspended;
	pthread_mutex_unlock(&gLock);
	if (c != NULL) {
		xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
		xpc_dictionary_set_int64(message, CFDN_KEY_OP, CFDN_OP_SUSPEND);
		xpc_dictionary_set_bool(message, CFDN_KEY_SUSPENDED, suspended);
		xpc_connection_send_message(c, message);
		xpc_release(message);
	}
}

Boolean _CFDistributedIsSuspended(void) {
	pthread_mutex_lock(&gLock);
	Boolean suspended = gSuspended;
	pthread_mutex_unlock(&gLock);
	return suspended;
}

// Without the daemon: the same matching and suspension rules, for this process's observers only.
static void postLocally(CFStringRef name, CFStringRef object, CFDictionaryRef userInfo, Boolean immediate) {
	CFMutableArrayRef ids = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
	pthread_mutex_lock(&gLock);
	for (CFIndex i = 0; i < CFArrayGetCount(gObservers); i++) {
		DistributedObserver *o = (DistributedObserver *)CFArrayGetValueAtIndex(gObservers, i);
		if (o->name != NULL && !stringsEqual(o->name, name)) continue;
		if (o->object != NULL && (object == NULL || !stringsEqual(o->object, object))) continue;
		if (!CFDN_ShouldDeliver(gSuspended, immediate, o->behavior)) continue;
		CFNumberRef number = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt64Type, &o->id);
		CFArrayAppendValue(ids, number);
		CFRelease(number);
	}
	pthread_mutex_unlock(&gLock);
	if (CFArrayGetCount(ids) > 0) deliverLocally(ids, name, object, userInfo);
	CFRelease(ids);
}

void _CFDistributedPost(CFStringRef name, CFStringRef object, CFDictionaryRef userInfo, Boolean immediate) {
	if (name == NULL) return;
	if (object != NULL && CFGetTypeID(object) != CFStringGetTypeID()) return;
	CFDataRef data = NULL;
	if (userInfo != NULL) {
		// Only property list values are carried between processes; a notification with anything else is not sent.
		if (!CFPropertyListIsValid(userInfo, kCFPropertyListBinaryFormat_v1_0)) return;
		data = CFPropertyListCreateData(kCFAllocatorDefault, userInfo, kCFPropertyListBinaryFormat_v1_0, 0, NULL);
		if (data == NULL || CFDataGetLength(data) > CFDN_MAX_USERINFO) {
			if (data != NULL) CFRelease(data);
			return;
		}
	}
	xpc_connection_t c = connection();
	if (c == NULL) {
		postLocally(name, object, userInfo, immediate);
	} else {
		xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
		xpc_dictionary_set_int64(message, CFDN_KEY_OP, CFDN_OP_POST);
		xpc_dictionary_set_bool(message, CFDN_KEY_IMMEDIATE, immediate);
		setString(message, CFDN_KEY_NAME, name);
		setString(message, CFDN_KEY_OBJECT, object);
		if (data != NULL) xpc_dictionary_set_data(message, CFDN_KEY_USERINFO, CFDataGetBytePtr(data), (size_t)CFDataGetLength(data));
		xpc_connection_send_message(c, message);
		xpc_release(message);
	}
	if (data != NULL) CFRelease(data);
}
#else
// Plain Mach transport for clients without XPC (the ppc slice), matching LSDMachProtocol.h framing.
#include "CFDistributedNotificationInternal.h"
#include <CoreFoundation/CFArray.h>
#include <CoreFoundation/CFData.h>
#include <CoreFoundation/CFDictionary.h>
#include <CoreFoundation/CFMachPort.h>
#include <CoreFoundation/CFNumber.h>
#include <CoreFoundation/CFPropertyList.h>
#include <CoreFoundation/CFRunLoop.h>
#include <CoreFoundation/CFString.h>
#include <mach/mach.h>
#include <pthread.h>
#include <servers/bootstrap.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <time.h>

typedef struct {
	mach_msg_header_t header;
	mach_msg_body_t body;
	mach_msg_port_descriptor_t port;
	uint8_t length[4];
} CFDNMachHead;

typedef struct {
	int64_t id;
	const void *observer;
	CFNotificationCallback callBack;
	CFStringRef name;
	CFStringRef object;
	CFNotificationSuspensionBehavior behavior;
} DistributedObserver;

typedef struct PendingLocal {
	CFArrayRef ids;
	CFStringRef name;
	CFStringRef object;
	CFDictionaryRef userInfo;
	struct PendingLocal *next;
} PendingLocal;

static pthread_mutex_t gLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t gConnectLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_once_t gOnce = PTHREAD_ONCE_INIT;
static CFMutableArrayRef gObservers;
static int64_t gNextID = 1;
static Boolean gSuspended;
static int gState; // 0 untried, 1 connected, 2 unreachable
static mach_port_t gClientPort = MACH_PORT_NULL, gServerPort = MACH_PORT_NULL;
static time_t gRetryAfter;
static CFRunLoopSourceRef gLocalSource;
static PendingLocal *gPendingHead, *gPendingTail;

static CFNotificationCenterRef centerRef(void) { return CFNotificationCenterGetDistributedCenter(); }
static void freeObserver(DistributedObserver *o) { if (o->name) CFRelease(o->name); if (o->object) CFRelease(o->object); free(o); }
static Boolean stringsEqual(CFStringRef a, CFStringRef b) { return CFStringCompare(a, b, 0) == kCFCompareEqualTo; }
static CFMutableDictionaryRef newDict(void) { return CFDictionaryCreateMutable(kCFAllocatorDefault, 5, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks); }
static Boolean validString(CFStringRef s) {
	if (!s) return true;
	char buf[CFDN_MAX_STRING + 1]; CFIndex used = 0;
	if (!CFStringGetCString(s, buf, sizeof(buf), kCFStringEncodingUTF8)) return false;
	CFStringGetBytes(s, CFRangeMake(0, CFStringGetLength(s)), kCFStringEncodingUTF8, 0, false, NULL, 0, &used);
	return used <= CFDN_MAX_STRING && strlen(buf) == (size_t)used;
}
static void setKey(CFMutableDictionaryRef d, const char *k, CFTypeRef v) {
	if (!d || !v) return;
	CFStringRef key = CFStringCreateWithCString(kCFAllocatorDefault, k, kCFStringEncodingUTF8);
	if (key) { CFDictionarySetValue(d, key, v); CFRelease(key); }
}
static void setInt64(CFMutableDictionaryRef d, const char *k, int64_t v) {
	CFNumberRef n = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt64Type, &v);
	if (n) { setKey(d, k, n); CFRelease(n); }
}
static void setString(CFMutableDictionaryRef d, const char *k, CFStringRef v) { if (v) setKey(d, k, v); }
static CFDictionaryRef cfdnMachParse(const mach_msg_header_t *msg, mach_port_t *outPort) {
	if (outPort) *outPort = MACH_PORT_NULL;
	if (!msg || !(msg->msgh_bits & MACH_MSGH_BITS_COMPLEX) || msg->msgh_size < sizeof(CFDNMachHead)) return NULL;
	const CFDNMachHead *head = (const CFDNMachHead *)msg;
	if (head->body.msgh_descriptor_count != 1 || head->port.type != MACH_MSG_PORT_DESCRIPTOR) return NULL;
	uint32_t len = 0;
	for (int i = 0; i < 4; i++) len |= (uint32_t)head->length[i] << (8 * i);
	if (len > msg->msgh_size - sizeof(CFDNMachHead) || len > CFDN_MACH_MAX_PAYLOAD) return NULL;
	CFDictionaryRef dict = NULL;
	if (len > 0) {
		CFDataRef data = CFDataCreateWithBytesNoCopy(kCFAllocatorDefault, (const UInt8 *)(head + 1), (CFIndex)len, kCFAllocatorNull);
		CFPropertyListRef pl = data ? CFPropertyListCreateWithData(kCFAllocatorDefault, data, kCFPropertyListImmutable, NULL, NULL) : NULL;
		if (data) CFRelease(data);
		if (!pl || CFGetTypeID(pl) != CFDictionaryGetTypeID()) { if (pl) CFRelease(pl); return NULL; }
		dict = (CFDictionaryRef)pl;
	} else {
		dict = CFDictionaryCreate(kCFAllocatorDefault, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	}
	if (outPort) *outPort = head->port.name;
	return dict;
}
static mach_msg_header_t *cfdnMachBuild(mach_msg_id_t msgid, CFDictionaryRef dict, mach_port_t port, mach_msg_type_name_t disp, mach_msg_size_t *outSize) {
	CFDataRef pl = dict ? CFPropertyListCreateData(kCFAllocatorDefault, dict, kCFPropertyListBinaryFormat_v1_0, 0, NULL) : NULL;
	CFIndex len = pl ? CFDataGetLength(pl) : 0;
	if (len < 0 || (uint64_t)len > CFDN_MACH_MAX_PAYLOAD) { if (pl) CFRelease(pl); return NULL; }
	mach_msg_size_t size = (mach_msg_size_t)((sizeof(CFDNMachHead) + (size_t)len + 3) & ~(size_t)3);
	CFDNMachHead *head = calloc(1, size);
	if (!head) { if (pl) CFRelease(pl); return NULL; }
	head->header.msgh_bits = MACH_MSGH_BITS_COMPLEX; head->header.msgh_size = size; head->header.msgh_id = msgid;
	head->body.msgh_descriptor_count = 1; head->port.name = port;
	head->port.disposition = port != MACH_PORT_NULL ? disp : MACH_MSG_TYPE_COPY_SEND;
	head->port.type = MACH_MSG_PORT_DESCRIPTOR;
	for (int i = 0; i < 4; i++) head->length[i] = (uint8_t)((uint32_t)len >> (8 * i));
	if (pl) { memcpy(head + 1, CFDataGetBytePtr(pl), (size_t)len); CFRelease(pl); }
	*outSize = size;
	return &head->header;
}
static void invokeObservers(CFArrayRef ids, CFStringRef name, CFStringRef object, CFDictionaryRef userInfo) {
	for (CFIndex i = 0, count = CFArrayGetCount(ids); i < count; i++) {
		CFTypeRef elem = CFArrayGetValueAtIndex(ids, i);
		int64_t id = 0;
		if (!elem || CFGetTypeID(elem) != CFNumberGetTypeID() || !CFNumberGetValue((CFNumberRef)elem, kCFNumberSInt64Type, &id)) continue;
		DistributedObserver copy; Boolean found = false;
		pthread_mutex_lock(&gLock);
		for (CFIndex j = 0, n = CFArrayGetCount(gObservers); j < n; j++) {
			DistributedObserver *o = (DistributedObserver *)CFArrayGetValueAtIndex(gObservers, j);
			if (o->id == id) { copy = *o; found = true; break; }
		}
		pthread_mutex_unlock(&gLock);
		if (found) copy.callBack(centerRef(), (void *)copy.observer, name, object, userInfo);
	}
}
static void drainLocalPending(void *info) {
	for (;;) {
		pthread_mutex_lock(&gLock);
		PendingLocal *item = gPendingHead;
		if (item) { gPendingHead = item->next; if (!gPendingHead) gPendingTail = NULL; }
		pthread_mutex_unlock(&gLock);
		if (!item) break;
		invokeObservers(item->ids, item->name, item->object, item->userInfo);
		CFRelease(item->ids); CFRelease(item->name);
		if (item->object) CFRelease(item->object);
		if (item->userInfo) CFRelease(item->userInfo);
		free(item);
	}
}
static void deliverLocally(CFArrayRef ids, CFStringRef name, CFStringRef object, CFDictionaryRef userInfo) {
	PendingLocal *item = calloc(1, sizeof(*item));
	if (!item) return;
	item->ids = CFRetain(ids); item->name = CFRetain(name);
	item->object = object ? CFRetain(object) : NULL; item->userInfo = userInfo ? CFRetain(userInfo) : NULL;
	pthread_mutex_lock(&gLock);
	if (gPendingTail) gPendingTail->next = item; else gPendingHead = item;
	gPendingTail = item;
	pthread_mutex_unlock(&gLock);
	if (gLocalSource) { CFRunLoopSourceSignal(gLocalSource); CFRunLoopWakeUp(CFRunLoopGetMain()); }
}
static void handleDeliverDict(CFDictionaryRef dict) {
	CFArrayRef ids = (CFArrayRef)CFDictionaryGetValue(dict, CFSTR(CFDN_KEY_IDS));
	CFStringRef name = (CFStringRef)CFDictionaryGetValue(dict, CFSTR(CFDN_KEY_NAME));
	if (!ids || CFGetTypeID(ids) != CFArrayGetTypeID() || !name || CFGetTypeID(name) != CFStringGetTypeID()) return;
	CFStringRef object = (CFStringRef)CFDictionaryGetValue(dict, CFSTR(CFDN_KEY_OBJECT));
	if (object && CFGetTypeID(object) != CFStringGetTypeID()) object = NULL;
	CFDictionaryRef userInfo = NULL;
	CFDataRef data = (CFDataRef)CFDictionaryGetValue(dict, CFSTR(CFDN_KEY_USERINFO));
	if (data && CFGetTypeID(data) == CFDataGetTypeID() && CFDataGetLength(data) > 0) {
		CFPropertyListRef pl = CFPropertyListCreateWithData(kCFAllocatorDefault, data, kCFPropertyListImmutable, NULL, NULL);
		if (pl && CFGetTypeID(pl) == CFDictionaryGetTypeID()) userInfo = (CFDictionaryRef)pl;
		else if (pl) CFRelease(pl);
	}
	invokeObservers(ids, name, object, userInfo);
	if (userInfo) CFRelease(userInfo);
}
static void machDeliveryCallback(CFMachPortRef port, void *msg, CFIndex size, void *info) {
	if (!msg || size < (CFIndex)sizeof(CFDNMachHead)) return;
	mach_port_t extra = MACH_PORT_NULL;
	CFDictionaryRef dict = cfdnMachParse((const mach_msg_header_t *)msg, &extra);
	if (extra != MACH_PORT_NULL) mach_port_deallocate(mach_task_self(), extra);
	if (!dict) return;
	CFNumberRef opNum = (CFNumberRef)CFDictionaryGetValue(dict, CFSTR(CFDN_KEY_OP));
	int64_t op = -1;
	if (opNum && CFGetTypeID(opNum) == CFNumberGetTypeID()) CFNumberGetValue(opNum, kCFNumberSInt64Type, &op);
	if (op == CFDN_OP_DELIVER) handleDeliverDict(dict);
	CFRelease(dict);
}
static void setupOnce(void) {
	gObservers = CFArrayCreateMutable(kCFAllocatorDefault, 0, NULL);
	CFRunLoopSourceContext ctx = { 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, drainLocalPending };
	gLocalSource = CFRunLoopSourceCreate(kCFAllocatorDefault, 0, &ctx);
	if (gLocalSource) CFRunLoopAddSource(CFRunLoopGetMain(), gLocalSource, kCFRunLoopCommonModes);
	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &gClientPort) == KERN_SUCCESS) {
		Boolean shouldFree = false;
		CFMachPortRef mp = CFMachPortCreateWithPort(kCFAllocatorDefault, gClientPort, machDeliveryCallback, NULL, &shouldFree);
		if (mp) {
			CFRunLoopSourceRef src = CFMachPortCreateRunLoopSource(kCFAllocatorDefault, mp, 0);
			if (src) { CFRunLoopAddSource(CFRunLoopGetMain(), src, kCFRunLoopCommonModes); CFRelease(src); }
			CFRelease(mp);
		}
	}
}
static kern_return_t sendDictRaw(mach_port_t serverPort, CFDictionaryRef dict) {
	mach_msg_size_t size = 0;
	mach_msg_header_t *msg = cfdnMachBuild(CFDN_MACH_MSGID, dict, MACH_PORT_NULL, 0, &size);
	if (!msg) return KERN_RESOURCE_SHORTAGE;
	msg->msgh_bits |= MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
	msg->msgh_remote_port = serverPort;
	kern_return_t kr = mach_msg(msg, MACH_SEND_MSG | MACH_SEND_TIMEOUT, size, 0, MACH_PORT_NULL, 1000, MACH_PORT_NULL);
	free(msg);
	return kr;
}
static mach_port_t connectLocked(Boolean *didConnect) {
	if (didConnect) *didConnect = false;
	if (gState == 1) return gServerPort;
	if (gClientPort == MACH_PORT_NULL || (gState == 2 && time(NULL) < gRetryAfter)) return MACH_PORT_NULL;
	mach_port_t servicePort = MACH_PORT_NULL, replyPort = MACH_PORT_NULL, newPort = MACH_PORT_NULL;
	if (bootstrap_look_up(bootstrap_port, CFDN_MACH_SERVICE_NAME, &servicePort) != KERN_SUCCESS || servicePort == MACH_PORT_NULL) {
		pthread_mutex_lock(&gLock); gState = 2; gRetryAfter = time(NULL) + 30; pthread_mutex_unlock(&gLock);
		return MACH_PORT_NULL;
	}
	CFMutableDictionaryRef hello = newDict();
	if (hello) setInt64(hello, CFDN_KEY_OP, CFDN_OP_HELLO);
	mach_msg_size_t size = 0;
	mach_msg_header_t *msg = hello ? cfdnMachBuild(CFDN_MACH_MSGID, hello, gClientPort, MACH_MSG_TYPE_MAKE_SEND, &size) : NULL;
	if (hello) CFRelease(hello);
	if (msg && mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &replyPort) == KERN_SUCCESS) {
		msg->msgh_bits |= MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE);
		msg->msgh_remote_port = servicePort; msg->msgh_local_port = replyPort;
		if (mach_msg(msg, MACH_SEND_MSG | MACH_SEND_TIMEOUT, size, 0, MACH_PORT_NULL, 5000, MACH_PORT_NULL) == MACH_MSG_SUCCESS) {
			uint8_t buf[256]; mach_msg_header_t *rep = (mach_msg_header_t *)buf;
			if (mach_msg(rep, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof(buf), replyPort, 5000, MACH_PORT_NULL) == MACH_MSG_SUCCESS) {
				mach_port_t sp = MACH_PORT_NULL;
				CFDictionaryRef rd = rep->msgh_id == CFDN_MACH_MSGID_REPLY ? cfdnMachParse(rep, &sp) : NULL;
				if (rd && sp != MACH_PORT_NULL) newPort = sp; else mach_msg_destroy(rep);
				if (rd) CFRelease(rd);
			}
		}
	}
	free(msg);
	if (replyPort != MACH_PORT_NULL) mach_port_mod_refs(mach_task_self(), replyPort, MACH_PORT_RIGHT_RECEIVE, -1);
	mach_port_deallocate(mach_task_self(), servicePort);
	pthread_mutex_lock(&gLock);
	if (newPort != MACH_PORT_NULL) { gServerPort = newPort; gState = 1; gRetryAfter = 0; if (didConnect) *didConnect = true; }
	else { gState = 2; gRetryAfter = time(NULL) + 30; }
	pthread_mutex_unlock(&gLock);
	return newPort;
}
static CFMutableDictionaryRef makeAddDict(DistributedObserver *o) {
	CFMutableDictionaryRef msg = newDict();
	if (!msg) return NULL;
	setInt64(msg, CFDN_KEY_OP, CFDN_OP_ADD); setInt64(msg, CFDN_KEY_ID, o->id); setInt64(msg, CFDN_KEY_BEHAVIOR, o->behavior);
	setString(msg, CFDN_KEY_NAME, o->name); setString(msg, CFDN_KEY_OBJECT, o->object);
	return msg;
}
// Caller holds gConnectLock: serializes send, port dealloc, reconnect, ADD and REMOVE cleanly.
static Boolean sendLocked(CFDictionaryRef dict, Boolean alreadyInObservers) {
	Boolean didConnect = false;
	mach_port_t port = connectLocked(&didConnect);
	if (port == MACH_PORT_NULL) return false;
	if (!didConnect && dict) {
		kern_return_t kr = sendDictRaw(port, dict);
		if (kr != MACH_SEND_INVALID_DEST) return kr == MACH_MSG_SUCCESS;
		pthread_mutex_lock(&gLock); gServerPort = MACH_PORT_NULL; gState = 0; pthread_mutex_unlock(&gLock);
		mach_port_deallocate(mach_task_self(), port);
		port = connectLocked(&didConnect);
		if (port == MACH_PORT_NULL) return false;
	}
	if (didConnect) {
		pthread_mutex_lock(&gLock);
		CFIndex count = CFArrayGetCount(gObservers);
		CFMutableArrayRef msgs = CFArrayCreateMutable(kCFAllocatorDefault, count, &kCFTypeArrayCallBacks);
		if (msgs) for (CFIndex i = 0; i < count; i++) {
			CFMutableDictionaryRef m = makeAddDict((DistributedObserver *)CFArrayGetValueAtIndex(gObservers, i));
			if (m) { CFArrayAppendValue(msgs, m); CFRelease(m); }
		}
		Boolean suspended = gSuspended;
		pthread_mutex_unlock(&gLock);
		if (msgs) {
			for (CFIndex i = 0, n = CFArrayGetCount(msgs); i < n; i++) sendDictRaw(port, (CFDictionaryRef)CFArrayGetValueAtIndex(msgs, i));
			CFRelease(msgs);
		}
		if (suspended) {
			CFMutableDictionaryRef sm = newDict();
			if (sm) { setInt64(sm, CFDN_KEY_OP, CFDN_OP_SUSPEND); setKey(sm, CFDN_KEY_SUSPENDED, kCFBooleanTrue); sendDictRaw(port, sm); CFRelease(sm); }
		}
		if (alreadyInObservers || !dict) return true;
	}
	return dict ? sendDictRaw(port, dict) == MACH_MSG_SUCCESS : true;
}
void _CFDistributedAddObserver(const void *observer, CFNotificationCallback callBack, CFStringRef name, CFStringRef object, CFNotificationSuspensionBehavior behavior) {
	if (!callBack || !validString(name) || !validString(object)) return;
	pthread_once(&gOnce, setupOnce);
	DistributedObserver *o = calloc(1, sizeof(*o));
	if (!o) return;
	o->observer = observer; o->callBack = callBack; o->behavior = behavior;
	o->name = name ? CFStringCreateCopy(kCFAllocatorDefault, name) : NULL;
	o->object = object ? CFStringCreateCopy(kCFAllocatorDefault, object) : NULL;
	pthread_mutex_lock(&gConnectLock);
	pthread_mutex_lock(&gLock);
	o->id = gNextID++; CFArrayAppendValue(gObservers, o);
	CFMutableDictionaryRef msg = makeAddDict(o);
	pthread_mutex_unlock(&gLock);
	sendLocked(msg, true);
	pthread_mutex_unlock(&gConnectLock);
	if (msg) CFRelease(msg);
}
static Boolean observerMatches(const DistributedObserver *o, const void *observer, CFStringRef name, CFStringRef object) {
	return o->observer == observer && (!name || (o->name && stringsEqual(o->name, name))) && (!object || (o->object && stringsEqual(o->object, object)));
}
void _CFDistributedRemoveObserver(const void *observer, CFStringRef name, CFStringRef object) {
	pthread_once(&gOnce, setupOnce);
	pthread_mutex_lock(&gConnectLock);
	CFMutableArrayRef removedIds = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
	pthread_mutex_lock(&gLock);
	for (CFIndex i = CFArrayGetCount(gObservers) - 1; i >= 0; i--) {
		DistributedObserver *o = (DistributedObserver *)CFArrayGetValueAtIndex(gObservers, i);
		if (!observerMatches(o, observer, name, object)) continue;
		if (removedIds) { CFNumberRef n = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt64Type, &o->id); if (n) { CFArrayAppendValue(removedIds, n); CFRelease(n); } }
		CFArrayRemoveValueAtIndex(gObservers, i); freeObserver(o);
	}
	pthread_mutex_unlock(&gLock);
	if (removedIds) {
		for (CFIndex i = 0, n = CFArrayGetCount(removedIds); i < n; i++) {
			int64_t id = 0; CFNumberGetValue(CFArrayGetValueAtIndex(removedIds, i), kCFNumberSInt64Type, &id);
			CFMutableDictionaryRef msg = newDict();
			if (msg) { setInt64(msg, CFDN_KEY_OP, CFDN_OP_REMOVE); setInt64(msg, CFDN_KEY_ID, id); sendLocked(msg, false); CFRelease(msg); }
		}
		CFRelease(removedIds);
	}
	pthread_mutex_unlock(&gConnectLock);
}
void _CFDistributedSetSuspended(Boolean suspended) {
	pthread_once(&gOnce, setupOnce);
	pthread_mutex_lock(&gConnectLock);
	pthread_mutex_lock(&gLock); gSuspended = suspended; pthread_mutex_unlock(&gLock);
	CFMutableDictionaryRef msg = newDict();
	if (msg) { setInt64(msg, CFDN_KEY_OP, CFDN_OP_SUSPEND); setKey(msg, CFDN_KEY_SUSPENDED, suspended ? kCFBooleanTrue : kCFBooleanFalse); sendLocked(msg, false); CFRelease(msg); }
	pthread_mutex_unlock(&gConnectLock);
}
Boolean _CFDistributedIsSuspended(void) {
	pthread_mutex_lock(&gLock); Boolean s = gSuspended; pthread_mutex_unlock(&gLock); return s;
}
static void postLocally(CFStringRef name, CFStringRef object, CFDictionaryRef userInfo, Boolean immediate) {
	CFMutableArrayRef ids = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
	if (!ids) return;
	pthread_mutex_lock(&gLock);
	for (CFIndex i = 0, n = CFArrayGetCount(gObservers); i < n; i++) {
		DistributedObserver *o = (DistributedObserver *)CFArrayGetValueAtIndex(gObservers, i);
		if ((o->name && !stringsEqual(o->name, name)) || (o->object && (!object || !stringsEqual(o->object, object))) || !CFDN_ShouldDeliver(gSuspended, immediate, o->behavior)) continue;
		CFNumberRef num = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt64Type, &o->id);
		if (num) { CFArrayAppendValue(ids, num); CFRelease(num); }
	}
	pthread_mutex_unlock(&gLock);
	if (CFArrayGetCount(ids) > 0) deliverLocally(ids, name, object, userInfo);
	CFRelease(ids);
}
void _CFDistributedPost(CFStringRef name, CFStringRef object, CFDictionaryRef userInfo, Boolean immediate) {
	if (!name || (object && CFGetTypeID(object) != CFStringGetTypeID()) || !validString(name) || !validString(object)) return;
	pthread_once(&gOnce, setupOnce);
	CFDataRef data = NULL;
	if (userInfo) {
		if (!CFPropertyListIsValid(userInfo, kCFPropertyListBinaryFormat_v1_0)) return;
		data = CFPropertyListCreateData(kCFAllocatorDefault, userInfo, kCFPropertyListBinaryFormat_v1_0, 0, NULL);
		if (!data || CFDataGetLength(data) > CFDN_MAX_USERINFO) { if (data) CFRelease(data); return; }
	}
	CFMutableDictionaryRef msg = newDict();
	if (msg) {
		setInt64(msg, CFDN_KEY_OP, CFDN_OP_POST); setKey(msg, CFDN_KEY_IMMEDIATE, immediate ? kCFBooleanTrue : kCFBooleanFalse);
		setString(msg, CFDN_KEY_NAME, name); setString(msg, CFDN_KEY_OBJECT, object); setKey(msg, CFDN_KEY_USERINFO, data);
	}
	pthread_mutex_lock(&gConnectLock);
	Boolean sent = msg && sendLocked(msg, false);
	pthread_mutex_unlock(&gConnectLock);
	if (msg) CFRelease(msg);
	if (!sent) postLocally(name, object, userInfo, immediate);
	if (data) CFRelease(data);
}
#endif /* !__ppc__ */
