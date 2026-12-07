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

// The messages of the Mach transport of the pasteboard protocol; see CFPasteboardMach.h.

#include "CFPasteboardMach.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
	mach_msg_header_t header;
	mach_msg_body_t body;
	mach_msg_port_descriptor_t port;
	mach_msg_ool_descriptor_t payload;
} CFPBMachMessage;

typedef struct {
	CFPBMachMessage message;
	mach_msg_max_trailer_t trailer;
} CFPBMachReceived;

// The message for the dictionary; *plist holds the payload until the message was sent
static void buildMessage(CFPBMachMessage *message, mach_msg_id_t msgid, CFDictionaryRef dictionary, mach_port_t port,
		mach_msg_type_name_t disposition, CFDataRef *plist) {
	*plist = dictionary ? CFPropertyListCreateData(kCFAllocatorSystemDefault, dictionary, kCFPropertyListBinaryFormat_v1_0, 0, NULL) : NULL;
	memset(message, 0, sizeof(*message));
	message->header.msgh_bits = MACH_MSGH_BITS_COMPLEX;
	message->header.msgh_size = sizeof(*message);
	message->header.msgh_id = msgid;
	message->body.msgh_descriptor_count = 2;
	message->port.name = port;
	message->port.disposition = port != MACH_PORT_NULL ? disposition : MACH_MSG_TYPE_COPY_SEND;
	message->port.type = MACH_MSG_PORT_DESCRIPTOR;
	message->payload.address = *plist ? (void *)CFDataGetBytePtr(*plist) : NULL;
	message->payload.size = *plist ? (mach_msg_size_t)CFDataGetLength(*plist) : 0;
	message->payload.deallocate = false;
	message->payload.copy = MACH_MSG_VIRTUAL_COPY;
	message->payload.type = MACH_MSG_OOL_DESCRIPTOR;
}

Boolean _CFPBMachConsume(mach_msg_header_t *header, CFDictionaryRef *outDictionary, mach_port_t *outPort) {
	*outDictionary = NULL;
	if (outPort != NULL) *outPort = MACH_PORT_NULL;
	CFPBMachMessage *message = (CFPBMachMessage *)header;
	if (!(header->msgh_bits & MACH_MSGH_BITS_COMPLEX) || header->msgh_size < sizeof(CFPBMachMessage) ||
			message->body.msgh_descriptor_count != 2 || message->port.type != MACH_MSG_PORT_DESCRIPTOR ||
			message->payload.type != MACH_MSG_OOL_DESCRIPTOR) {
		mach_msg_destroy(header);
		return false;
	}
	CFPropertyListRef plist = NULL;
	if (message->payload.size > 0 && message->payload.address != NULL) {
		CFDataRef data = CFDataCreateWithBytesNoCopy(kCFAllocatorSystemDefault, message->payload.address, message->payload.size, kCFAllocatorNull);
		if (data != NULL) {
			plist = CFPropertyListCreateWithData(kCFAllocatorSystemDefault, data, kCFPropertyListImmutable, NULL, NULL);
			CFRelease(data);
		}
		vm_deallocate(mach_task_self(), (vm_address_t)message->payload.address, message->payload.size);
		message->payload.address = NULL;
		message->payload.size = 0;
	} else {
		plist = CFDictionaryCreate(kCFAllocatorSystemDefault, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	}
	if (plist == NULL || CFGetTypeID(plist) != CFDictionaryGetTypeID()) {
		if (plist != NULL) CFRelease(plist);
		mach_msg_destroy(header);
		return false;
	}
	*outDictionary = (CFDictionaryRef)plist;
	if (outPort != NULL) *outPort = message->port.name;
	else if (message->port.name != MACH_PORT_NULL) mach_port_deallocate(mach_task_self(), message->port.name);
	return true;
}

kern_return_t _CFPBMachReply(mach_port_t replyPort, mach_msg_id_t requestID, CFDictionaryRef dictionary) {
	if (replyPort == MACH_PORT_NULL) return KERN_INVALID_ARGUMENT;
	CFPBMachMessage message;
	CFDataRef plist;
	buildMessage(&message, requestID + CFPB_MACH_MSGID_REPLY_OFFSET, dictionary, MACH_PORT_NULL, 0, &plist);
	message.header.msgh_bits |= MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0);
	message.header.msgh_remote_port = replyPort;
	kern_return_t kr = mach_msg(&message.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof(message), 0, MACH_PORT_NULL, 1000, MACH_PORT_NULL);
	// a reply that could not be sent still consumed nothing: the send-once right is given back
	if (kr != MACH_MSG_SUCCESS) mach_port_deallocate(mach_task_self(), replyPort);
	if (plist != NULL) CFRelease(plist);
	return kr;
}

kern_return_t _CFPBMachSend(mach_port_t dest, mach_msg_id_t msgid, CFDictionaryRef dictionary, mach_port_t replyPort) {
	CFPBMachMessage message;
	CFDataRef plist;
	buildMessage(&message, msgid, dictionary, MACH_PORT_NULL, 0, &plist);
	message.header.msgh_bits |= MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, replyPort != MACH_PORT_NULL ? MACH_MSG_TYPE_MAKE_SEND_ONCE : 0);
	message.header.msgh_remote_port = dest;
	message.header.msgh_local_port = replyPort;
	// a client that does not take its messages must not hold the sender up
	kern_return_t kr = mach_msg(&message.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof(message), 0, MACH_PORT_NULL, 1000, MACH_PORT_NULL);
	if (plist != NULL) CFRelease(plist);
	return kr;
}

CFDictionaryRef _CFPBMachCall(mach_port_t dest, mach_msg_id_t msgid, CFDictionaryRef dictionary, mach_port_t port,
		mach_msg_type_name_t disposition, int64_t timeoutMs) {
	if (dest == MACH_PORT_NULL) return NULL;
	// a reply port of its own for every call: a reply that comes after the timeout cannot be taken for a later one's
	mach_port_t replyPort = MACH_PORT_NULL;
	if (timeoutMs > 0 && mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &replyPort) != KERN_SUCCESS) return NULL;
	mach_msg_timeout_t timeout = timeoutMs > 0x7fffffff ? 0x7fffffff : (mach_msg_timeout_t)(timeoutMs > 0 ? timeoutMs : 1000);

	CFPBMachMessage message;
	CFDataRef plist;
	buildMessage(&message, msgid, dictionary, port, disposition, &plist);
	message.header.msgh_bits |= MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, replyPort != MACH_PORT_NULL ? MACH_MSG_TYPE_MAKE_SEND_ONCE : 0);
	message.header.msgh_remote_port = dest;
	message.header.msgh_local_port = replyPort;
	kern_return_t kr = mach_msg(&message.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof(message), 0, MACH_PORT_NULL, timeout, MACH_PORT_NULL);
	if (plist != NULL) CFRelease(plist);

	CFDictionaryRef answer = NULL;
	if (kr == MACH_MSG_SUCCESS && replyPort != MACH_PORT_NULL) {
		CFPBMachReceived received;
		kr = mach_msg(&received.message.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof(received), replyPort, timeout, MACH_PORT_NULL);
		if (kr == MACH_MSG_SUCCESS) {
			if (received.message.header.msgh_id == msgid + CFPB_MACH_MSGID_REPLY_OFFSET) _CFPBMachConsume(&received.message.header, &answer, NULL);
			else mach_msg_destroy(&received.message.header);
		}
	}
	if (replyPort != MACH_PORT_NULL) mach_port_mod_refs(mach_task_self(), replyPort, MACH_PORT_RIGHT_RECEIVE, -1);
	return answer;
}
