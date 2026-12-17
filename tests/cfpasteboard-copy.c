/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Compare native macOS 26.7.3's CopyData aggregate result using a private unique board.
 */
#include <CoreFoundation/CFPasteboard_Private.h>
#include <stdio.h>

#define CHECK(expression) do { \
	if (!(expression)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expression); return 1; } \
} while (0)

#if __LP64__
static Boolean matches(CFPasteboardDataResult result, CFIndex generation, CFDataRef expected) {
	return result.status == 0 && result.generation == generation && result.data != NULL && CFEqual(result.data, expected);
}

static Boolean fails(CFPasteboardDataResult result, SInt32 status, CFIndex generation) {
	return result.status == status && result.generation == generation && result.data == NULL;
}

int main(void) {
	CFPasteboardRef board = CFPasteboardCreateUnique(NULL);
	CHECK(board != NULL && CFPasteboardBeginGeneration(board) == 0);
	CFIndex generation = CFPasteboardGetGenerationCount(board);
	const CFIndex itemKey = -9;
	const UInt8 bytes[] = {17, 34, 51};
	CFDataRef expected = CFDataCreate(NULL, bytes, sizeof(bytes));
	CHECK(expected != NULL);
	CFStringRef type = CFSTR("org.darling.probe.copy");
	CFStringRef lazy = CFSTR("org.darling.probe.lazy");
	CFStringRef refused = CFSTR("org.darling.probe.refused");
	CFStringRef missing = CFSTR("org.darling.probe.missing");
	CHECK(CFPasteboardSetData(board, generation, itemKey, type, expected, kCFPasteboardFlavorNotSaved) == 0);
	__block unsigned called = 0;
	CHECK(CFPasteboardPromiseDataUsingBlock(board, generation, itemKey, lazy, ^Boolean(CFPasteboardRef pb, CFIndex gen, CFIndex key, CFStringRef flavor) {
		++called;
		return pb == board && gen == generation && key == itemKey &&
			CFPasteboardSetData(pb, gen, key, flavor, expected, kCFPasteboardFlavorNotSaved) == 0;
	}) == 0);
	CHECK(CFPasteboardPromiseDataUsingBlock(board, generation, itemKey, refused, ^Boolean(CFPasteboardRef pb, CFIndex gen, CFIndex key, CFStringRef flavor) {
		(void)pb;
		(void)gen;
		(void)key;
		(void)flavor;
		++called;
		return false;
	}) == 0);

	CFPasteboardDataResult eager = CFPasteboardCopyData(board, generation, itemKey, type);
	CHECK(matches(eager, generation, expected));
	CHECK(fails(CFPasteboardCopyData(board, generation - 1, itemKey, lazy), -6, generation) && called == 0);
	CHECK(fails(CFPasteboardCopyData(board, generation, itemKey + 1, type), -8, generation));
	CHECK(fails(CFPasteboardCopyData(board, generation, itemKey, missing), -9, generation));
	CFPasteboardDataResult first = CFPasteboardCopyData(board, generation, itemKey, lazy);
	CHECK(matches(first, generation, expected) && called == 1);
	CFPasteboardDataResult second = CFPasteboardCopyData(board, generation, itemKey, lazy);
	CHECK(matches(second, generation, expected) && called == 1);
	CHECK(fails(CFPasteboardCopyData(board, generation, itemKey, refused), -11, generation) && called == 2);
	CHECK(CFPasteboardBeginGeneration(board) == 0);
	CHECK(fails(CFPasteboardCopyData(board, generation, itemKey, type), -6, generation + 1));
	CHECK(CFEqual(eager.data, expected) && CFEqual(first.data, expected) && CFEqual(second.data, expected));
	CFRelease(eager.data);
	CFRelease(first.data);
	CFRelease(second.data);
	CFRelease(expected);
	CFPasteboardReleaseGlobally(board);
	CFRelease(board);
	puts("PASS native copy returns status, actual generation and retained lazy or eager data");
	return 0;
}
#else
int main(void) {
	CFPasteboardRef board = CFPasteboardCreateUnique(NULL);
	CHECK(board != NULL && CFPasteboardBeginGeneration(board) > 0);
	const CFPasteboardItemID item = UINT64_C(0x100000005);
	CFStringRef flavor = CFSTR("org.darling.probe.legacy-copy");
	const UInt8 bytes[] = {17, 34, 51};
	CFDataRef expected = CFDataCreate(NULL, bytes, sizeof(bytes));
	CHECK(expected != NULL);
	CHECK(CFPasteboardSetData(board, item, flavor, expected, 0) == kCFPasteboardSuccess);
	CFDataRef data = NULL;
	CHECK(CFPasteboardCopyData(board, item, flavor, &data) == kCFPasteboardSuccess && data != NULL);
	CHECK(CFPasteboardBeginGeneration(board) > 0 && CFEqual(data, expected));
	CFDataRef absent = NULL;
	CHECK(CFPasteboardCopyData(board, item, flavor, &absent) == kCFPasteboardBadItem && absent == NULL);
	CFRelease(data);
	CFRelease(expected);
	CFPasteboardReleaseGlobally(board);
	CFRelease(board);
	puts("PASS legacy copy retains the out-parameter ABI with a 64-bit item identifier");
	return 0;
}
#endif
