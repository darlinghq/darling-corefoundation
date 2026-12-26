// CFLAGS: -fno-objc-arc -framework Foundation -framework CoreFoundation
// Copyright (C) 2026 Lubos Dolezel
//
// CFDictionaryContainsValue and CFDictionaryGetCountOfValue on dictionaries that are not CoreFoundation's own.
// Passes on macOS 26.7.3.
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;
#define CHECK(...) do { int ok; @try { ok = !!(__VA_ARGS__); } @catch (NSException *e) { printf("raised %s\n", [[e reason] UTF8String]); ok = 0; } \
    printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)

// "a" and "b" have equal values that are different objects
@interface Own : NSDictionary
@end
@implementation Own
- (NSUInteger)count
{
    return 3;
}
- (id)objectForKey:(id)key
{
    if ([key isEqual:@"a"] || [key isEqual:@"b"]) return [NSMutableString stringWithString:@"v"];
    return [key isEqual:@"c"] ? @"w" : nil;
}
- (NSEnumerator *)keyEnumerator
{
    return [[NSArray arrayWithObjects:@"a", @"b", @"c", nil] objectEnumerator];
}
@end

static BOOL values(NSDictionary *dictionary, CFIndex v)
{
    CFDictionaryRef d = (CFDictionaryRef)dictionary;
    return CFDictionaryContainsValue(d, CFSTR("v")) == (v != 0) && CFDictionaryGetCountOfValue(d, CFSTR("v")) == v
        && !CFDictionaryContainsValue(d, CFSTR("x")) && CFDictionaryGetCountOfValue(d, CFSTR("x")) == 0;
}

int main(void)
{
    @autoreleasepool
    {
        CHECK(values([NSDictionary dictionary], 0));
        CHECK(values(@{}, 0));
        CHECK(values(@{ @"a" : @"v", @"b" : @"v", @"c" : @"w" }, 2));
        CHECK(values([[Own new] autorelease], 2));
        CHECK(values([NSDictionary dictionaryWithObjectsAndKeys:@"v", @"a", @"w", @"c", nil], 1));
    }
    printf("%d failures\n", failures);
    return failures != 0;
}
