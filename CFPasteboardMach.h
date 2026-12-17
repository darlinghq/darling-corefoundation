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

// The plain Mach transport of the pasteboard protocol (CFPasteboardProtocol.h), for clients without XPC.
//
// Code of Mac OS X 10.4 and 10.5 (the ppc slice) has no XPC, no libdispatch and no Blocks, so its CFPasteboard reaches
// the pboard service over plain Mach messages. The operations, their keys and their replies are those of
// CFPasteboardProtocol.h; only the way they travel differs:
//
// - A request goes to the Mach service CFPB_MACH_SERVICE_NAME with message ID CFPB_MACH_MSGID_REQUEST, and carries a
//   send right to the client's push port, which identifies the client (the owner of a generation, of a unique
//   pasteboard) for as long as the port lives. The reply comes back to the request's reply port (a send-once right)
//   with message ID CFPB_MACH_MSGID_REQUEST + CFPB_MACH_MSGID_REPLY_OFFSET.
// - The service tells the client about its promises, its lost generations and changes with CFPB_MACH_MSGID_PUSH
//   messages to the push port (CFPB_OP_PUSH_*). A resolve request has a reply port and is answered with "status".
//
// Every message has the same layout: a complex message with a port descriptor (the push port, or MACH_PORT_NULL)
// and an out-of-line descriptor with the dictionary as a binary property list. The kernel's message path converts
// the header and the descriptors between byte orders, and the property list has its own, so a message reads the same
// in a big-endian and a little-endian process.
//
// Values: strings are CFStrings, data is CFData, booleans are CFBooleans, the integers (int64 and uint64 over XPC) are
// CFNumbers. Lists of flavors and native item keys are CFArrays of CFStrings and CFNumbers, respectively.

#ifndef __CFPASTEBOARDMACH_H__
#define __CFPASTEBOARDMACH_H__

#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>

// Clients without XPC: the ppc slice (Mac OS X 10.4/10.5 API only)
#if defined(__ppc__) || defined(__ppc64__)
#define CFPB_USE_MACH_TRANSPORT 1
#else
#define CFPB_USE_MACH_TRANSPORT 0
#endif

#define CFPB_MACH_SERVICE_NAME "com.apple.pasteboard.1.mach"

#define CFPB_MACH_MSGID_REQUEST 0x50424400 // 'PBD\0': an operation of CFPasteboardProtocol.h, to the service
#define CFPB_MACH_MSGID_PUSH 0x50424401    // CFPB_OP_PUSH_*, to a client
#define CFPB_MACH_MSGID_REPLY_OFFSET 100

#define CFPB_MACH_HIDDEN __attribute__((visibility("hidden")))

// Sends the dictionary (and a right of the port with the disposition, or MACH_PORT_NULL) to dest. With timeoutMs > 0,
// waits as long for the reply and returns its dictionary (+1); with 0, sends without a reply port and returns NULL.
// NULL also on failure or timeout.
CFPB_MACH_HIDDEN CFDictionaryRef _CFPBMachCall(mach_port_t dest, mach_msg_id_t msgid, CFDictionaryRef dictionary,
	mach_port_t port, mach_msg_type_name_t disposition, int64_t timeoutMs);

// Sends a message without waiting: with a reply port (a receive right of the caller) for an answer to come later,
// or MACH_PORT_NULL.
CFPB_MACH_HIDDEN kern_return_t _CFPBMachSend(mach_port_t dest, mach_msg_id_t msgid, CFDictionaryRef dictionary,
	mach_port_t replyPort);

// Sends the reply of a request to its reply port (a send-once right, consumed).
CFPB_MACH_HIDDEN kern_return_t _CFPBMachReply(mach_port_t replyPort, mach_msg_id_t requestID, CFDictionaryRef dictionary);

// Reads a received message: its dictionary (+1) and the port of its descriptor. The out-of-line memory of the message
// is given back. Returns false for a message that does not have the layout above, whose rights and memory are then
// destroyed.
CFPB_MACH_HIDDEN Boolean _CFPBMachConsume(mach_msg_header_t *message, CFDictionaryRef *outDictionary, mach_port_t *outPort);

#endif
