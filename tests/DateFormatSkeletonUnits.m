#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

// _CFDateFormatterCreateSkeletonFromTemplate and _CFCalendarGetUnitsFromDateFormat, private CoreFoundation functions that
// SwiftUI built from OpenSwiftUI imports. Neither is documented or observed. The expectations come from the names, the
// callers' own declarations and the public ICU documentation of skeletons and of the date format pattern letters.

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

int main(void)
{
    @autoreleasepool {
        SkeletonFn skeleton = dlsym(RTLD_DEFAULT, "_CFDateFormatterCreateSkeletonFromTemplate");
        UnitsFn units = dlsym(RTLD_DEFAULT, "_CFCalendarGetUnitsFromDateFormat");
        check_result("both functions are exported", skeleton != NULL && units != NULL);
        if (!skeleton || !units) return 1;

        // Units: the union of the units of the fields of the pattern.
        const unsigned long era = kCFCalendarUnitEra, year = kCFCalendarUnitYear, month = kCFCalendarUnitMonth;
        const unsigned long day = kCFCalendarUnitDay, hour = kCFCalendarUnitHour, minute = kCFCalendarUnitMinute;
        const unsigned long second = kCFCalendarUnitSecond, weekday = kCFCalendarUnitWeekday;
        check_units(units, @"y", year);
        check_units(units, @"yMMMd", year | month | day);
        check_units(units, @"HH:mm:ss", hour | minute | second);
        check_units(units, @"h:mm a", hour | minute);
        check_units(units, @"EEEE", weekday);
        check_units(units, @"ccccc d", weekday | day);
        check_units(units, @"GGGG y", era | year);
        check_units(units, @"Q", kCFCalendarUnitQuarter);
        check_units(units, @"ss.SSS", second | (1UL << 15));
        check_units(units, @"Y 'week' w", kCFCalendarUnitYearForWeekOfYear | kCFCalendarUnitWeekOfYear);
        // Quoted text is literal: d, y and a are not fields here, and a doubled quote is an apostrophe, not a quote.
        check_units(units, @"'day of year' h", hour);
        check_units(units, @"h 'o''clock'", hour);
        check_units(units, @"uuuu", year);
        check_units(units, @"LLLL", month);
        check_units(units, @"q", kCFCalendarUnitQuarter);
        check_units(units, @"eee D", weekday | day);
        check_units(units, @"k:K", hour);
        check_units(units, @"j", hour);
        check_units(units, @"F", kCFCalendarUnitWeekdayOrdinal);
        check_units(units, @"W", kCFCalendarUnitWeekOfMonth);
        check_units(units, @"a", 0);
        check_units(units, @"", 0);
        check_result("units of NULL is 0", units(NULL) == 0);

        // Skeletons: the fields of the template without its literal text.
        CFLocaleRef en = CFLocaleCreate(kCFAllocatorDefault, CFSTR("en_US"));
        int status = -1;
        CFStringRef sk = skeleton((CFStringRef)@"EEE d", en, &status);
        check_result("a skeleton comes back for \"EEE d\"", sk != NULL && status == 0);
        if (sk != NULL) {
            NSString *s = (NSString *)sk;
            check_result("the skeleton has the weekday and day fields and no literal text",
                         [s rangeOfString:@"E"].location != NSNotFound && [s rangeOfString:@"d"].location != NSNotFound
                         && [s rangeOfString:@" "].location == NSNotFound);
            check_units(units, s, weekday | day);
            CFRelease(sk);
        }
        sk = skeleton((CFStringRef)@"yyyy-MM-dd", en, NULL);
        check_result("a NULL error out-parameter is accepted", sk != NULL);
        if (sk != NULL) {
            NSString *s = (NSString *)sk;
            check_result("the skeleton of yyyy-MM-dd has no separators",
                         [s rangeOfString:@"-"].location == NSNotFound && [s hasPrefix:@"y"]);
            check_units(units, s, year | month | day);
            CFRelease(sk);
        }
        status = 0;
        check_result("an empty template gives NULL", skeleton((CFStringRef)@"", en, &status) == NULL);
        check_result("an empty template reports an error", status != 0);
        sk = skeleton((CFStringRef)@"'abc'", en, &status);
        check_result("a template of literal text gives an empty skeleton", sk != NULL && CFStringGetLength(sk) == 0);
        if (sk != NULL) CFRelease(sk);
        status = 0;
        check_result("a NULL template gives NULL", skeleton(NULL, en, &status) == NULL && status != 0);
        sk = skeleton((CFStringRef)@"jm", NULL, NULL);
        check_result("a NULL locale is accepted", sk != NULL);
        if (sk != NULL) CFRelease(sk);
        CFRelease(en);
    }
    if (failures == 0) printf("PASS: date format skeleton and units\n");
    return failures ? 1 : 0;
}
