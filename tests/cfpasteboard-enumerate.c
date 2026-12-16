// Copyright (C) 2026 Lubos Dolezel
// clang -fblocks cfpasteboard-enumerate.c -framework ApplicationServices -framework CoreFoundation -o enum-test
#include <ApplicationServices/ApplicationServices.h>
#include <assert.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>

typedef void (^EnumerationBlock)(CFIndex, CFIndex, CFStringRef, CFDataRef, uint32_t);

static OSStatus provide(PasteboardRef board, PasteboardItemID item, CFStringRef flavor, void *context)
{
    (void)board;
    (void)item;
    (void)flavor;
    ++*(int *)context;
    return badPasteboardFlavorErr;
}

int main(void)
{
    void *(*getCore)(PasteboardRef) = dlsym(RTLD_DEFAULT, "PasteboardGetCFPasteboard");
    CFIndex (*getGeneration)(void *) = dlsym(RTLD_DEFAULT, "CFPasteboardGetGenerationCount");
    int32_t (*enumerate)(void *, CFIndex, EnumerationBlock) =
        dlsym(RTLD_DEFAULT, "CFPasteboardEnumeratePasteboardUsingBlock");
    assert(getCore && getGeneration && enumerate);

    PasteboardRef owned;
    assert(PasteboardCreate(kPasteboardUniqueName, &owned) == noErr);
    assert(PasteboardClear(owned) == noErr);
    (void)PasteboardSynchronize(owned);
    void *board = getCore(owned);
    assert(board);
    CFIndex generation = getGeneration(board);
    __block CFIndex calls = 0;
    EnumerationBlock count = ^(CFIndex g, CFIndex item, CFStringRef flavor, CFDataRef data, uint32_t flags) {
        (void)g;
        (void)item;
        (void)flavor;
        (void)data;
        (void)flags;
        ++calls;
    };
    assert(enumerate(board, generation, count) == 0 && calls == 0);

    CFStringRef alpha = CFSTR("org.darling.probe.alpha");
    CFStringRef beta = CFSTR("org.darling.probe.beta");
    CFStringRef promised = CFSTR("org.darling.probe.promised");
    const UInt8 bytes[] = { 0x11, 0x22, 0x33 };
    CFDataRef data = CFDataCreate(NULL, bytes, sizeof(bytes));
    int provided = 0;
    assert(PasteboardSetPromiseKeeper(owned, provide, &provided) == noErr);
    assert(PasteboardPutItemFlavor(owned, (PasteboardItemID)(uintptr_t)11, alpha, data, 0) == noErr);
    assert(PasteboardPutItemFlavor(owned, (PasteboardItemID)(uintptr_t)11, beta, data, kPasteboardFlavorNotSaved) == noErr);
    assert(PasteboardPutItemFlavor(owned, (PasteboardItemID)(uintptr_t)22, promised, NULL, 0) == noErr);

    assert(enumerate(board, generation - 1, count) == -6 && calls == 0);
    int32_t status = enumerate(board, generation, ^(CFIndex g, CFIndex item, CFStringRef flavor, CFDataRef value, uint32_t flags) {
        assert(g == generation);
        if (calls == 0) {
            assert(item == 1 && CFEqual(flavor, alpha) && value && CFEqual(value, data) && flags == 0);
        } else if (calls == 1) {
            assert(item == 1 && CFEqual(flavor, beta) && value && CFEqual(value, data));
            assert(flags == kPasteboardFlavorNotSaved);
        } else {
            assert(calls == 2 && item == 2 && CFEqual(flavor, promised) && value == NULL);
            assert(flags == kPasteboardFlavorPromised);
        }
        ++calls;
    });
    assert(status == 0 && calls == 3 && provided == 0);
    assert(PasteboardClear(owned) == noErr);
    assert(getGeneration(board) != generation);
    assert(enumerate(board, generation, count) == -6 && calls == 3);

    CFRelease(data);
    CFRelease(owned);
    puts("PASS pasteboard generation, item positions, data and unresolved promises");
    return 0;
}
