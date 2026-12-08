// Copyright (C) 2026 Lubos Dolezel
//
// Run linked against the candidate CoreFoundation runtime.
// Each constant below is defined in swift-corelibs-foundation with the string given here (see the comments in
// CFURLConstants.c and CFString.c for the file and line). The test looks each one up by name, as the dynamic loader
// does for another framework's data import, and checks type and value. Before the change the names do not resolve.
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static const struct { const char *name; const char *value; } kConstants[] = {
    {"_kCFStringFormatMetadataArgumentNumberKey", "Number"},
    {"kCFURLKeysOfUnsetValuesKey", "NSURLKeysOfUnsetValuesKey"},
    {"kCFURLApplicationIsScriptableKey", "NSURLApplicationIsScriptableKey"},
    {"kCFURLFileProtectionNone", "NSURLFileProtectionNone"},
    {"kCFURLFileProtectionComplete", "NSURLFileProtectionComplete"},
    {"kCFURLFileProtectionCompleteUnlessOpen", "NSURLFileProtectionCompleteUnlessOpen"},
    {"kCFURLFileProtectionCompleteUntilFirstUserAuthentication", "NSURLFileProtectionCompleteUntilFirstUserAuthentication"},
};

int main(void) {
    int fails = 0;
    for (size_t i = 0; i < sizeof(kConstants) / sizeof(kConstants[0]); i++) {
        const CFStringRef *slot = dlsym(RTLD_DEFAULT, kConstants[i].name);
        if (!slot || !*slot) { printf("FAIL %s: not found\n", kConstants[i].name); fails++; continue; }
        if (CFGetTypeID(*slot) != CFStringGetTypeID()) { printf("FAIL %s: not a CFString\n", kConstants[i].name); fails++; continue; }
        char buf[128] = "";
        if (!CFStringGetCString(*slot, buf, sizeof(buf), kCFStringEncodingUTF8) || strcmp(buf, kConstants[i].value) != 0) {
            printf("FAIL %s: value '%s', expected '%s'\n", kConstants[i].name, buf, kConstants[i].value); fails++;
        }
    }
    if (fails) { printf("FAILED fails=%d\n", fails); return 1; }
    printf("PASSED fails=0\n");
    return 0;
}
