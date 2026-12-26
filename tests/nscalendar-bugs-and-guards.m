// Copyright (C) 2026 Darling Team
//
// Guest test: NSCalendar placeholder safety, signed nanosecond conversion,
// empty-components fast path, nil/NULL guards, and keyed coding validation.
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <math.h>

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
        NSCalendar *ph = [NSCalendar alloc];
        [ph retain];
        [ph release];
        [ph release];
        report("placeholder calendar retain/release safe", YES);

        report("initWithCalendarIdentifier:nil returns nil",
               [[NSCalendar alloc] initWithCalendarIdentifier:nil] == nil);

        NSCalendar *cal = [[NSCalendar alloc] initWithCalendarIdentifier:NSCalendarIdentifierGregorian];
        NSDate *base = [NSDate dateWithTimeIntervalSinceReferenceDate:1000.0];
        NSDateComponents *negNs = [[[NSDateComponents alloc] init] autorelease];
        [negNs setNanosecond:-500000000L];
        NSDate *added = [cal dateByAddingComponents:negNs toDate:base options:0];
        report("negative nanosecond subtracts 0.5s",
               added != nil && fabs([added timeIntervalSinceReferenceDate] - 999.5) < 0.01);

        NSDateComponents *empty = [[[NSDateComponents alloc] init] autorelease];
        NSDate *same = [cal dateByAddingComponents:empty toDate:base options:0];
        report("empty components returns equal date",
               same != nil && [same timeIntervalSinceReferenceDate] == 1000.0);

        NSDate *sentinel = [NSDate dateWithTimeIntervalSinceReferenceDate:999.0];
        NSDate *outDate = sentinel;
        report("rangeOfUnit nil date returns NO and preserves outDate",
               ![cal rangeOfUnit:NSCalendarUnitDay startDate:&outDate interval:NULL forDate:nil] && outDate == sentinel);
        report("ordinalityOfUnit nil date returns NSNotFound",
               [cal ordinalityOfUnit:NSCalendarUnitDay inUnit:NSCalendarUnitMonth forDate:nil] == NSNotFound);
        NSRange nr = [cal rangeOfUnit:NSCalendarUnitDay inUnit:NSCalendarUnitMonth forDate:nil];
        report("rangeOfUnit:inUnit nil date returns {NSNotFound, 0}",
               nr.location == NSNotFound && nr.length == 0);

        [cal setLocale:nil];
        report("setLocale:nil falls back safely", [cal locale] != nil);
        report("isEqual:nil returns NO and isEqual:self returns YES",
               ![cal isEqual:nil] && [cal isEqual:cal]);
        report("placeholder isEqual: and hash safe",
               ![cal isEqual:ph] && ![ph isEqual:cal] && [ph isEqual:ph]);
        (void)[ph hash];
        [cal release];
    }
    printf("%s\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
