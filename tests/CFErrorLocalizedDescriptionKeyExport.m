// Copyright (C) 2026 Lubos Dolezel
//
// QUIRK test: CoreFoundation itself exports NSLocalizedDescriptionKey, with the value NSError.h documents
// (the user info key of an error's localized description). A framework built for macOS that imports the
// symbol from CoreFoundation does not load without it. See the QUIRK comment in NSError.m for the evidence.
// Build: clang -framework Foundation CFErrorLocalizedDescriptionKeyExport.m (no ARC)
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(void)
{
    @autoreleasepool
    {
        void *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_LAZY | RTLD_LOCAL);
        CHECK(cf != NULL);
        NSString *const *key = cf ? (NSString *const *)dlsym(cf, "NSLocalizedDescriptionKey") : NULL;
        CHECK(key != NULL);
        if (key != NULL)
            CHECK([*key isEqualToString:@"NSLocalizedDescription"]);
        // The constant of Foundation has the same value, so errors built with either read the same.
        CHECK([NSLocalizedDescriptionKey isEqualToString:@"NSLocalizedDescription"]);
    }
    if (failures == 0)
        printf("PASS\n");
    return failures ? 1 : 0;
}
