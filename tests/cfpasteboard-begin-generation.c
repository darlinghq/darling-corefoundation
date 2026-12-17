/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The native LP64 call returns a status and updates the board's generation.
 * Uses two private unique boards and leaves the shared clipboard untouched.
 */
#include <CoreFoundation/CFPasteboard_Private.h>
#include <stdio.h>

#define CHECK(expression) do { \
	if (!(expression)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expression); return 1; } \
} while (0)

int main(void) {
	CFPasteboardRef board = CFPasteboardCreateUnique(NULL);
	CFPasteboardRef control = CFPasteboardCreateUnique(NULL);
	CHECK(board != NULL && control != NULL);
	CFIndex initial = CFPasteboardGetGenerationCount(board);
	CFIndex controlInitial = CFPasteboardGetGenerationCount(control);
#if __LP64__
	CHECK(CFPasteboardBeginGeneration(board) == 0);
#else
	CHECK(CFPasteboardBeginGeneration(board) == initial + 1);
#endif
	CFIndex current = CFPasteboardGetGenerationCount(board);
	CHECK(current == initial + 1);
	CFPasteboardItemID item;
	CHECK(CFPasteboardAddItem(board, &item) == kCFPasteboardSuccess);
	const UInt8 bytes[] = { 17, 34, 51 };
	CFDataRef data = CFDataCreate(NULL, bytes, sizeof(bytes));
	CHECK(data != NULL);
	CHECK(DarlingPasteboardSetData(board, item, CFSTR("org.darling.probe.existing"), data, 0) == kCFPasteboardSuccess);
	CFRelease(data);
	CFIndex count = 0;
	CHECK(CFPasteboardGetItemCount(board, &count) == kCFPasteboardSuccess && count == 1);
#if __LP64__
	CHECK(CFPasteboardBeginGeneration(board) == 0);
#else
	CHECK(CFPasteboardBeginGeneration(board) == current + 1);
#endif
	CHECK(CFPasteboardGetGenerationCount(board) == current + 1);
	CHECK(CFPasteboardGetGenerationCount(control) == controlInitial);
	CHECK(CFPasteboardGetItemCount(board, &count) == kCFPasteboardSuccess && count == 0);
	CFPasteboardReleaseGlobally(board);
	CFPasteboardReleaseGlobally(control);
	CFRelease(board);
	CFRelease(control);
	puts("PASS begin returns the slice ABI result, clears contents and advances only its board");
	return 0;
}
