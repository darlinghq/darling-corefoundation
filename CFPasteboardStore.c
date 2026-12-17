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

#if !defined(__ppc__) /* the pasteboard is post-10.5 (see CFPasteboard.c) */

#include "CFPasteboardStore.h"
#include <CoreFoundation/CFDictionary.h>
#include <CoreFoundation/CFNumber.h>
#include <CoreFoundation/CFString.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
	CFStringRef type;
	CFDataRef data;      // NULL while promised
	uint32_t flags;
	uint64_t promiseToken;
	uint64_t order;
	Boolean promised;
	Boolean visible;     // a promise that reads as flagged Promised
} CFPBFlavor;

typedef struct {
	CFPasteboardItemID id;
	CFIndex nativeKey;  // key reported by CoreFoundation, independent of the legacy caller's ID
	CFPBFlavor *flavors;
	CFIndex count;
	CFIndex capacity;
} CFPBItem;

typedef struct {
	CFStringRef name;
	uint64_t changeCount;
	CFPBClient owner;
	CFPBClient creator;      // unique boards only
	Boolean unique;
	CFPBItem *items;
	CFIndex count;
	CFIndex capacity;
	CFPasteboardItemID nextItemID;
	uint64_t nextFlavorOrder;
	uint64_t dataBytes;
	CFURLRef pasteLocation;
} CFPBBoard;

struct __CFPBStore {
	pthread_mutex_t lock;
	CFMutableDictionaryRef boards;   // name -> CFPBBoard* (stored as raw pointers)
	uint64_t initialCount;
	uint64_t totalBytes;     // data held by all boards together
	uint64_t totalFlavors;   // flavor entries of all boards together
	uint64_t totalItems;     // items of all boards together
};

#define STORE_LOCK(s) pthread_mutex_lock(&(s)->lock)
#define STORE_UNLOCK(s) pthread_mutex_unlock(&(s)->lock)

static Boolean nameIsValid(CFStringRef name) {
	if (name == NULL || CFGetTypeID(name) != CFStringGetTypeID()) return false;
	CFIndex length = CFStringGetLength(name);
	if (length == 0) return false;
	CFIndex bytes = 0;
	CFIndex converted = CFStringGetBytes(name, CFRangeMake(0, length), kCFStringEncodingUTF8, 0, false, NULL, 0, &bytes);
	return converted == length && bytes <= CFPB_MAX_NAME_BYTES;
}

static Boolean flavorIsValid(CFStringRef flavor) {
	if (flavor == NULL || CFGetTypeID(flavor) != CFStringGetTypeID()) return false;
	CFIndex length = CFStringGetLength(flavor);
	if (length == 0) return false;
	CFIndex bytes = 0;
	CFIndex converted = CFStringGetBytes(flavor, CFRangeMake(0, length), kCFStringEncodingUTF8, 0, false, NULL, 0, &bytes);
	return converted == length && bytes <= CFPB_MAX_FLAVOR_BYTES;
}

static void flavorDestroy(CFPBFlavor *flavor) {
	CFRelease(flavor->type);
	if (flavor->data != NULL) CFRelease(flavor->data);
}

static void boardClear(CFPBStore *store, CFPBBoard *board) {
	for (CFIndex i = 0; i < board->count; ++i) {
		for (CFIndex k = 0; k < board->items[i].count; ++k) flavorDestroy(&board->items[i].flavors[k]);
		store->totalFlavors -= (uint64_t)board->items[i].count;
		free(board->items[i].flavors);
	}
	store->totalBytes -= board->dataBytes;
	store->totalItems -= (uint64_t)board->count;
	board->count = 0;
	board->nextFlavorOrder = 0;
	board->dataBytes = 0;
	if (board->pasteLocation != NULL) {
		CFRelease(board->pasteLocation);
		board->pasteLocation = NULL;
	}
}

static void boardDestroy(CFPBStore *store, CFPBBoard *board) {
	boardClear(store, board);
	free(board->items);
	CFRelease(board->name);
	free(board);
}

// callers hold the lock
static CFPBBoard *boardFind(CFPBStore *store, CFStringRef name) {
	return (CFPBBoard *)CFDictionaryGetValue(store->boards, name);
}

