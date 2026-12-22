// Run linked against the candidate Foundation/CoreFoundation runtime.
#import <Foundation/Foundation.h>
#include <assert.h>
#include <stdio.h>

static NSCalendar *calendar;

static NSDateComponents *diff(NSUInteger units, double from, double to) {
    NSDateComponents *c = [calendar components:units
                                      fromDate:[NSDate dateWithTimeIntervalSinceReferenceDate:from]
                                        toDate:[NSDate dateWithTimeIntervalSinceReferenceDate:to]
                                       options:0];
    assert(c != nil);
    return c;
}

int main(void) {
    NSAutoreleasePool *pool = [NSAutoreleasePool new];
    calendar = [[[NSCalendar alloc] initWithCalendarIdentifier:NSCalendarIdentifierGregorian] autorelease];
    [calendar setTimeZone:[NSTimeZone timeZoneForSecondsFromGMT:0]];
    // Every value below is exact in a double.
    const double t = 800000000.25, month = 30 * 86400.0;
    NSDateComponents *c;

    c = diff(NSCalendarUnitNanosecond, t, t + 0x3p-21);
    assert([c nanosecond] == 1431);
    c = diff(NSCalendarUnitNanosecond, t, t + month + 0.5);
    assert([c nanosecond] == 2592000500000000LL);
    c = diff(NSCalendarUnitNanosecond, t, t - month - 0.25);
    assert([c nanosecond] == -2592000250000000LL);

    c = diff(NSCalendarUnitSecond | NSCalendarUnitNanosecond, t, t - month - 0.25);
    assert([c second] == -2592000 && [c nanosecond] == -250000000);

    c = diff(NSCalendarUnitDay | NSCalendarUnitNanosecond, t, t + month + 3600.5);
    assert([c day] == 30 && [c nanosecond] == 3600500000000LL);
    assert([c second] == NSDateComponentUndefined);

    c = diff(NSCalendarUnitDay | NSCalendarUnitHour | NSCalendarUnitMinute | NSCalendarUnitSecond |
                 NSCalendarUnitNanosecond,
             t, t - (2 * 86400 + 3 * 3600 + 4 * 60 + 5.125));
    assert([c day] == -2 && [c hour] == -3 && [c minute] == -4 && [c second] == -5);
    assert([c nanosecond] == -125000000);

    c = diff(NSCalendarUnitSecond | NSCalendarUnitNanosecond, 0.75, 1.75);
    assert([c second] == 1 && [c nanosecond] == 0);
    c = diff(NSCalendarUnitSecond | NSCalendarUnitNanosecond, 0x1p-11, 1);
    assert([c second] == 0 && [c nanosecond] == 999511719);

    [pool drain];
    puts("PASS: calendar nanosecond differences");
    return 0;
}
