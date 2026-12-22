#import <Foundation/Foundation.h>
#include <stdio.h>

static const NSTimeInterval kSecondsPerDay = 86400;
// 2021-01-01 00:00:00 UTC, a Friday.
static const NSTimeInterval kStart = 1609459200;

static int failures;

static void check_result(const char *label, BOOL ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    failures += !ok;
}

static void check_difference(NSCalendar *calendar, NSCalendarUnit weekUnit, int days, NSInteger expectedWeeks, NSInteger expectedDays)
{
    NSDate *from = [NSDate dateWithTimeIntervalSince1970:kStart];
    NSDate *to = [NSDate dateWithTimeIntervalSince1970:kStart + days * kSecondsPerDay];
    NSDateComponents *c = [calendar components:weekUnit | NSCalendarUnitDay fromDate:from toDate:to options:0];
    NSInteger weeks = weekUnit == NSCalendarUnitWeekOfMonth ? [c weekOfMonth] : [c weekOfYear];
    const char *name = weekUnit == NSCalendarUnitWeekOfMonth ? "weekOfMonth" : "weekOfYear";
    char label[128];
    snprintf(label, sizeof(label), "%s+day over %d days: got %ld weeks %ld days, want %ld weeks %ld days",
             name, days, (long)weeks, (long)[c day], (long)expectedWeeks, (long)expectedDays);
    check_result(label, c != nil && weeks == expectedWeeks && [c day] == expectedDays);
}

int main(void)
{
    @autoreleasepool
    {
        NSCalendar *calendar = [[NSCalendar alloc] initWithCalendarIdentifier:(NSString *)kCFGregorianCalendar];
        [calendar setTimeZone:[NSTimeZone timeZoneForSecondsFromGMT:0]];
        [calendar setFirstWeekday:1];
        [calendar setMinimumDaysInFirstWeek:1];

        // #858: macOS reports 1 week 3 days for 10 days, Darling reported 0 weeks 10 days.
        check_difference(calendar, NSCalendarUnitWeekOfMonth, 10, 1, 3);
        check_difference(calendar, NSCalendarUnitWeekOfYear, 10, 1, 3);
        check_difference(calendar, NSCalendarUnitWeekOfMonth, 24, 3, 3);
        check_difference(calendar, NSCalendarUnitWeekOfYear, 24, 3, 3);
        check_difference(calendar, NSCalendarUnitWeekOfYear, 424, 60, 4);

        // Month must not absorb the week-based years: 104 weeks and 10 days are two of them and no whole month.
        NSDateComponents *y = [calendar components:NSCalendarUnitYearForWeekOfYear | NSCalendarUnitMonth
                                          fromDate:[NSDate dateWithTimeIntervalSince1970:kStart]
                                            toDate:[NSDate dateWithTimeIntervalSince1970:kStart + (104 * 7 + 10) * kSecondsPerDay]
                                           options:0];
        printf("yearForWeekOfYear %ld month %ld\n", (long)[y yearForWeekOfYear], (long)[y month]);
        check_result("yearForWeekOfYear+month over two years", y != nil && [y yearForWeekOfYear] == 2 && [y month] == 0);

        // Adding a difference back must give the end date, so adding takes the week-based years before month too.
        static const struct { int start, length; } trips[] = { { 2472, 558 }, { 3513, 1426 }, { 0, 738 } };
        for (size_t i = 0; i < sizeof(trips) / sizeof(trips[0]); i++)
        {
            NSDate *a = [NSDate dateWithTimeIntervalSince1970:kStart + trips[i].start * kSecondsPerDay];
            NSDate *b = [a dateByAddingTimeInterval:trips[i].length * kSecondsPerDay];
            NSDateComponents *d = [calendar components:NSCalendarUnitYearForWeekOfYear | NSCalendarUnitMonth | NSCalendarUnitDay
                                              fromDate:a toDate:b options:0];
            NSDate *back = [calendar dateByAddingComponents:d toDate:a options:0];
            printf("round trip %d+%d: %ld years %ld months %ld days, off by %.0f days\n", trips[i].start, trips[i].length,
                   (long)[d yearForWeekOfYear], (long)[d month], (long)[d day], [back timeIntervalSinceDate:b] / kSecondsPerDay);
            check_result("yearForWeekOfYear+month+day round trip", back != nil && [back isEqualToDate:b]);
        }

        // Decomposition reads the same reordered vector; 2021-02-10 is a Wednesday.
        NSDate *date = [NSDate dateWithTimeIntervalSince1970:kStart + 40 * kSecondsPerDay];
        NSDateComponents *c = [calendar components:NSCalendarUnitYearForWeekOfYear | NSCalendarUnitWeekOfYear |
                                                   NSCalendarUnitWeekOfMonth | NSCalendarUnitDay
                                          fromDate:date];
        check_result("decompose 2021-02-10 week fields",
                     [c yearForWeekOfYear] == 2021 && [c weekOfYear] == 7 && [c weekOfMonth] == 2 && [c day] == 10);
        c = [calendar components:NSCalendarUnitYear | NSCalendarUnitYearForWeekOfYear | NSCalendarUnitMonth fromDate:date];
        check_result("decompose 2021-02-10 years and month", [c year] == 2021 && [c yearForWeekOfYear] == 2021 && [c month] == 2);

        // Nanosecond ('S') is counted in ICU milliseconds, so use a whole number of them.
        NSDate *from = [NSDate dateWithTimeIntervalSince1970:kStart];
        NSDate *to = [NSDate dateWithTimeIntervalSince1970:kStart + 1.5];
        c = [calendar components:NSCalendarUnitSecond | NSCalendarUnitNanosecond fromDate:from toDate:to options:0];
        check_result("second+nanosecond over 1.5 s", c != nil && [c second] == 1 && [c nanosecond] == 500 * NSEC_PER_MSEC);

        // 'h' (12-hour hour) maps to no CFCalendarUnit, so it has no step-table entry: the call must fail.
        CFAbsoluteTime at = kStart - kCFAbsoluteTimeIntervalSince1970;
        int hours = 0;
        Boolean ok = CFCalendarGetComponentDifference((CFCalendarRef)calendar, at, at + 3600, 0, "h", &hours);
        check_result("difference with unmapped unit 'h' fails", !ok);
    }
    return failures != 0;
}