static CFPBBoard *boardCreate(CFPBStore *store, CFStringRef name, Boolean unique, CFPBClient creator) {
	if (CFDictionaryGetCount(store->boards) >= CFPB_MAX_BOARDS) return NULL;
	CFPBBoard *board = calloc(1, sizeof(*board));
	if (board == NULL) return NULL;
	board->name = CFStringCreateCopy(kCFAllocatorSystemDefault, name);
	board->changeCount = store->initialCount;
	board->unique = unique;
	board->creator = creator;
	board->nextItemID = 0x10000;
	CFDictionarySetValue(store->boards, board->name, board);
	return board;
}

static CFPBItem *itemFind(CFPBBoard *board, CFPasteboardItemID id) {
	for (CFIndex i = 0; i < board->count; ++i) {
		if (board->items[i].id == id) return &board->items[i];
	}
	return NULL;
}

static CFPBItem *itemFindByNativeKey(CFPBBoard *board, CFIndex key) {
	for (CFIndex i = 0; i < board->count; ++i) {
		if (board->items[i].nativeKey == key) return &board->items[i];
	}
	return NULL;
}

static CFPBItem *itemAppend(CFPBStore *store, CFPBBoard *board, CFPasteboardItemID id, CFIndex nativeKey) {
	if (board->count >= CFPB_MAX_ITEMS || store->totalItems >= CFPB_MAX_TOTAL_ITEMS) return NULL;
	if (board->count == board->capacity) {
		CFIndex capacity = board->capacity ? board->capacity * 2 : 4;
		CFPBItem *grown = realloc(board->items, capacity * sizeof(CFPBItem));
		if (grown == NULL) return NULL;
		board->items = grown;
		board->capacity = capacity;
	}
	CFPBItem *item = &board->items[board->count++];
	store->totalItems++;
	memset(item, 0, sizeof(*item));
	item->id = id;
	item->nativeKey = nativeKey;
	return item;
}

static CFIndex nextNativeKey(CFPBBoard *board) {
	CFIndex key = board->count + 1;
	while (itemFindByNativeKey(board, key) != NULL) ++key;
	return key;
}

static CFPBFlavor *flavorFind(CFPBItem *item, CFStringRef type) {
	for (CFIndex i = 0; i < item->count; ++i) {
		if (CFEqual(item->flavors[i].type, type)) return &item->flavors[i];
	}
	return NULL;
}

CFPBStore *_CFPBStoreCreate(uint64_t initialCount) {
	CFPBStore *store = calloc(1, sizeof(*store));
	if (store == NULL) return NULL;
	pthread_mutex_init(&store->lock, NULL);
	store->boards = CFDictionaryCreateMutable(kCFAllocatorSystemDefault, 0, &kCFTypeDictionaryKeyCallBacks, NULL);
	store->initialCount = initialCount;
	// The standard boards exist from the start, so a client that makes the store hold as many boards as it allows
	// cannot keep the standard ones from being created later.
	CFStringRef const standard[] = { kCFPasteboardGeneral, kCFPasteboardFind, __kCFPasteboardDrag,
		CFSTR("Apple CFPasteboard font"), CFSTR("Apple CFPasteboard ruler") };
	for (size_t i = 0; i < sizeof(standard) / sizeof(standard[0]); ++i) boardCreate(store, standard[i], false, NULL);
	return store;
}

CFPasteboardStatus _CFPBStoreOpen(CFPBStore *store, CFStringRef name) {
	if (!nameIsValid(name)) return kCFPasteboardInvalid;
	STORE_LOCK(store);
	CFPasteboardStatus status = kCFPasteboardSuccess;
	if (boardFind(store, name) == NULL && boardCreate(store, name, false, NULL) == NULL) status = kCFPasteboardTooLarge;
	STORE_UNLOCK(store);
	return status;
}

