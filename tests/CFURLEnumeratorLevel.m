/* Copyright (C) 2026 Lubos Dolezel. */
#import <Foundation/NSArray.h>
#import <Foundation/NSString.h>
#import <Foundation/NSURL.h>
#import <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFURLEnumerator.h>
#include <stdio.h>

// The fixture contains top, child/leaf and child/nested/deep.
static BOOL checkLevels(NSURL *root, BOOL skip)
{
    CFURLEnumeratorRef enumerator = CFURLEnumeratorCreateForDirectoryURL(NULL, (__bridge CFURLRef)root,
        kCFURLEnumeratorDescendRecursively, NULL);
    if (!enumerator)
        return NO;

    CFIndex initial = CFURLEnumeratorGetDescendentLevel(enumerator);
    BOOL passed = initial == 0;
    unsigned count = 0;
    printf("skip=%d initial=%ld\n", skip, (long)initial);

    CFURLRef url;
    while (CFURLEnumeratorGetNextURL(enumerator, &url, NULL) == kCFURLEnumeratorSuccess) {
        NSString *name = [(__bridge NSURL *)url lastPathComponent];
        CFIndex actual = CFURLEnumeratorGetDescendentLevel(enumerator);
        CFIndex expected = 0;
        if ([name isEqualToString:@"top"] || [name isEqualToString:@"child"])
            expected = 1;
        else if ([name isEqualToString:@"leaf"] || [name isEqualToString:@"nested"])
            expected = 2;
        else if ([name isEqualToString:@"deep"])
            expected = 3;

        printf("skip=%d item=%s level=%ld\n", skip, name.UTF8String, (long)actual);
        passed &= expected != 0 && actual == expected;
        ++count;

        if (skip && [name isEqualToString:@"child"]) {
            CFURLEnumeratorSkipDescendents(enumerator);
            CFIndex after = CFURLEnumeratorGetDescendentLevel(enumerator);
            printf("after-skip level=%ld\n", (long)after);
            passed &= after == 1;
        }
    }

    CFIndex end = CFURLEnumeratorGetDescendentLevel(enumerator);
    printf("skip=%d end=%ld count=%u\n", skip, (long)end, count);
    CFRelease(enumerator);
    return passed && end == 0 && count == (skip ? 2 : 5);
}

int main(int argc, char **argv)
{
    if (argc != 2)
        return 2;

    @autoreleasepool {
        NSURL *root = [NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[1]] isDirectory:YES];
        BOOL deep = checkLevels(root, NO);
        BOOL skipped = checkLevels(root, YES);
        return deep && skipped ? 0 : 1;
    }
}
