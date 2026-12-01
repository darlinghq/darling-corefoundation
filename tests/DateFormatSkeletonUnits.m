#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

// _CFDateFormatterCreateSkeletonFromTemplate and _CFCalendarGetUnitsFromDateFormat, private CoreFoundation functions that
// SwiftUI built from OpenSwiftUI imports. Neither is documented. The expected values are black-box observations of the
// functions on macOS 26.7.3 (every pattern letter, one at a time; the skeletons of the templates below), and the public ICU
// documentation of skeletons. Cases that pin an observed quirk say so.

typedef CFStringRef (*SkeletonFn)(CFStringRef tmplate, CFLocaleRef locale, int *errorCode);
typedef unsigned long (*UnitsFn)(CFStringRef format);

static int failures;

static void check_result(const char *label, BOOL ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    failures += !ok;
}

static void check_units(UnitsFn units, NSString *format, unsigned long expected)
{
    unsigned long got = units((CFStringRef)format);
    char label[160];
    snprintf(label, sizeof(label), "units of \"%s\": got 0x%lx, want 0x%lx", [format UTF8String], got, expected);
    check_result(label, got == expected);
}

static void check_skeleton(SkeletonFn skeleton, CFLocaleRef locale, NSString *tmplate, NSString *expected)
{
    int status = -77;
    CFStringRef sk = skeleton((CFStringRef)tmplate, locale, &status);
    char label[200];
    snprintf(label, sizeof(label), "skeleton of \"%s\" is \"%s\", error untouched", [tmplate UTF8String], [expected UTF8String]);
    check_result(label, sk != NULL && [(NSString *)sk isEqualToString:expected] && status == -77);
    if (sk != NULL) CFRelease(sk);
}