CFPasteboardStatus _CFPBStoreCreateUnique(CFPBStore *store, CFPBClient creator, CFStringRef *name) {
	STORE_LOCK(store);
	CFPasteboardStatus status = kCFPasteboardTooLarge;
	for (int attempt = 0; attempt < 8; ++attempt) {
		uint64_t random = ((uint64_t)arc4random() << 32 | arc4random()) & 0xffffffffffffULL;
		CFStringRef candidate = CFStringCreateWithFormat(kCFAllocatorSystemDefault, NULL, CFSTR("CFPasteboardUnique-%012llx"), (unsigned long long)random);
		if (boardFind(store, candidate) == NULL) {
			if (boardCreate(store, candidate, true, creator) != NULL) {
				*name = candidate;
				status = kCFPasteboardSuccess;
			} else {
				CFRelease(candidate);
			}
			break;
		}
		CFRelease(candidate);
	}
	STORE_UNLOCK(store);
	return status;
}

CFPasteboardStatus _CFPBStoreReleaseUnique(CFPBStore *store, CFStringRef name, CFPBClient client) {
	if (!nameIsValid(name)) return kCFPasteboardInvalid;
	STORE_LOCK(store);
	CFPasteboardStatus status = kCFPasteboardInvalid;
	CFPBBoard *board = boardFind(store, name);
	if (board != NULL && board->unique && board->creator == client) {
		CFDictionaryRemoveValue(store->boards, board->name);
		boardDestroy(store, board);
		status = kCFPasteboardSuccess;
	}
	STORE_UNLOCK(store);
	return status;
}

CFPasteboardStatus _CFPBStoreBegin(CFPBStore *store, CFStringRef name, CFPBClient client, uint64_t *newCount, CFPBClient *previousOwner) {
	if (!nameIsValid(name)) return kCFPasteboardInvalid;
	STORE_LOCK(store);
	CFPBBoard *board = boardFind(store, name);
	if (board == NULL) board = boardCreate(store, name, false, NULL);
	CFPasteboardStatus status = kCFPasteboardTooLarge;
	if (board != NULL) {
		boardClear(store, board);
		*previousOwner = board->owner;
		board->owner = client;
		*newCount = ++board->changeCount;
		status = kCFPasteboardSuccess;
	}
	STORE_UNLOCK(store);
	return status;
}

CFPasteboardStatus _CFPBStoreGetInfo(CFPBStore *store, CFStringRef name, uint64_t *count, CFIndex *itemCount, CFPBClient *owner) {
	if (!nameIsValid(name)) return kCFPasteboardInvalid;
	STORE_LOCK(store);
	CFPBBoard *board = boardFind(store, name);
	if (board == NULL) board = boardCreate(store, name, false, NULL);
	CFPasteboardStatus status = kCFPasteboardTooLarge;
	if (board != NULL) {
		if (count) *count = board->changeCount;
		if (itemCount) *itemCount = board->count;
		if (owner) *owner = board->owner;
		status = kCFPasteboardSuccess;
	}
	STORE_UNLOCK(store);
	return status;
}

CFPasteboardStatus _CFPBStoreItemAt(CFPBStore *store, CFStringRef name, CFIndex index, CFPasteboardItemID *item) {
	if (!nameIsValid(name)) return kCFPasteboardInvalid;
	STORE_LOCK(store);
	CFPBBoard *board = boardFind(store, name);
	CFPasteboardStatus status = kCFPasteboardBadIndex;
	if (board != NULL && index >= 0 && index < board->count) {
		*item = board->items[index].id;
		status = kCFPasteboardSuccess;
	}
	STORE_UNLOCK(store);
	return status;
}

CFPasteboardStatus _CFPBStoreAddItem(CFPBStore *store, CFStringRef name, CFPBClient client, CFPasteboardItemID *item) {
	if (!nameIsValid(name)) return kCFPasteboardInvalid;
	STORE_LOCK(store);
	CFPBBoard *board = boardFind(store, name);
	CFPasteboardStatus status = kCFPasteboardNotOwner;
	if (board != NULL && board->owner == client) {
		while (itemFind(board, board->nextItemID) != NULL) board->nextItemID++;
		CFPBItem *added = itemAppend(store, board, board->nextItemID, nextNativeKey(board));
		if (added != NULL) {
			*item = board->nextItemID++;
			status = kCFPasteboardSuccess;
		} else {
			status = kCFPasteboardTooLarge;
		}
	}
	STORE_UNLOCK(store);
	return status;
}

