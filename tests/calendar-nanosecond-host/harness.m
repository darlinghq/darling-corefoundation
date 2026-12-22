// Models for the code cut from NSCalendar.m; see run.sh.
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unicode/ucal.h>

typedef signed char BOOL;
typedef unsigned char Boolean;
typedef long NSInteger;
typedef unsigned long NSUInteger;
typedef unsigned long CFOptionFlags;
typedef double CFAbsoluteTime;
typedef struct __CFCalendar *CFCalendarRef;
#define YES 1
#define NO 0
#define nil ((id)0)
#define NSIntegerMax LONG_MAX
#define NSIntegerMin LONG_MIN
#define NSDateComponentUndefined NSIntegerMax
#define NSEC_PER_MSEC 1000000ull
#define NSEC_PER_SEC 1000000000ull
#define DEBUG_BREAK() __builtin_trap()
enum {
    NSCalendarUnitEra = 1 << 1, NSCalendarUnitYear = 1 << 2, NSCalendarUnitMonth = 1 << 3,
    NSCalendarUnitDay = 1 << 4, NSCalendarUnitHour = 1 << 5, NSCalendarUnitMinute = 1 << 6,
    NSCalendarUnitSecond = 1 << 7, NSCalendarUnitWeekday = 1 << 9, NSCalendarUnitWeekdayOrdinal = 1 << 10,
    NSCalendarUnitQuarter = 1 << 11, NSCalendarUnitWeekOfMonth = 1 << 12, NSCalendarUnitWeekOfYear = 1 << 13,
    NSCalendarUnitYearForWeekOfYear = 1 << 14, NSCalendarUnitNanosecond = 1 << 15,
    NSCalendarUnitCalendar = 1 << 20, NSCalendarUnitTimeZone = 1 << 21
};

extern id class_createInstance(Class cls, size_t extra);

__attribute__((objc_root_class))
@interface Root { Class isa; }
+ (id)alloc;
- (id)init;
- (id)autorelease;
@end
@implementation Root
+ (id)alloc { return class_createInstance(self, 0); }
- (id)init { return self; }
- (id)autorelease { return self; }
@end

#define FIELDS(F) F(era, Era) F(year, Year) F(month, Month) F(day, Day) F(hour, Hour) F(minute, Minute) \
    F(second, Second) F(nanosecond, Nanosecond) F(weekOfYear, WeekOfYear) F(weekOfMonth, WeekOfMonth) \
    F(yearForWeekOfYear, YearForWeekOfYear) F(weekday, Weekday) F(weekdayOrdinal, WeekdayOrdinal) F(quarter, Quarter)

@interface NSDateComponents : Root {
#define IVAR(n, N) NSInteger _##n;
    FIELDS(IVAR)
}
#define DECL(n, N) - (NSInteger)n; - (void)set##N:(NSInteger)v;
FIELDS(DECL)
- (void)setCalendar:(id)c;
- (void)setTimeZone:(id)z;
@end
@implementation NSDateComponents
- (id)init
{
#define UNSET(n, N) _##n = NSDateComponentUndefined;
    FIELDS(UNSET)
    return self;
}
#define IMPL(n, N) - (NSInteger)n { return _##n; } - (void)set##N:(NSInteger)v { _##n = v; }
FIELDS(IMPL)
- (void)setCalendar:(id)c {}
- (void)setTimeZone:(id)z {}
@end

@interface NSDate : Root { @public double at; }
- (CFAbsoluteTime)timeIntervalSinceReferenceDate;
@end
@implementation NSDate
- (CFAbsoluteTime)timeIntervalSinceReferenceDate { return at; }
@end

static const char *zoneName = "UTC";

// Model of the CF function: ICU field differences in format order, each one advancing the calendar.
static Boolean _CFCalendarGetComponentDifferenceV(CFCalendarRef calendar, CFAbsoluteTime from, CFAbsoluteTime to,
    CFOptionFlags options, const char *format, int **vector, int count)
{
    static const char letters[] = "GyMdHmsSwWYEF";
    static const UCalendarDateFields fields[] = { UCAL_ERA, UCAL_YEAR, UCAL_MONTH, UCAL_DAY_OF_MONTH,
        UCAL_HOUR_OF_DAY, UCAL_MINUTE, UCAL_SECOND, UCAL_MILLISECOND, UCAL_WEEK_OF_YEAR, UCAL_WEEK_OF_MONTH,
        UCAL_YEAR_WOY, UCAL_DAY_OF_WEEK, UCAL_DAY_OF_WEEK_IN_MONTH };
    UErrorCode status = U_ZERO_ERROR;
    UChar zone[64];
    int i = 0;
    do { zone[i] = zoneName[i]; } while (zoneName[i++]);
    UCalendar *cal = ucal_open(zone, -1, "en_US", UCAL_GREGORIAN, &status);
    ucal_setMillis(cal, floor((from + 978307200.0) * 1000.0), &status);
    for (i = 0; format[i] && i < count; i++)
        *vector[i] = ucal_getFieldDifference(cal, floor((to + 978307200.0) * 1000.0),
            fields[strchr(letters, format[i]) - letters], &status);
    ucal_close(cal);
    return U_SUCCESS(status);
}

