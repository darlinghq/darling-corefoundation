#import <Foundation/Foundation.h>
#include <stdio.h>

// Not in Darling's NSCalendar.h.
@interface NSCalendar (GregorianStartDate)
- (NSDate *)gregorianStartDate;
- (void)setGregorianStartDate:(NSDate *)date;
@end

static int failures;

static void check_result(const char *label, BOOL ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    failures += !ok;
}

static void check_copy(NSString *identifier)
{
    NSCalendar *calendar = [[NSCalendar alloc] initWithCalendarIdentifier:identifier];
    [calendar setTimeZone:[NSTimeZone timeZoneForSecondsFromGMT:0]];
    NSCalendar *copy = [calendar copy];
    NSDate *date = [NSDate dateWithTimeIntervalSinceReferenceDate:0];
    NSDate *start = [calendar gregorianStartDate];
    NSDate *copied = [copy gregorianStartDate];
    printf("%s Gregorian start date: %s\n", [identifier UTF8String], start ? [[start description] UTF8String] : "none");
    check_result("non-Gregorian copy: identifier", [[copy calendarIdentifier] isEqualToString:identifier]);
    check_result("non-Gregorian copy: Gregorian start date", start == copied || [start isEqualToDate:copied]);
    check_result("non-Gregorian copy: same year", [copy component:NSCalendarUnitYear fromDate:date] == [calendar component:NSCalendarUnitYear fromDate:date]);
}

int main(void)
{
    @autoreleasepool
    {
        NSCalendar *calendar = [[NSCalendar alloc] initWithCalendarIdentifier:(NSString *)kCFGregorianCalendar];
        [calendar setLocale:[NSLocale localeWithLocaleIdentifier:@"de_DE"]];
        [calendar setTimeZone:[NSTimeZone timeZoneWithName:@"America/New_York"]];
        NSDate *start = [NSDate dateWithTimeIntervalSinceReferenceDate:-7857734400.0]; // 1752-01-01, not the default
        [calendar setGregorianStartDate:start];
        [calendar setFirstWeekday:4];
        [calendar setMinimumDaysInFirstWeek:3];

        NSCalendar *copy = [calendar copy];
        check_result("copy is a calendar", copy != nil);
        check_result("identifier", [[copy calendarIdentifier] isEqualToString:[calendar calendarIdentifier]]);
        check_result("locale", [[[copy locale] localeIdentifier] isEqualToString:@"de_DE"]);
        check_result("time zone", [[[copy timeZone] name] isEqualToString:@"America/New_York"]);
        check_result("first weekday", [copy firstWeekday] == 4);
        check_result("minimum days in first week", [copy minimumDaysInFirstWeek] == 3);

        check_result("Gregorian start date", [[copy gregorianStartDate] isEqualToDate:start]);

        NSDate *date = [NSDate dateWithTimeIntervalSinceReferenceDate:0];
        check_result("same hour", [copy component:NSCalendarUnitHour fromDate:date] == [calendar component:NSCalendarUnitHour fromDate:date]);

        [copy setTimeZone:[NSTimeZone timeZoneForSecondsFromGMT:0]];
        check_result("copy is independent", [[[calendar timeZone] name] isEqualToString:@"America/New_York"]);

        check_result("ordinality of a day in its month", [calendar ordinalityOfUnit:NSCalendarUnitDay inUnit:NSCalendarUnitMonth forDate:date] == 31);
        check_result("a year has no ordinality in a day: NSNotFound", [calendar ordinalityOfUnit:NSCalendarUnitYear inUnit:NSCalendarUnitDay forDate:date] == NSNotFound);
        check_result("quarter in year: NSNotFound", [calendar ordinalityOfUnit:NSCalendarUnitQuarter inUnit:NSCalendarUnitYear forDate:date] == NSNotFound);

        NSRange range = [calendar rangeOfUnit:NSCalendarUnitYear inUnit:NSCalendarUnitDay forDate:date];
        check_result("a year has no range in a day: NSNotFound", range.location == NSNotFound && range.length == NSNotFound);
        const NSCalendarUnit units[] = { NSCalendarUnitQuarter, NSCalendarUnitNanosecond };
        for (int i = 0; i < 2; i++)
        {
            NSRange low = [calendar minimumRangeOfUnit:units[i]];
            NSRange high = [calendar maximumRangeOfUnit:units[i]];
            check_result("minimum and maximum range never hold kCFNotFound", low.location != NSUIntegerMax &&
                         low.length != NSUIntegerMax && high.location != NSUIntegerMax && high.length != NSUIntegerMax);
        }

        check_copy((NSString *)kCFBuddhistCalendar);
        check_copy((NSString *)kCFISO8601Calendar);
    }
    return failures != 0;
}