CFPasteboardStatus _CFPBStoreCopyFlavors(CFPBStore *store, CFStringRef name, CFPasteboardItemID item, CFArrayRef *flavors) {
	if (!nameIsValid(name)) return kCFPasteboardInvalid;
	STORE_LOCK(store);
	CFPBBoard *board = boardFind(store, name);
	CFPBItem *found = board ? itemFind(board, item) : NULL;
	CFPasteboardStatus status = kCFPasteboardBadItem;
	if (found != NULL) {
		CFMutableArrayRef types = CFArrayCreateMutable(kCFAllocatorSystemDefault, found->count, &kCFTypeArrayCallBacks);
		for (CFIndex i = 0; i < found->count; ++i) CFArrayAppendValue(types, found->flavors[i].type);
		*flavors = types;
		status = kCFPasteboardSuccess;
	}
	STORE_UNLOCK(store);
	return status;
}

typedef struct {
	const CFPBFlavor *flavor;
	CFIndex itemKey;
} CFPBOrderedFlavor;

static int compareFlavorOrder(const void *left, const void *right) {
	uint64_t a = ((const CFPBOrderedFlavor *)left)->flavor->order;
	uint64_t b = ((const CFPBOrderedFlavor *)right)->flavor->order;
	return (a > b) - (a < b);
}

CFPasteboardStatus _CFPBStoreCopyItemsAndFlavors(CFPBStore *store, CFStringRef name, int64_t requestedGeneration,
		uint64_t *observedGeneration, CFArrayRef *keys, CFArrayRef *flavors) {
	if (!nameIsValid(name)) return kCFPasteboardInvalid;
	STORE_LOCK(store);
	CFPBBoard *board = boardFind(store, name);
	if (board == NULL) {
		STORE_UNLOCK(store);
		return kCFPasteboardInvalid;
	}
	*observedGeneration = board->changeCount;
	if (requestedGeneration != -1 && (requestedGeneration < 0 || (uint64_t)requestedGeneration != board->changeCount)) {
		STORE_UNLOCK(store);
		return kCFPasteboardStaleGeneration;
	}

	CFIndex count = 0;
	for (CFIndex i = 0; i < board->count; ++i) count += board->items[i].count;
	CFPBOrderedFlavor *ordered = count > 0 ? malloc(count * sizeof(*ordered)) : NULL;
	if (count > 0 && ordered == NULL) {
		STORE_UNLOCK(store);
		return kCFPasteboardTooLarge;
	}
	CFIndex index = 0;
	for (CFIndex i = 0; i < board->count; ++i) {
		const CFPBItem *item = &board->items[i];
		for (CFIndex j = 0; j < item->count; ++j) {
			ordered[index++] = (CFPBOrderedFlavor){ &item->flavors[j], item->nativeKey };
		}
	}
	if (count > 1) qsort(ordered, count, sizeof(*ordered), compareFlavorOrder);
	CFMutableArrayRef itemKeys = CFArrayCreateMutable(kCFAllocatorSystemDefault, count, &kCFTypeArrayCallBacks);
	CFMutableArrayRef types = CFArrayCreateMutable(kCFAllocatorSystemDefault, count, &kCFTypeArrayCallBacks);
	bool complete = itemKeys != NULL && types != NULL;
	for (CFIndex i = 0; complete && i < count; ++i) {
		int64_t key = ordered[i].itemKey;
		CFNumberRef value = CFNumberCreate(kCFAllocatorSystemDefault, kCFNumberSInt64Type, &key);
		if (value == NULL) {
			complete = false;
			break;
		}
		CFArrayAppendValue(itemKeys, value);
		CFArrayAppendValue(types, ordered[i].flavor->type);
		CFRelease(value);
	}
	free(ordered);
	STORE_UNLOCK(store);
	if (!complete) {
		if (itemKeys != NULL) CFRelease(itemKeys);
		if (types != NULL) CFRelease(types);
		return kCFPasteboardTooLarge;
	}
	*keys = itemKeys;
	*flavors = types;
	return kCFPasteboardSuccess;
}

