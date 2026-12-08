// Copyright (C) 2026 Lubos Dolezel
//
// Run linked against the candidate CoreFoundation runtime.
// QUIRK test (inference tier) for the opaque constants at the end of CFURLConstants.c and kCFNumberFormatterMinGroupingDigits: each name resolves by dlsym,
// is a non-empty CFString, and all are distinct. No behaviour or Apple value is claimed for them.
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>

static const char *const kNames[] = {
    "_kCFURLApplicationArchitecturesKey",
    "_kCFURLApplicationSupportedRegionsKey",
    "kCFURLBookmarkOriginalPathKey",
    "kCFURLBookmarkOriginalRelativePathKey",
    "kCFURLBookmarkOriginalRelativePathComponentsArrayKey",
    "kCFURLBookmarkOriginalVolumeNameKey",
    "kCFURLBookmarkFileProviderStringKey",
    "_kCFURLBookmarkURLStringKey",
    "kCFManagedPreferencesMCXObjectName",
    "kCFPreferencesWebServicesProviderTypeImageSearch",
    "kCFPreferencesWebServicesProviderTypeMap",
    "kCFPreferencesWebServicesProviderTypeWebSearch",
    "kCFNumberFormatterMinGroupingDigits",
};

int main(void) {
    const size_t count = sizeof(kNames) / sizeof(kNames[0]);
    CFMutableSetRef seen = CFSetCreateMutable(kCFAllocatorDefault, 0, &kCFTypeSetCallBacks);
    int fails = 0;
    for (size_t i = 0; i < count; i++) {
        const CFStringRef *slot = dlsym(RTLD_DEFAULT, kNames[i]);
        if (!slot || !*slot) { printf("FAIL %s: not found\n", kNames[i]); fails++; continue; }
        if (CFGetTypeID(*slot) != CFStringGetTypeID() || CFStringGetLength(*slot) == 0) { printf("FAIL %s: not a non-empty CFString\n", kNames[i]); fails++; continue; }
        if (CFSetContainsValue(seen, *slot)) { printf("FAIL %s: not distinct\n", kNames[i]); fails++; continue; }
        CFSetAddValue(seen, *slot);
    }
    CFRelease(seen);
    if (fails) { printf("FAILED fails=%d\n", fails); return 1; }
    printf("PASSED fails=0 (%zu constants)\n", count);
    return 0;
}
