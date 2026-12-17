/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Build with blocks and link CoreFoundation. Uses one private unique board.
 * Compare native macOS 26.7.3 controls for signed item keys, lazy reads, and stale generations.
 */
#include <CoreFoundation/CFPasteboard_Private.h>
#include <stdio.h>

#define CHECK(expression) do { \
	if (!(expression)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expression); return 1; } \
} while (0)

typedef struct {
	unsigned calls;
	unsigned released;
	CFDataRef data;
} LegacyProvider;

static CFPasteboardStatus provideLegacy(CFPasteboardRef board, CFPasteboardItemID item, CFStringRef flavor, void *info) {
	LegacyProvider *provider = info;
	++provider->calls;
	return DarlingPasteboardSetData(board, item, flavor, provider->data, 0);
}

static void releaseLegacy(void *info) {
	++((LegacyProvider *)info)->released;
}

int main(void) {
	CFStringRef alpha = CFSTR("org.darling.probe.alpha");
	CFStringRef beta = CFSTR("org.darling.probe.beta");
	CFStringRef gamma = CFSTR("org.darling.probe.gamma");
	CFStringRef refused = CFSTR("org.darling.probe.refused");
	CFStringRef legacy = CFSTR("org.darling.probe.legacy");
	CFPasteboardRef board = CFPasteboardCreateUnique(NULL);
	CHECK(board != NULL);
	CFIndex generation = DarlingPasteboardBeginGeneration(board);
	CHECK(generation != 0);
	CFIndex keys[] = { 4, 0, 2, -1, 1 };
	const UInt8 bytes[] = { 0x11, 0x22, 0x33 };
	CFDataRef payload = CFDataCreate(NULL, bytes, sizeof(bytes));
	CHECK(payload != NULL);
	for (unsigned i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i)
		CHECK(CFPasteboardSetData(board, generation, keys[i], alpha, payload, 0) == 0);

	CFPasteboardItemID first;
	CHECK(CFPasteboardGetItemAtIndex(board, 0, &first) == kCFPasteboardSuccess);
	LegacyProvider oldProvider = { .data = payload };
	const CFPasteboardProviderCallbacks callbacks = { .provide = provideLegacy, .release = releaseLegacy };
	CHECK(CFPasteboardPromiseData(board, first, legacy, 0, &callbacks, &oldProvider) == kCFPasteboardSuccess);

	__block unsigned replacedCalls = 0, betaCalls = 0, gammaCalls = 0, refusedCalls = 0;
	__block Boolean callbackMismatch = false;
	CHECK(CFPasteboardPromiseDataUsingBlock(board, generation, 4, beta, ^Boolean(CFPasteboardRef pb, CFIndex gen, CFIndex key, CFStringRef flavor) {
		++replacedCalls;
		return false;
	}) == 0);
	CHECK(CFPasteboardPromiseDataUsingBlock(board, generation, 4, beta, ^Boolean(CFPasteboardRef pb, CFIndex gen, CFIndex key, CFStringRef flavor) {
		++betaCalls;
		callbackMismatch |= pb != board || gen != generation || key != 4 || !CFEqual(flavor, beta);
		return CFPasteboardSetData(pb, gen, key, flavor, payload, kCFPasteboardFlavorNotSaved) == 0;
	}) == 0);
	CHECK(CFPasteboardPromiseDataUsingBlock(board, generation, 4, gamma, ^Boolean(CFPasteboardRef pb, CFIndex gen, CFIndex key, CFStringRef flavor) {
		++gammaCalls;
		callbackMismatch |= pb != board || gen != generation || key != 4 || !CFEqual(flavor, gamma);
		return CFPasteboardSetData(pb, gen, key, flavor, payload, 0) == 0;
	}) == 0);
	CHECK(CFPasteboardPromiseDataUsingBlock(board, generation, 4, refused, ^Boolean(CFPasteboardRef pb, CFIndex gen, CFIndex key, CFStringRef flavor) {
		++refusedCalls;
		callbackMismatch |= CFPasteboardSetData(pb, gen, key, flavor, payload, 0) != 0;
		return false;
	}) == 0);

	const CFIndex *expectedKeys = keys;
	__block unsigned keyIndex = 0, promisedCount = 0;
	CHECK(CFPasteboardEnumeratePasteboardUsingBlock(board, generation, ^(CFIndex gen, CFIndex key, CFStringRef flavor, CFDataRef data, CFPasteboardFlavorFlags flags) {
		callbackMismatch |= gen != generation || flags != 0;
		if (CFEqual(flavor, alpha)) {
			callbackMismatch |= keyIndex >= 5 || key != expectedKeys[keyIndex] || data == NULL || !CFEqual(data, payload);
			++keyIndex;
		} else {
			callbackMismatch |= key != 4 || data != NULL;
			++promisedCount;
		}
	}) == 0);
	CHECK(keyIndex == 5 && promisedCount == 4 && !callbackMismatch);
	CHECK(betaCalls == 0 && gammaCalls == 0 && refusedCalls == 0 && oldProvider.calls == 0);

	CFDataRef data = NULL;
	CHECK(DarlingPasteboardCopyData(board, first, gamma, &data) == kCFPasteboardSuccess);
	CHECK(data != NULL && CFEqual(data, payload) && gammaCalls == 1 && betaCalls == 0);
	CFRelease(data);
	CHECK(DarlingPasteboardCopyData(board, first, beta, &data) == kCFPasteboardSuccess);
	CHECK(data != NULL && CFEqual(data, payload) && replacedCalls == 0 && betaCalls == 1);
	CFRelease(data);
	CHECK(DarlingPasteboardCopyData(board, first, beta, &data) == kCFPasteboardSuccess && betaCalls == 1);
	CFRelease(data);
	CHECK(DarlingPasteboardCopyData(board, first, refused, &data) == kCFPasteboardNoProvider && data == NULL && refusedCalls == 1);
	CHECK(DarlingPasteboardCopyData(board, first, refused, &data) == kCFPasteboardSuccess && refusedCalls == 1);
	CFRelease(data);
	CHECK(DarlingPasteboardCopyData(board, first, legacy, &data) == kCFPasteboardSuccess && oldProvider.calls == 1);
	CFRelease(data);
	CHECK(!callbackMismatch);

	CFIndex next = DarlingPasteboardBeginGeneration(board);
	CHECK(next != 0 && next != generation && oldProvider.released == 1);
	CHECK(CFPasteboardSetData(board, generation, 4, alpha, payload, 0) == -6);
	CHECK(CFPasteboardPromiseDataUsingBlock(board, generation, 4, beta, ^Boolean(CFPasteboardRef pb, CFIndex gen, CFIndex key, CFStringRef flavor) {
		++replacedCalls;
		return false;
	}) == -6);
	CFIndex count = -1;
	CHECK(CFPasteboardGetItemCount(board, &count) == kCFPasteboardSuccess && count == 0 && replacedCalls == 0);
	CFPasteboardReleaseGlobally(board);
	CFRelease(payload);
	CFRelease(board);
	puts("PASS signed item keys and generation-scoped per-flavor lazy callbacks");
	return 0;
}