CFPasteboardStatus _CFPBStoreNextFlavor(CFPBStore *store, CFStringRef name, uint64_t generation,
		CFIndex *itemIndex, CFIndex *flavorIndex, CFIndex *itemKey, CFStringRef *type, CFDataRef *data, uint32_t *flags) {
	*type = NULL;
	*data = NULL;
	if (!nameIsValid(name) || *itemIndex < 0 || *flavorIndex < 0) return kCFPasteboardInvalid;

	STORE_LOCK(store);
	CFPBBoard *board = boardFind(store, name);
	CFPasteboardStatus status = kCFPasteboardInvalid;
	if (board != NULL && board->changeCount == generation) {
		status = kCFPasteboardSuccess;
		while (*itemIndex < board->count) {
			CFPBItem *item = &board->items[*itemIndex];
			if (*flavorIndex < item->count) {
				CFPBFlavor *entry = &item->flavors[*flavorIndex];
				*itemKey = item->nativeKey;
				*type = CFRetain(entry->type);
				if (entry->data != NULL) *data = CFRetain(entry->data);
				*flags = entry->flags | (entry->promised && entry->visible ? kCFPasteboardFlavorPromised : 0);
				break;
			}
			++*itemIndex;
			*flavorIndex = 0;
		}
	}
	STORE_UNLOCK(store);
	return status;
}

static CFPasteboardStatus readFlavor(CFPBStore *store, CFStringRef name, CFPasteboardItemID item, CFStringRef flavor,
		uint32_t *flags, Boolean *promised, CFDataRef *data, CFPBPromiseInfo *promise, const uint64_t *expected) {
	if (!nameIsValid(name) || !flavorIsValid(flavor)) return kCFPasteboardInvalid;
	STORE_LOCK(store);
	CFPBBoard *board = boardFind(store, name);
	if (board != NULL && promise != NULL) {
		promise->generation = board->changeCount;
		promise->owner = board->owner;
	}
	if (expected != NULL && (board == NULL || board->changeCount != *expected)) {
		STORE_UNLOCK(store);
		return kCFPasteboardStaleGeneration;
	}
	CFPBItem *found = board == NULL ? NULL : (expected == NULL ? itemFind(board, item) : itemFindByNativeKey(board, (CFIndex)item));
	CFPasteboardStatus status = kCFPasteboardBadItem;
	if (found != NULL) {
		CFPBFlavor *entry = flavorFind(found, flavor);
		status = kCFPasteboardBadFlavor;
		if (entry != NULL) {
			if (flags) *flags = entry->flags | (entry->promised && entry->visible ? kCFPasteboardFlavorPromised : 0);
			if (promised) *promised = entry->promised;
			if (data) *data = entry->data ? CFRetain(entry->data) : NULL;
			if (promise != NULL) {
				promise->token = entry->promiseToken;
				promise->item = found->id;
			}
			status = kCFPasteboardSuccess;
		}
	}
	STORE_UNLOCK(store);
	return status;
}

CFPasteboardStatus _CFPBStoreGetFlavor(CFPBStore *store, CFStringRef name, CFPasteboardItemID item, CFStringRef flavor,
		uint32_t *flags, Boolean *promised, CFDataRef *data) {
	return readFlavor(store, name, item, flavor, flags, promised, data, NULL, NULL);
}

CFPasteboardStatus _CFPBStoreReadFlavor(CFPBStore *store, CFStringRef name, CFPasteboardItemID item, CFStringRef flavor,
		uint32_t *flags, Boolean *promised, CFDataRef *data, CFPBPromiseInfo *promise) {
	return readFlavor(store, name, item, flavor, flags, promised, data, promise, NULL);
}

CFPasteboardStatus _CFPBStoreReadNativeFlavor(CFPBStore *store, CFStringRef name, uint64_t generation, CFIndex key,
		CFStringRef flavor, CFDataRef *data, CFPBPromiseInfo *promise) {
	return readFlavor(store, name, (CFPasteboardItemID)key, flavor, NULL, NULL, data, promise, &generation);
}

