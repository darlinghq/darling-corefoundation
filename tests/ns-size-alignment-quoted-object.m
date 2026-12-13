/* Copyright (C) 2026 Lubos Dolezel. */
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <string.h>

static int check(const char *type, NSUInteger wantedSize, NSUInteger wantedAlignment,
                 const char *wantedRemainder)
{
    NSUInteger size = 0, alignment = 0;
    const char *remainder = NSGetSizeAndAlignment(type, &size, &alignment);
    if (size == wantedSize && alignment == wantedAlignment &&
        remainder && strcmp(remainder, wantedRemainder) == 0)
        return 0;
    fprintf(stderr, "%s returned size=%lu alignment=%lu remainder=%s\n", type,
            (unsigned long)size, (unsigned long)alignment, remainder ?: "(null)");
    return 1;
}

int main(void)
{
    @autoreleasepool {
        struct { id object; int number; } pair;
        int failed = 0;
        failed |= check("@\"NSObject\"", sizeof(id), __alignof(id), "");
        failed |= check("r@\"<NSObject>\"16", sizeof(id), __alignof(id), "16");
        failed |= check("^@\"NSObject\"i", sizeof(void *), __alignof(void *), "i");
        failed |= check("@?<v@?<v@?>>i", sizeof(id), __alignof(id), "i");
        failed |= check("[2@\"NSObject\"]i", 2 * sizeof(id), __alignof(id), "i");
        failed |= check("{Pair=\"first\"@\"second\"i}q", sizeof(pair), __alignof(pair), "q");
        failed |= check("{Pair=\"first\"@\"NSObject\"\"second\"i}q", sizeof(pair), __alignof(pair), "q");
        failed |= check("i\"field\"q", sizeof(int), __alignof(int), "\"field\"q");

        BOOL rejected = NO;
        @try {
            NSGetSizeAndAlignment("@\"NSObject", NULL, NULL);
        } @catch (NSException *exception) {
            rejected = [exception.name isEqualToString:NSInvalidArgumentException];
        }

        NSMethodSignature *signature = [NSMethodSignature signatureWithObjCTypes:"v24@0:8@\"NSObject\"16"];
        if (!rejected || signature.numberOfArguments != 3 ||
            strcmp([signature getArgumentTypeAtIndex:2], "@\"NSObject\"") != 0)
            failed = 1;
        if (!failed)
            puts("PASS annotated Objective-C types");
        return failed;
    }
}
