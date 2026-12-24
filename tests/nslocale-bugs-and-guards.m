// Copyright (C) 2026 Darling Team
//
// Guest test: NSLocale placeholder singleton safety, nil-identifier guards,
// isEqual:/hash safety, and subclass reflexivity when localeIdentifier is nil.
#import <Foundation/Foundation.h>
#include <stdio.h>

@interface NilIdentLocale : NSLocale
@end

@implementation NilIdentLocale
- (NSString *)localeIdentifier { return nil; }
@end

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
        NSLocale *ph = [NSLocale alloc];
        [ph retain];
        [ph release];
        [ph release];
        (void)[ph hash];
        report("placeholder retain/release/hash safe", [ph isEqual:ph]);

        report("localeWithLocaleIdentifier:nil returns nil",
               [NSLocale localeWithLocaleIdentifier:nil] == nil);
        report("initWithLocaleIdentifier:nil returns nil",
               [[NSLocale alloc] initWithLocaleIdentifier:nil] == nil);

        NSLocale *en = [NSLocale localeWithLocaleIdentifier:@"en_US"];
        report("isEqual:self/nil/placeholder safe",
               [en isEqual:en] && ![en isEqual:nil] && ![en isEqual:ph] && ![ph isEqual:en]);

        NilIdentLocale *a = [[NilIdentLocale alloc] init];
        NilIdentLocale *b = [[NilIdentLocale alloc] init];
        report("subclass isEqual: reflexive with nil identifier", [a isEqual:a] && [a isEqual:b]);
        [a release];
        [b release];
    }
    printf("%s\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