static CFIndex promisesLeftLocked(CFPBBoard *board) {
	CFIndex left = 0;
	for (CFIndex i = 0; i < board->count; ++i) {
		for (CFIndex k = 0; k < board->items[i].count; ++k) {
			if (board->items[i].flavors[k].promised) left++;
		}
	}
	return left;
}

CFPasteboardStatus _CFPBStoreSetFlavor(CFPBStore *store, CFStringRef name, CFPBClient client, CFPasteboardItemID item, CFStringRef flavor,
		CFDataRef data, uint32_t flags, Boolean promised, uint64_t *changeCount, Boolean *hadPromisesLeft) {
	return _CFPBStoreWriteFlavor(store, name, client, item, flavor, data, flags, promised, changeCount, hadPromisesLeft, NULL);
}

CFPasteboardStatus _CFPBStoreWriteFlavor(CFPBStore *store, CFStringRef name, CFPBClient client, CFPasteboardItemID item, CFStringRef flavor,
		CFDataRef data, uint32_t flags, Boolean promised, uint64_t *changeCount, Boolean *hadPromisesLeft, CFPBFlavorWrite *write) {
	if (!nameIsValid(name) || !flavorIsValid(flavor)) return kCFPasteboardInvalid;
	if (data != NULL && CFGetTypeID(data) != CFDataGetTypeID()) return kCFPasteboardInvalid;
	if (promised && data != NULL) return kCFPasteboardInvalid;
	uint64_t length = data ? (uint64_t)CFDataGetLength(data) : 0;
	if (length > CFPB_MAX_FLAVOR_DATA) return kCFPasteboardTooLarge;
	Boolean visible = (flags & kCFPasteboardFlavorPromiseVisible) != 0;
	flags &= ~((uint32_t)kCFPasteboardFlavorPromised | kCFPasteboardFlavorPromiseVisible);

	STORE_LOCK(store);
	CFPBBoard *board = boardFind(store, name);
	CFPasteboardStatus status = kCFPasteboardNotOwner;
	Boolean usesNativeKey = write != NULL && write->usesNativeKey;
	if (usesNativeKey && (board == NULL || write->generation != board->changeCount)) {
		status = kCFPasteboardStaleGeneration;
	} else if (board != NULL && board->owner == client && client != NULL) {
		CFIndex nativeKey = usesNativeKey ? (CFIndex)item : 0;
		CFPBItem *found = usesNativeKey ? itemFindByNativeKey(board, nativeKey) : itemFind(board, item);
		if (found == NULL) {
			if (usesNativeKey) {
				while (itemFind(board, board->nextItemID) != NULL) ++board->nextItemID;
				item = board->nextItemID++;
			} else {
				nativeKey = nextNativeKey(board);
			}
			found = itemAppend(store, board, item, nativeKey);
		}
		CFPBFlavor *entry = found ? flavorFind(found, flavor) : NULL;
		uint64_t previous = (entry && entry->data) ? (uint64_t)CFDataGetLength(entry->data) : 0;
		if (found == NULL) {
			status = kCFPasteboardTooLarge;
		} else if (board->dataBytes - previous + length > CFPB_MAX_BOARD_DATA) {
			status = kCFPasteboardTooLarge;
		} else if (entry == NULL && found->count >= CFPB_MAX_FLAVORS) {
			status = kCFPasteboardTooLarge;
		} else if (store->totalBytes - previous + length > CFPB_MAX_TOTAL_DATA || (entry == NULL && store->totalFlavors >= CFPB_MAX_TOTAL_FLAVORS)) {
			status = kCFPasteboardTooLarge;
		} else {
			if (entry == NULL) {
				if (found->count == found->capacity) {
					CFIndex capacity = found->capacity ? found->capacity * 2 : 4;
					CFPBFlavor *grown = realloc(found->flavors, capacity * sizeof(CFPBFlavor));
					if (grown == NULL) { STORE_UNLOCK(store); return kCFPasteboardTooLarge; }
					found->flavors = grown;
					found->capacity = capacity;
				}
				entry = &found->flavors[found->count++];
				store->totalFlavors++;
				memset(entry, 0, sizeof(*entry));
				entry->type = CFStringCreateCopy(kCFAllocatorSystemDefault, flavor);
				entry->order = board->nextFlavorOrder++;
			} else if (entry->data != NULL) {
				CFRelease(entry->data);
				entry->data = NULL;
			}
			board->dataBytes = board->dataBytes - previous + length;
			store->totalBytes = store->totalBytes - previous + length;
			entry->data = data ? CFDataCreateCopy(kCFAllocatorSystemDefault, data) : (promised ? NULL : CFDataCreate(kCFAllocatorSystemDefault, NULL, 0));
			entry->flags = flags;
			entry->promised = promised;
			entry->visible = promised && visible;
			if (write != NULL) write->replacedPromiseToken = entry->promiseToken;
			entry->promiseToken = promised && write != NULL ? write->promiseToken : 0;
			status = kCFPasteboardSuccess;
		}
		if (hadPromisesLeft) *hadPromisesLeft = promisesLeftLocked(board) > 0;
		if (changeCount) *changeCount = board->changeCount;
	}
	STORE_UNLOCK(store);
	return status;
}

