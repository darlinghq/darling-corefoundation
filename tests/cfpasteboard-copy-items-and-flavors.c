/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Run against the normal pboard service to check a uniquely named board in two processes.
 * Pass --local to exercise only the owner when building without a service.
 */
#include <CoreFoundation/CFPasteboard_Private.h>
#include <CoreFoundation/CFString.h>
#include <spawn.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>

#define CHECK(expression) do { \
	if (!(expression)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expression); return 1; } \
} while (0)

#if __LP64__ && __BLOCKS__
extern char **environ;

static const CFIndex keys[] = {42, -17, 42, 0, -1, 7, 8, 42, -17};
static const char *names[] = {
	"fixture.A", "fixture.B", "fixture.C", "fixture.zero", "fixture.minus",
	"fixture.sender", "fixture.request", "fixture.promise", "fixture.after"
};

static Boolean matches(CFPasteboardItemsAndFlavorsResult result, CFIndex generation, CFIndex count) {
	if (result.status != 0 || result.generation != generation || result.items == NULL || result.flavors == NULL ||
			CFArrayGetCount(result.items) != count || CFArrayGetCount(result.flavors) != count) return false;
	for (CFIndex i = 0; i < count; ++i) {
		char flavor[32];
		if ((intptr_t)CFArrayGetValueAtIndex(result.items, i) != keys[i] ||
				!CFStringGetCString(CFArrayGetValueAtIndex(result.flavors, i), flavor, sizeof(flavor), kCFStringEncodingUTF8) ||
				strcmp(flavor, names[i]) != 0) return false;
	}
	return true;
}

static Boolean checkCopy(CFPasteboardRef board, CFIndex request, CFIndex generation, CFIndex count) {
	CFPasteboardItemsAndFlavorsResult result = CFPasteboardCopyItemsAndFlavors(board, request);
	Boolean success = matches(result, generation, count);
	if (result.items != NULL) CFRelease(result.items);
	if (result.flavors != NULL) CFRelease(result.flavors);
	return success;
}

static Boolean stale(CFPasteboardRef board, CFIndex request, CFIndex generation) {
	CFPasteboardItemsAndFlavorsResult result = CFPasteboardCopyItemsAndFlavors(board, request);
	return result.status == -6 && result.generation == generation && result.items == NULL && result.flavors == NULL;
}

static int readBoard(const char *boardName) {
	CFStringRef name = CFStringCreateWithCString(NULL, boardName, kCFStringEncodingUTF8);
	CHECK(name != NULL);
	CFPasteboardRef board = CFPasteboardCreate(NULL, name);
	CFRelease(name);
	CHECK(board != NULL);
	CFIndex generation = CFPasteboardGetGenerationCount(board);
	CHECK(checkCopy(board, generation, generation, 9));
	CHECK(checkCopy(board, -1, generation, 9));
	CHECK(stale(board, generation - 1, generation));
	CFRelease(board);
	return 0;
}

static int spawnReader(char *executable, CFPasteboardRef board) {
	char name[256];
	CFStringRef boardName = CFPasteboardCopyName(board);
	CHECK(CFStringGetCString(boardName, name, sizeof(name), kCFStringEncodingUTF8));
	CFRelease(boardName);
	char *args[] = {executable, "--read", name, NULL};
	pid_t child;
	CHECK(posix_spawnp(&child, executable, NULL, NULL, args, environ) == 0);
	int status;
	CHECK(waitpid(child, &status, 0) == child);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
	return 0;
}

int main(int argc, char **argv) {
	if (argc == 3 && strcmp(argv[1], "--read") == 0) return readBoard(argv[2]);
	Boolean local = argc == 2 && strcmp(argv[1], "--local") == 0;
	CHECK(argc == 1 || local);
	CFPasteboardRef board = CFPasteboardCreateUnique(NULL);
	CHECK(board != NULL);
	CHECK(CFPasteboardBeginGeneration(board) == 0);
	CFIndex generation = CFPasteboardGetGenerationCount(board);
	CHECK(checkCopy(board, -1, generation, 0));
	CHECK(stale(board, generation - 1, generation));

	CFDataRef sample = CFDataCreate(NULL, (const UInt8 *)"x", 1);
	CHECK(sample != NULL);
	const CFPasteboardFlavorFlags flags[] = {0, 0, 0, 0, 0, kCFPasteboardFlavorSenderOnly, kCFPasteboardFlavorRequestOnly};
	for (CFIndex i = 0; i < 7; ++i) {
		CFStringRef type = CFStringCreateWithCString(NULL, names[i], kCFStringEncodingUTF8);
		CHECK(type != NULL);
		CHECK(CFPasteboardSetData(board, generation, keys[i], type, sample, flags[i]) == 0);
		CFRelease(type);
	}
	CHECK(CFPasteboardSetData(board, generation, 42, CFSTR("fixture.A"), sample, 0) == 0);
	CHECK(checkCopy(board, generation, generation, 7));

	static _Atomic unsigned providerCalls;
	CHECK(CFPasteboardPromiseDataUsingBlock(board, generation, 42, CFSTR("fixture.promise"),
		^Boolean(CFPasteboardRef pb, CFIndex gen, CFIndex key, CFStringRef flavor) {
			atomic_fetch_add(&providerCalls, 1);
			return CFPasteboardSetData(pb, gen, key, flavor, sample, 0) == 0;
		}) == 0);
	CHECK(CFPasteboardSetData(board, generation, -17, CFSTR("fixture.after"), sample, 0) == 0);
	CFPasteboardItemsAndFlavorsResult held = CFPasteboardCopyItemsAndFlavors(board, generation);
	CHECK(matches(held, generation, 9));
	CHECK(checkCopy(board, -1, generation, 9));
	CHECK(stale(board, -2, generation));
	CHECK(stale(board, generation + 1, generation));
	if (!local) CHECK(spawnReader(argv[0], board) == 0);
	CHECK(atomic_load(&providerCalls) == 0);

	CFPasteboardDataResult data = CFPasteboardCopyData(board, generation, 42, CFSTR("fixture.promise"));
	CHECK(data.status == 0 && data.data != NULL && CFEqual(data.data, sample) && atomic_load(&providerCalls) == 1);
	CFRelease(data.data);
	CHECK(checkCopy(board, generation, generation, 9));
	CHECK(CFPasteboardBeginGeneration(board) == 0);
	CHECK(stale(board, generation, generation + 1));
	CHECK(checkCopy(board, -1, generation + 1, 0));
	CHECK(matches(held, generation, 9));

	CFRelease(held.items);
	CFRelease(held.flavors);
	CFRelease(sample);
	CFPasteboardReleaseGlobally(board);
	CFRelease(board);
	puts(local ? "PASS local pasteboard metadata snapshot" : "PASS cross-process pasteboard metadata snapshot");
	return 0;
}
#else
int main(void) {
	puts("SKIP LP64 pasteboard metadata API");
	return 0;
}
#endif
