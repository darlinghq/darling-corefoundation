/*
 Copyright (C) 2026 Lubos Dolezel

 Licensed under the MIT license, the same as the rest of this project.
*/
// Guest test for NSDate isEqualToDate:nil, hash precision/negative/NaN, and
// descriptionWithLocale: caching.
#import <Foundation/Foundation.h>
#include <math.h>
#include <stdio.h>

static int failures;
static void expect(BOOL cond, const char *label)
{
    printf("%s %s\n", cond ? "PASS" : "FAIL", label);
    failures += !cond;
}

int main(void)
{
    @autoreleasepool {
        NSDate *epoch = [NSDate dateWithTimeIntervalSinceReferenceDate:0.0];
        NSDate *negZero = [NSDate dateWithTimeIntervalSinceReferenceDate:-0.0];
        expect(![epoch isEqualToDate:nil], "epoch isEqualToDate:nil is NO");
        expect([epoch hash] == [negZero hash], "-0.0 and +0.0 share hash");

        NSDate *d1 = [NSDate dateWithTimeIntervalSinceReferenceDate:1.25];
        NSDate *d2 = [NSDate dateWithTimeIntervalSinceReferenceDate:1.75];
        expect([d1 hash] != [d2 hash], "sub-second dates have distinct hashes");

        NSDate *past = [NSDate distantPast];
        NSDate *fut = [NSDate distantFuture];
        NSDate *nanDate = [NSDate dateWithTimeIntervalSinceReferenceDate:NAN];
        expect([past hash] != [fut hash], "distantPast and distantFuture hashes differ");
        expect([nanDate hash] == [nanDate hash], "NaN hash deterministic");

        NSString *s1 = [epoch description];
        NSString *s2 = [epoch descriptionWithLocale:nil];
        expect(s1 != nil && [s1 isEqualToString:@"2001-01-01 00:00:00 +0000"] && [s1 isEqualToString:s2],
               "description formats epoch GMT and matches descriptionWithLocale:nil");
    }
    return failures ? 1 : 0;
}