int main(void)
{
    NSAutoreleasePool *pool = [NSAutoreleasePool new];
    SkeletonFn skeleton = dlsym(RTLD_DEFAULT, "_CFDateFormatterCreateSkeletonFromTemplate");
    UnitsFn units = dlsym(RTLD_DEFAULT, "_CFCalendarGetUnitsFromDateFormat");
    check_result("both functions are exported", skeleton != NULL && units != NULL);
    if (!skeleton || !units) return 1;

    // The calendar unit values (NSCalendarUnit): era 1<<1, year 1<<2, month 1<<3, day 1<<4, hour 1<<5, minute 1<<6,
    // second 1<<7, weekday 1<<9, weekday ordinal 1<<10, week of month 1<<12, week of year 1<<13, year for week of
    // year 1<<14, time zone 1<<21.
    const unsigned long era = 1UL << 1, year = 1UL << 2, month = 1UL << 3, day = 1UL << 4, hour = 1UL << 5;
    const unsigned long minute = 1UL << 6, second = 1UL << 7, weekday = 1UL << 9, weekdayOrdinal = 1UL << 10;
    const unsigned long weekOfMonth = 1UL << 12, weekOfYear = 1UL << 13, yearForWeek = 1UL << 14, timeZone = 1UL << 21;

    check_units(units, @"y", year);
    check_units(units, @"yMMMd", year | month | day);
    check_units(units, @"HH:mm:ss", hour | minute | second);
    check_units(units, @"h:mm a", hour | minute);
    check_units(units, @"EEEE", weekday);
    check_units(units, @"GGGG y", era | year);
    check_units(units, @"Y 'week' w", yearForWeek | weekOfYear | hour); // 'k' of "week" is the hour letter
    check_units(units, @"hh:mm:ss a zzzz", hour | minute | second | timeZone);
    check_units(units, @"uuuu", year);
    check_units(units, @"U", year);
    check_units(units, @"r", year);
    check_units(units, @"LLLL", month);
    check_units(units, @"D", day);
    check_units(units, @"F", weekdayOrdinal);
    check_units(units, @"W", weekOfMonth);
    check_units(units, @"k:K", hour);
    check_units(units, @"a", 0);
    check_units(units, @"", 0);
    check_units(units, @"123 é", 0);
    // QUIRK cases (observed on macOS 26.7.3, tier 2): the quarter letters give the month unit, the fractional second
    // letter, 'e', 'c' and the localized hour letters 'j' and 'J' give nothing, the time zone letters give the time
    // zone unit, and quoted text is not literal.
    check_units(units, @"Q", month);
    check_units(units, @"qqq", month);
    check_units(units, @"ss.SSS", second);
    check_units(units, @"eee D", day);
    check_units(units, @"ccccc d", day);
    check_units(units, @"j", 0);
    check_units(units, @"J", 0);
    check_units(units, @"z", timeZone);
    check_units(units, @"Z", timeZone);
    check_units(units, @"O", timeZone);
    check_units(units, @"v", timeZone);
    check_units(units, @"V", timeZone);
    check_units(units, @"x", timeZone);
    check_units(units, @"X", timeZone);
    check_units(units, @"'d'", day);
    check_units(units, @"'day of year' h", year | day | hour);
    check_units(units, @"h 'o''clock'", hour);

    CFLocaleRef en = CFLocaleCreate(kCFAllocatorDefault, CFSTR("en_US"));
    check_skeleton(skeleton, en, @"EEE d", @"EEEd");
    check_skeleton(skeleton, en, @"yyyy-MM-dd", @"yyyyMMdd");
    check_skeleton(skeleton, en, @"MMMM d, y", @"yMMMMd");
    check_skeleton(skeleton, en, @"hh:mm a", @"ahhmm");
    check_skeleton(skeleton, en, @"HH:mm:ss.SSS zzz", @"HHmmssSSSzzz");
    check_skeleton(skeleton, en, @"E, d MMM y", @"yMMMEd");
    check_skeleton(skeleton, en, @"QQQQ yyyy", @"yyyyQQQQ");
    check_skeleton(skeleton, en, @"jm", @"jm");
    check_skeleton(skeleton, en, @"'abc'", @"");
    check_skeleton(skeleton, NULL, @"yMd", @"yMd");
    {
        CFLocaleRef de = CFLocaleCreate(kCFAllocatorDefault, CFSTR("de_DE"));
        check_skeleton(skeleton, de, @"EEEE, d. MMMM y", @"yMMMMEEEEd");
        CFRelease(de);
    }
    {
        // the skeleton composes with the unit function
        int status = 0;
        CFStringRef sk = skeleton((CFStringRef)@"yyyy-MM-dd", en, &status);
        check_result("units of the skeleton of yyyy-MM-dd", sk != NULL && units(sk) == (year | month | day));
        if (sk != NULL) CFRelease(sk);
    }
    {
        // the error out-parameter is optional
        CFStringRef sk = skeleton((CFStringRef)@"yMd", en, NULL);
        check_result("a NULL error out-parameter is accepted", sk != NULL && [(NSString *)sk isEqualToString:@"yMd"]);
        if (sk != NULL) CFRelease(sk);
    }
    {
        // An empty template gives NULL and U_ILLEGAL_ARGUMENT_ERROR (1); observed on macOS 26.7.3.
        int status = 0;
        check_result("an empty template gives NULL", skeleton((CFStringRef)@"", en, &status) == NULL);
        check_result("an empty template reports U_ILLEGAL_ARGUMENT_ERROR", status == 1);
    }
    {
        // A locale identifier that is not ASCII cannot name an ICU locale here (the result may be NULL), but it must not crash.
        CFLocaleRef odd = CFLocaleCreate(kCFAllocatorDefault, (CFStringRef)@"éè中");
        int status = 0;
        CFStringRef sk = skeleton((CFStringRef)@"yMd", odd, &status);
        if (sk != NULL) CFRelease(sk);
        if (odd != NULL) CFRelease(odd);
        check_result("a non-ASCII locale identifier does not crash", 1);
    }
    CFRelease(en);
    [pool drain];
    if (failures == 0) printf("PASS: date format skeleton and units\n");
    return failures ? 1 : 0;
}
