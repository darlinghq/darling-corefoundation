// Copyright (C) 2026 Darling Team
//
// Guest test: NSCharacterSet nil/NULL guards for factories, mutable ops,
// missing-file bitmap loading, and isEqual: self/nil safety.
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;

static void report(const char *name, BOOL ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok)
        failures++;
}

int main(void)
{
    @autoreleasepool {
        report("characterSetWithCharactersInString:nil returns nil",
               [NSCharacterSet characterSetWithCharactersInString:nil] == nil);
        report("characterSetWithContentsOfFile: missing returns nil",
               [NSCharacterSet characterSetWithContentsOfFile:@"/nonexistent-charset-file"] == nil);

        NSMutableCharacterSet *m = [NSMutableCharacterSet characterSetWithCharactersInString:@"a"];
        [m formUnionWithCharacterSet:nil];
        [m formIntersectionWithCharacterSet:nil];
        [m addCharactersInString:nil];
        [m removeCharactersInString:nil];
        report("mutable nil guards safe and preserve membership",
               [m characterIsMember:'a'] && ![m characterIsMember:'b'] && ![m isSupersetOfSet:nil]);
        report("isEqual:self and isEqual:nil safe", [m isEqual:m] && ![m isEqual:nil]);
    }
    printf("%s\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
