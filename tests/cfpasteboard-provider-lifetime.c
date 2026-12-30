// A promise provider of a pasteboard is called without a lock, and the board can get new contents while the call runs:
// from the provider itself or from another thread. The provider's info and the pasteboard it is given have to stay valid
// until the call returns; the provider is released once, after that.
//
// Build and link CoreFoundation. Uses private unique boards, and the general one for the host bridge.
// Uses Darling's private CFPasteboard interface, so there is nothing to run on macOS. Prints one line per check.
#include <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFPasteboard_Private.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures;

static void check(const char *what, Boolean ok) {
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok) failures++;
}

struct provider {
	int calls, allProvided, released;
	int releasedInCall;     // the provider was released before its call returned
	int references;         // of the pasteboard, at the end of the call
	Boolean otherThread;    // who gives the board new contents
	Boolean replace;
};

static void *replaceContents(void *pasteboard) {
	DarlingPasteboardBeginGeneration(pasteboard);
	return NULL;
}

static CFPasteboardStatus provide(CFPasteboardRef pasteboard, CFPasteboardItemID item, CFStringRef flavor, void *info) {
	struct provider *p = info;
	p->calls++;
	if (p->replace) {
		// through an object of its own, as every other user of the board has
		CFStringRef name = CFPasteboardCopyName(pasteboard);
		CFPasteboardRef own = CFPasteboardCreate(NULL, name);
		CFRelease(name);
		if (p->otherThread) {
			pthread_t thread;
			pthread_create(&thread, NULL, replaceContents, own);
			pthread_join(thread, NULL);
		} else {
			replaceContents(own);
		}
		CFRelease(own);
	} else {
		CFDataRef data = CFDataCreate(NULL, (const UInt8 *)"kept", 4);
		DarlingPasteboardSetData(pasteboard, item, flavor, data, kCFPasteboardFlavorNoFlags);
		CFRelease(data);
	}
	p->releasedInCall = p->released;
	if (!p->released) p->references = (int)CFGetRetainCount(pasteboard);
	return kCFPasteboardSuccess;
}

static void allProvided(CFPasteboardRef pasteboard, void *info) {
	((struct provider *)info)->allProvided++;
}

static void release(void *info) {
	((struct provider *)info)->released++;
}

static const CFPasteboardProviderCallbacks callbacks = {0, provide, allProvided, NULL, release};

static void replaced(Boolean otherThread, const char *who) {
	char text[200];
	struct provider p = {.otherThread = otherThread, .replace = true};
	CFPasteboardRef board = CFPasteboardCreateUnique(NULL);
	DarlingPasteboardBeginGeneration(board);
	CFPasteboardPromiseData(board, 1, CFSTR("public.html"), kCFPasteboardFlavorNoFlags, &callbacks, &p);
	CFDataRef data = NULL;
	CFPasteboardStatus status = DarlingPasteboardCopyData(board, 1, CFSTR("public.html"), &data);
	snprintf(text, sizeof(text), "%s replaces the contents: the provider is not released during its call (calls %d, released %d)", who, p.calls, p.releasedInCall);
	check(text, p.calls == 1 && p.releasedInCall == 0 && p.references > 0);
	snprintf(text, sizeof(text), "%s replaces the contents: it is released once afterwards (%d)", who, p.released);
	check(text, p.released == 1);
	snprintf(text, sizeof(text), "%s replaces the contents: the promise is not kept (status %d)", who, (int)status);
	check(text, status != kCFPasteboardSuccess && data == NULL);
	CFPasteboardReleaseGlobally(board);
	CFRelease(board);
}

static void kept(void) {
	char text[200];
	struct provider p = {0};
	CFPasteboardRef board = CFPasteboardCreateUnique(NULL);
	DarlingPasteboardBeginGeneration(board);
	CFStringRef flavors[] = {CFSTR("public.html"), CFSTR("public.rtf"), CFSTR("public.png")};
	CFPasteboardPromiseData(board, 1, flavors[0], kCFPasteboardFlavorNoFlags, &callbacks, &p);
	CFPasteboardPromiseData(board, 1, flavors[1], kCFPasteboardFlavorNoFlags, &callbacks, &p);
	for (int i = 0; i < 2; i++) {
		CFDataRef data = NULL;
		DarlingPasteboardCopyData(board, 1, flavors[i], &data);
		if (data != NULL) CFRelease(data);
	}
	snprintf(text, sizeof(text), "two promises of one provider are kept: told once (%d), not released (%d)", p.allProvided, p.released);
	check(text, p.calls == 2 && p.allProvided == 1 && p.released == 0);
	CFPasteboardPromiseData(board, 1, flavors[2], kCFPasteboardFlavorNoFlags, &callbacks, &p);
	CFPasteboardResolveAllPromisedData(board);
	snprintf(text, sizeof(text), "a later promise in the same generation: told again (%d), not released (%d)", p.allProvided, p.released);
	check(text, p.calls == 3 && p.allProvided == 2 && p.released == 0);
	DarlingPasteboardBeginGeneration(board);
	snprintf(text, sizeof(text), "new contents: released once (%d)", p.released);
	check(text, p.released == 1);
	CFPasteboardReleaseGlobally(board);
	CFRelease(board);
}

// The host bridge supplies the data of a host clipboard when it is read. The host's clipboard may change meanwhile.
static int fetched;

static void hostContents(void) {
	const void *keys[] = {CFSTR("public.html"), CFSTR("public.png")}, *values[] = {kCFNull, kCFNull};
	CFDictionaryRef item = CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFArrayRef items = CFArrayCreate(NULL, (const void **)&item, 1, &kCFTypeArrayCallBacks);
	CFPasteboardHostBridgeReplaceContents(kCFPasteboardGeneral, items);
	CFRelease(items);
	CFRelease(item);
}

static CFDataRef hostData(CFStringRef name, CFIndex index, CFStringRef flavor, void *info) {
	fetched++;
	hostContents();
	// what was freed is used again
	for (int i = 0; i < 64; i++) memset(malloc(16 + i), 0x55, 16 + i);
	return CFDataCreate(NULL, (const UInt8 *)"host", 4);
}

int main(void) {
	setvbuf(stdout, NULL, _IONBF, 0);
	kept();
	replaced(false, "the provider");
	replaced(true, "another thread");

	CFPasteboardHostBridgeCallbacks bridge = {0, NULL, hostData, NULL};
	check("the host bridge is registered", CFPasteboardRegisterHostBridge(&bridge));
	CFPasteboardRef general = CFPasteboardCreate(NULL, kCFPasteboardGeneral);
	for (int i = 0; i < 100; i++) {
		CFDataRef data = NULL;
		hostContents();
		DarlingPasteboardCopyData(general, 1, CFSTR("public.html"), &data);
		if (data != NULL) CFRelease(data);
	}
	check("the host's clipboard changes while its data is fetched", fetched == 100);
	CFRelease(general);
	return failures != 0;
}