@interface NSCalendar : Root
- (id)timeZone;
- (NSDateComponents *)components:(NSUInteger)unitFlags fromDate:(NSDate *)startingDate toDate:(NSDate *)resultDate options:(NSUInteger)opts;
@end
@implementation NSCalendar
- (id)timeZone { return nil; }
#include "calendar-cut.inc"
@end

#define U NSDateComponentUndefined
#define NS NSCalendarUnitNanosecond
#define S NSCalendarUnitSecond
#define D NSCalendarUnitDay
static int failures, cases;

static NSDateComponents *diff(NSUInteger flags, double from, double to)
{
    NSDate *a = [[NSDate alloc] init], *b = [[NSDate alloc] init];
    a->at = from;
    b->at = to;
    return [[[NSCalendar alloc] init] components:flags fromDate:a toDate:b options:0];
}

static void expect(const char *name, NSUInteger flags, double from, double to,
    NSInteger year, NSInteger day, NSInteger hour, NSInteger minute, NSInteger second, NSInteger nanosecond)
{
    NSDateComponents *c = diff(flags, from, to);
    cases++;
    if (c != nil && [c year] == year && [c day] == day && [c hour] == hour && [c minute] == minute &&
        [c second] == second && [c nanosecond] == nanosecond)
        return;
    failures++;
    if (c == nil)
        printf("FAIL %s: nil\n", name);
    else
        printf("FAIL %s: y=%ld d=%ld H=%ld m=%ld s=%ld ns=%ld\n", name, [c year], [c day], [c hour],
            [c minute], [c second], [c nanosecond]);
}

static void expectNil(const char *name, NSUInteger flags, double from, double to)
{
    cases++;
    if (diff(flags, from, to) == nil)
        return;
    failures++;
    printf("FAIL %s: not nil\n", name);
}

int main(void)
{
    const double t = 800000000.25, month = 30 * 86400.0;
    expect("sub-millisecond", NS, t, t + 0x3p-21, U, U, U, U, U, 1431);
    expect("negative sub-millisecond", NS, t + 0x3p-21, t, U, U, U, U, U, -1431);
    expect("30 days in ns", NS, t, t + month + 0.5, U, U, U, U, U, 2592000500000000);
    expect("-30 days in ns", NS, t, t - month - 0.25, U, U, U, U, U, -2592000250000000);
    expect("calendar flag", NS | NSCalendarUnitCalendar, t, t + month, U, U, U, U, U, 2592000000000000);
    expect("second", S | NS, t, t + month + 0.25, U, U, U, U, 2592000, 250000000);
    expect("negative second", S | NS, t, t - month - 0.25, U, U, U, U, -2592000, -250000000);
    expect("day only", D | NS, t, t + month + 3600.5, U, 30, U, U, U, 3600500000000);
    expect("negative mixed", D | NSCalendarUnitHour | NSCalendarUnitMinute | S | NS,
        t, t - (2 * 86400 + 3 * 3600 + 4 * 60 + 5.125), U, -2, -3, -4, -5, -125000000);
    expect("year", NSCalendarUnitYear | NS, 0, 2 * 365 * 86400.0 + 0.5, 2, U, U, U, U, 500000000);
    expect("on the border", S | NS, 0.75, 1.75, U, U, U, U, 1, 0);
    // In milliseconds these two ends are a whole second apart; in seconds they are not.
    expect("just short of a second", S | NS, 0x1p-11, 1, U, U, U, U, 0, 999511719);
    expect("just short, negative", S | NS, 1, 0x1p-11, U, U, U, U, 0, -999511719);
    // The end rounds to a coarser grid than the start, across a millisecond edge.
    expect("millisecond edge, far apart", S | NS, 0x1.0628p-10, 0x1.0628p-10 + 1e8, U, U, U, U, 100000000, 0);
    expect("rounds up to a second", S | NS, 0, 1 - 0x1p-40, U, U, U, U, 1, 0);
    expect("rounds down to a second", S | NS, 0, 0x1p-40 - 1, U, U, U, U, -1, 0);
    expect("ns rounds up, alone", NS, 0, 1 - 0x1p-40, U, U, U, U, U, 1000000000);
    expect("largest ns", NS, 0, 9223372035.0, U, U, U, U, U, 9223372035000000000);
    expectNil("ns out of range", NS, 0, 1e10);
    expectNil("ns out of range, negative", NS, 0, -1e10);
    expectNil("infinite interval", NS, 0, INFINITY);
    expectNil("NaN date", S | NS, 0, NAN);
    zoneName = "Europe/Berlin";
    // 2026-03-28 11:00 UTC, the day before the clocks go forward.
    expect("day across a DST change", D | NS, 796388400.25, 796388400.25 + 23 * 3600 + 0.5, U, 1, U, U, U, 500000000);
    zoneName = "UTC";
    expect("without nanosecond", D | S, t, t + month + 61.5, U, 30, U, U, 61, U);
    printf("%d cases, %d failures\n", cases, failures);
    return failures != 0 || cases != 24;
}
