// Copyright (C) 2026 Lubos Dolezel
//
// [[NSMutableCharacterSet alloc] init] is an empty set that can be changed.
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;

static void check(const char *label, BOOL ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    if (!ok)
    {
        failures++;
    }
}

int main(void)
{
    @autoreleasepool
    {
        NSMutableCharacterSet *set = [[[NSMutableCharacterSet alloc] init] autorelease];
        check("starts empty", ![set longCharacterIsMember:'A']);
        [set addCharactersInRange:NSMakeRange('A', 26)];
        check("BMP range added", [set longCharacterIsMember:'A'] && [set longCharacterIsMember:'Z']);
        [set addCharactersInRange:NSMakeRange(0x10000, 0xfffd)];
        check("supplementary range added", [set longCharacterIsMember:0x10005] && [set longCharacterIsMember:'A']);
        [set removeCharactersInString:@"B"];
        check("character removed", ![set longCharacterIsMember:'B'] && [set longCharacterIsMember:'C']);
        NSMutableCharacterSet *copy = [[set mutableCopy] autorelease];
        [copy addCharactersInRange:NSMakeRange('0', 10)];
        check("mutable copy keeps and adds", [copy longCharacterIsMember:'A'] && [copy longCharacterIsMember:'5'] && ![set longCharacterIsMember:'5']);
        NSArray *parts = [@"casita-dark" componentsSeparatedByCharactersInSet:[[[[NSMutableCharacterSet alloc] init] autorelease] invertedSet]];
        check("empty set's inverse splits everywhere", [parts count] == 12);
        NSCharacterSet *plain = [[[NSCharacterSet alloc] init] autorelease];
        check("NSCharacterSet init is empty", ![plain longCharacterIsMember:'A'] && [[plain invertedSet] longCharacterIsMember:'A']);
    }
    printf("%d failures\n", failures);
    return failures != 0;
}