CFPasteboardStatus _CFPBStorePromisesLeft(CFPBStore *store, CFStringRef name, CFIndex *count) {
	if (!nameIsValid(name)) return kCFPasteboardInvalid;
	STORE_LOCK(store);
	CFPBBoard *board = boardFind(store, name);
	*count = board ? promisesLeftLocked(board) : 0;
	STORE_UNLOCK(store);
	return kCFPasteboardSuccess;
}

CFPasteboardStatus _CFPBStoreSetPasteLocation(CFPBStore *store, CFStringRef name, CFURLRef location) {
	if (!nameIsValid(name) || location == NULL || CFGetTypeID(location) != CFURLGetTypeID()) return kCFPasteboardInvalid;
	STORE_LOCK(store);
	CFPBBoard *board = boardFind(store, name);
	CFPasteboardStatus status = kCFPasteboardInvalid;
	if (board != NULL) {
		if (board->pasteLocation != NULL) CFRelease(board->pasteLocation);
		board->pasteLocation = CFRetain(location);
		status = kCFPasteboardSuccess;
	}
	STORE_UNLOCK(store);
	return status;
}

CFPasteboardStatus _CFPBStoreCopyPasteLocation(CFPBStore *store, CFStringRef name, CFURLRef *location) {
	if (!nameIsValid(name)) return kCFPasteboardInvalid;
	STORE_LOCK(store);
	CFPBBoard *board = boardFind(store, name);
	*location = (board && board->pasteLocation) ? CFRetain(board->pasteLocation) : NULL;
	STORE_UNLOCK(store);
	return kCFPasteboardSuccess;
}

void _CFPBStoreClientGone(CFPBStore *store, CFPBClient client) {
	STORE_LOCK(store);
	CFIndex count = CFDictionaryGetCount(store->boards);
	CFPBBoard **boards = malloc((count ? count : 1) * sizeof(*boards));
	if (boards != NULL) {
		CFDictionaryGetKeysAndValues(store->boards, NULL, (const void **)boards);
		for (CFIndex i = 0; i < count; ++i) {
			CFPBBoard *board = boards[i];
			if (board->unique && board->creator == client) {
				CFDictionaryRemoveValue(store->boards, board->name);
				boardDestroy(store, board);
			} else if (board->owner == client) {
				// promises of a departed owner can never be kept: drop those flavors
				for (CFIndex a = 0; a < board->count; ++a) {
					CFPBItem *item = &board->items[a];
					for (CFIndex b = 0; b < item->count;) {
						if (item->flavors[b].promised) {
							flavorDestroy(&item->flavors[b]);
							store->totalFlavors--;
							memmove(&item->flavors[b], &item->flavors[b + 1], (item->count - b - 1) * sizeof(CFPBFlavor));
							item->count--;
						} else {
							b++;
						}
					}
				}
				board->owner = NULL;
			}
		}
		free(boards);
	}
	STORE_UNLOCK(store);
}
#endif /* !__ppc__ */
