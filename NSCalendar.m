//
//  NSCalendar.m
//  CoreFoundation
//
//  Copyright (c) 2014 Apportable. All rights reserved.
//

#import <objc/runtime.h>
#include "CFOnce.h"
#import <Foundation/NSTimeZone.h>
#import <Foundation/NSLocale.h>
#import <Foundation/NSCoder.h>
#import <Foundation/NSException.h>
#import <Foundation/NSString.h>
#import "NSCalendarInternal.h"
#import "NSObjectInternal.h"
#include <math.h>
#include <stdlib.h>

NSString *const NSCalendarDayChangedNotification = @"NSCalendarDayChangedNotification";

extern void CFCalendarSetGregorianStartDate(CFCalendarRef calendar, CFDateRef date);
extern CFDateRef CFCalendarCopyGregorianStartDate(CFCalendarRef calendar);
extern Boolean _CFCalendarDecomposeAbsoluteTimeV(CFCalendarRef calendar, CFAbsoluteTime at, const char *componentDesc, int **componentVector, int count);
extern Boolean _CFCalendarGetComponentDifferenceV(CFCalendarRef calendar, CFAbsoluteTime startingAT, CFAbsoluteTime resultAT, CFOptionFlags options, const char *componentDesc, int **vector, int count);

// Values equal the toll-free kCFCalendarIdentifier* strings that CFCalendarCreateWithIdentifier accepts.
const NSCalendarIdentifier NSCalendarIdentifierGregorian = @"gregorian";
const NSCalendarIdentifier NSCalendarIdentifierISO8601 = @"iso8601";
const NSCalendarIdentifier NSCalendarIdentifierBuddhist = @"buddhist";
const NSCalendarIdentifier NSCalendarIdentifierChinese = @"chinese";
const NSCalendarIdentifier NSCalendarIdentifierCoptic = @"coptic";
const NSCalendarIdentifier NSCalendarIdentifierEthiopicAmeteAlem = @"ethiopic-amete-alem";
const NSCalendarIdentifier NSCalendarIdentifierEthiopicAmeteMihret = @"ethiopic";
const NSCalendarIdentifier NSCalendarIdentifierHebrew = @"hebrew";
const NSCalendarIdentifier NSCalendarIdentifierIndian = @"indian";
const NSCalendarIdentifier NSCalendarIdentifierIslamic = @"islamic";
const NSCalendarIdentifier NSCalendarIdentifierIslamicCivil = @"islamic-civil";
const NSCalendarIdentifier NSCalendarIdentifierIslamicTabular = @"islamic-tbla";
const NSCalendarIdentifier NSCalendarIdentifierIslamicUmmAlQura = @"islamic-umalqura";
const NSCalendarIdentifier NSCalendarIdentifierJapanese = @"japanese";
const NSCalendarIdentifier NSCalendarIdentifierPersian = @"persian";
const NSCalendarIdentifier NSCalendarIdentifierRepublicOfChina = @"roc";
// The calendars added in macOS 26 (public SDK header NSCalendar.h); values observed on macOS 26.1 through dlsym. They
// are identifiers only: CFCalendarCreateWithIdentifier does not build these calendars.
const NSCalendarIdentifier NSCalendarIdentifierBangla = @"bangla";
const NSCalendarIdentifier NSCalendarIdentifierDangi = @"dangi";
const NSCalendarIdentifier NSCalendarIdentifierGujarati = @"gujarati";
const NSCalendarIdentifier NSCalendarIdentifierKannada = @"kannada";
const NSCalendarIdentifier NSCalendarIdentifierMalayalam = @"malayalam";
const NSCalendarIdentifier NSCalendarIdentifierMarathi = @"marathi";
const NSCalendarIdentifier NSCalendarIdentifierOdia = @"odia";
const NSCalendarIdentifier NSCalendarIdentifierTamil = @"tamil";
const NSCalendarIdentifier NSCalendarIdentifierTelugu = @"telugu";
const NSCalendarIdentifier NSCalendarIdentifierVietnamese = @"vietnamese";
const NSCalendarIdentifier NSCalendarIdentifierVikram = @"vikram";


@interface _NSPlaceholderCalendar : __NSCFCalendar
@end

@implementation _NSPlaceholderCalendar
SINGLETON_RR()
- (BOOL)_isDeallocating { return NO; }
- (BOOL)_tryRetain { return YES; }
- (BOOL)isEqual:(id)other { return other == self; }
- (NSUInteger)hash { return (NSUInteger)(uintptr_t)self; }
@end

@implementation NSCalendar

+ (id)allocWithZone:(NSZone *)zone
{
    if (self == [NSCalendar class])
    {
        static __CFOnceToken once = 0L;
        static _NSPlaceholderCalendar *placeholder = nil;
        CF_ONCE_BEGIN(once)
            placeholder = [_NSPlaceholderCalendar allocWithZone:nil];
        CF_ONCE_END(once);
        return placeholder;
    }
    else
    {
        return [super allocWithZone:zone];
    }
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

+ (id)currentCalendar
{
    return [(NSCalendar *)CFCalendarCopyCurrent() autorelease];
}

- (CFTypeID)_cfTypeID
{
    return CFCalendarGetTypeID();
}


- (BOOL)rangeOfUnit:(NSCalendarUnit)unit startDate:(NSDate **)datep interval:(NSTimeInterval *)tip forDate:(NSDate *)date
{
    return NO;
}

@end


@implementation __NSCFCalendar

+ (BOOL)automaticallyNotifiesObserversForKey:(NSString *)key
{
    return NO;
}

// Restated because this class has its own -initWithCoder:; a secure unarchiver refuses a
// class whose decoding initializer comes from below its +supportsSecureCoding.
+ (BOOL)supportsSecureCoding
{
    return YES;
}

#define MAX_COMPS 17

static int makeCFCalendarComponentVector(NSDateComponents *comps, int *componentVector, char *format, BOOL forAdding)
{
    NSInteger era = [comps era];
    NSInteger year = [comps year];
    NSInteger month = [comps month];
    NSInteger day = [comps day];
    NSInteger hour = [comps hour];
    NSInteger minute = [comps minute];
    NSInteger second = [comps second];
    NSInteger nanosecond = [comps nanosecond];
    NSInteger weekOfYear = [comps weekOfYear];
    NSInteger weekOfMonth = [comps weekOfMonth];
    NSInteger yearForWeekOfYear = [comps yearForWeekOfYear];
    NSInteger weekday = [comps weekday];
    NSInteger weekdayOrdinal = [comps weekdayOrdinal];

    int count = 0;
    if (era != NSDateComponentUndefined)
    {
        componentVector[count] = era;
        format[count++] = 'G';
    }
    if (year != NSDateComponentUndefined)
    {
        componentVector[count] = year;
        format[count++] = 'y';
    }
    // Adding must apply both years before month, as differences take them; composing keeps its order.
    if (forAdding && yearForWeekOfYear != NSDateComponentUndefined)
    {
        componentVector[count] = yearForWeekOfYear;
        format[count++] = 'Y';
    }
    if (month != NSDateComponentUndefined)
    {
        componentVector[count] = month;
        format[count++] = 'M';
    }
    if (day != NSDateComponentUndefined)
    {
        componentVector[count] = day;
        format[count++] = 'd';
    }
    if (hour != NSDateComponentUndefined)
    {
        componentVector[count] = hour;
        format[count++] = 'H';
    }
    if (minute != NSDateComponentUndefined)
    {
        componentVector[count] = minute;
        format[count++] = 'm';
    }
    if (second != NSDateComponentUndefined)
    {
        componentVector[count] = second;
        format[count++] = 's';
    }
    if (nanosecond != NSDateComponentUndefined)
    {
        // Signed division (NSEC_PER_MSEC is unsigned on Darwin); narrowed to int like other fields for ICU ucal.
        componentVector[count] = (int)(nanosecond / (NSInteger)NSEC_PER_MSEC);
        format[count++] = 'S';
    }
    if (weekOfYear != NSDateComponentUndefined)
    {
        componentVector[count] = weekOfYear;
        format[count++] = 'w';
    }
    if (weekOfMonth != NSDateComponentUndefined)
    {
        componentVector[count] = weekOfMonth;
        format[count++] = 'W';
    }
    if (!forAdding && yearForWeekOfYear != NSDateComponentUndefined)
    {
        componentVector[count] = yearForWeekOfYear;
        format[count++] = 'Y';
    }
    if (weekday != NSDateComponentUndefined)
    {
        componentVector[count] = weekday;
        format[count++] = 'E';
    }
    if (weekdayOrdinal != NSDateComponentUndefined)
    {
        componentVector[count] = weekdayOrdinal;
        format[count++] = 'F';
    }

    format[count] = '\0';

    return count;
}

static int makeCFCalendarComponentsVector(NSUInteger unitFlags, int *componentVector, int **v, char *format)
{
    /*
        TODO: figure out how these are populated
        NSCalendarUnitQuarter

        G UCAL_ERA NSCalendarUnitEra
        y UCAL_YEAR NSCalendarUnitYear
        M UCAL_MONTH NSCalendarUnitMonth
        d UCAL_DAY_OF_MONTH NSCalendarUnitDay
        h UCAL_HOUR 
        H UCAL_HOUR_OF_DAY NSCalendarUnitHour
        m UCAL_MINUTE NSCalendarUnitMinute
        s UCAL_SECOND NSCalendarUnitSecond
        S UCAL_MILLISECOND (NSCalendarUnitNanosecond with conversion)
        w UCAL_WEEK_OF_YEAR NSCalendarUnitWeekOfYear
        W UCAL_WEEK_OF_MONTH NSCalendarUnitWeekOfMonth
        Y UCAL_YEAR_WOY NSCalendarUnitYearForWeekOfYear
        E UCAL_DAY_OF_WEEK NSCalendarUnitWeekday
        D UCAL_DAY_OF_YEAR
        F UCAL_DAY_OF_WEEK_IN_MONTH NSCalendarUnitWeekdayOrdinal
        a UCAL_AM_PM
        g UCAL_JULIAN_DAY
    */

    int count = 0;

    if ((unitFlags & NSCalendarUnitEra) != 0)
    {
        format[count++] = 'G';
    }
    if ((unitFlags & NSCalendarUnitYear) != 0)
    {
        format[count++] = 'y';
    }
    if ((unitFlags & NSCalendarUnitYearForWeekOfYear) != 0)
    {
        format[count++] = 'Y';
    }
    if ((unitFlags & NSCalendarUnitMonth) != 0 ||
        (unitFlags & NSCalendarUnitQuarter) != 0)
    {
        format[count++] = 'M';
    }
    // Differences are taken in format order, so both years must precede month, and week
    // units day, or the smaller unit absorbs them. Keep in sync with componentsFromVector.
    if ((unitFlags & NSCalendarUnitWeekOfYear) != 0)
    {
        format[count++] = 'w';
    }
    if ((unitFlags & NSCalendarUnitWeekOfMonth) != 0)
    {
        format[count++] = 'W';
    }
    if ((unitFlags & NSCalendarUnitDay) != 0)
    {
        format[count++] = 'd';
    }
    if ((unitFlags & NSCalendarUnitHour) != 0)
    {
        format[count++] = 'H';
    }
    if ((unitFlags & NSCalendarUnitMinute) != 0)
    {
        format[count++] = 'm';
    }
    if ((unitFlags & NSCalendarUnitSecond) != 0)
    {
        format[count++] = 's';
    }
    if ((unitFlags & NSCalendarUnitNanosecond) != 0)
    {
        format[count++] = 'S';
    }
    if ((unitFlags & NSCalendarUnitWeekday) != 0)
    {
        format[count++] = 'E';
    }
    if ((unitFlags & NSCalendarUnitWeekdayOrdinal) != 0)
    {
        format[count++] = 'F';
    }

    format[count] = '\0'; // ensure terminator since _CFCalendarDecomposeAbsoluteTimeV iterates on the formatter

    for (int idx = 0; idx < count; idx++)
    {
        v[idx] = &componentVector[idx];
    }

    return count;
}

static NSDateComponents *componentsFromVector(NSCalendar *self, NSUInteger unitFlags, int *componentVector)
{
    NSDateComponents *comps = [[NSDateComponents alloc] init];
    NSUInteger count = 0;
    if ((unitFlags & NSCalendarUnitEra) != 0)
    {
        [comps setEra:componentVector[count++]];
    }
    if ((unitFlags & NSCalendarUnitYear) != 0)
    {
        [comps setYear:componentVector[count++]];
    }
    if ((unitFlags & NSCalendarUnitYearForWeekOfYear) != 0)
    {
        [comps setYearForWeekOfYear:componentVector[count++]];
    }
    int month = -1;
    if ((unitFlags & NSCalendarUnitMonth) != 0 ||
        (unitFlags & NSCalendarUnitQuarter) != 0)
    {
        month = componentVector[count++];
        if ((unitFlags & NSCalendarUnitMonth) != 0)
        {
            [comps setMonth:month];
        }
    }
    if ((unitFlags & NSCalendarUnitWeekOfYear) != 0)
    {
        [comps setWeekOfYear:componentVector[count++]];
    }
    if ((unitFlags & NSCalendarUnitWeekOfMonth) != 0)
    {
        [comps setWeekOfMonth:componentVector[count++]];
    }
    if ((unitFlags & NSCalendarUnitDay) != 0)
    {
        [comps setDay:componentVector[count++]];
    }
    if ((unitFlags & NSCalendarUnitQuarter) != 0)
    {
/*
US Locale Fiscal Quarters:
1st quarter: 1 October 2013 – 31 December 2013
2nd quarter: 1 January 2014 – 31 March 2014
3rd quarter: 1 April 2014 – 30 June 2014
4th quarter: 1 July 2014 – 30 September 2014
*/
        enum {
            january = 1,
            february,
            march,
            april,
            may,
            june,
            july,
            august,
            september,
            october,
            november,
            december,
        };
        int quarter = -1;
        if (october <= month && month <= december)
        {
            quarter = 0;
        }
        else if (january <= month && month <= march)
        {
            quarter = 1;
        }
        else if (april <= month && month <= june)
        {
            quarter = 2;
        }
        else /* if (july <= month && month <= september) */
        {
            quarter = 3;
        }

        if (quarter != -1)
        {
            [comps setQuarter:quarter];
        }
        else
        {
            DEBUG_BREAK();
        }
    }
    if ((unitFlags & NSCalendarUnitHour) != 0)
    {
        [comps setHour:componentVector[count++]];
    }
    if ((unitFlags & NSCalendarUnitMinute) != 0)
    {
        [comps setMinute:componentVector[count++]];
    }
    if ((unitFlags & NSCalendarUnitSecond) != 0)
    {
        [comps setSecond:componentVector[count++]];
    }
    if ((unitFlags & NSCalendarUnitNanosecond) != 0)
    {
        [comps setNanosecond:(NSInteger)NSEC_PER_MSEC * (NSInteger)componentVector[count++]];
    }
    if ((unitFlags & NSCalendarUnitWeekday) != 0)
    {
        [comps setWeekday:componentVector[count++]];
    }
    if ((unitFlags & NSCalendarUnitWeekdayOrdinal) != 0)
    {
        [comps setWeekdayOrdinal:componentVector[count++]];
    }
    if ((unitFlags & NSCalendarUnitCalendar) != 0)
    {
        [comps setCalendar:self];
    }
    if ((unitFlags & NSCalendarUnitTimeZone) != 0)
    {
        [comps setTimeZone:[self timeZone]];
    }
    return [comps autorelease];
}

- (NSDateComponents *)components:(NSUInteger)unitFlags fromDate:(NSDate *)startingDate toDate:(NSDate *)resultDate options:(NSUInteger)opts
{
    if (startingDate == nil)
    {
        return nil;
    }

    if (resultDate == nil)
    {
        return nil;
    }


    CFAbsoluteTime startingAT = [startingDate timeIntervalSinceReferenceDate];
    CFAbsoluteTime resultAT = [resultDate timeIntervalSinceReferenceDate];

    // CF counts nanoseconds as int milliseconds, so take them from the dates and ask it for seconds.
    const int64_t perSecond = NSEC_PER_SEC;
    BOOL wantsNanosecond = (unitFlags & NSCalendarUnitNanosecond) != 0;
    BOOL onlyNanosecond = wantsNanosecond &&
        (unitFlags & ~(NSUInteger)(NSCalendarUnitNanosecond | NSCalendarUnitCalendar | NSCalendarUnitTimeZone)) == 0;
    NSUInteger cfFlags = unitFlags;
    double wholeSeconds = 0;
    int64_t nanosecond = 0;
    if (wantsNanosecond)
    {
        double interval = resultAT - startingAT;
        if (!isfinite(interval))
        {
            return nil;
        }
        nanosecond = llround(modf(interval, &wholeSeconds) * perSecond);
        if (llabs(nanosecond) == perSecond)
        {
            wholeSeconds += copysign(1, interval);
            nanosecond = 0;
        }
        cfFlags &= ~(NSUInteger)NSCalendarUnitNanosecond;
        if (!onlyNanosecond)
        {
            cfFlags |= NSCalendarUnitSecond;
        }
        // Same larger units, and no rounding in CF that could disagree with the remainder.
        startingAT = floor(startingAT);
        resultAT = startingAT + wholeSeconds;
    }

    char format[MAX_COMPS];
    int componentVector[MAX_COMPS];
    int *v[MAX_COMPS];
    int count = makeCFCalendarComponentsVector(cfFlags, componentVector, v, format);

    if (!onlyNanosecond && !_CFCalendarGetComponentDifferenceV((CFCalendarRef)self, startingAT, resultAT, (CFOptionFlags)opts, format, v, count))
    {
        return nil;
    }

    NSDateComponents *comps = componentsFromVector(self, cfFlags, componentVector);
    if (wantsNanosecond)
    {
        // Seconds the caller did not ask for belong to the nanosecond field.
        if ((unitFlags & NSCalendarUnitSecond) == 0)
        {
            double seconds = onlyNanosecond ? wholeSeconds : [comps second];
            if (fabs(seconds) >= INT64_MAX / perSecond)
            {
                return nil;
            }
            nanosecond += (int64_t)seconds * perSecond;
            if (nanosecond > NSIntegerMax || nanosecond < NSIntegerMin)
            {
                return nil;
            }
            if (!onlyNanosecond)
            {
                [comps setSecond:NSDateComponentUndefined];
            }
        }
        [comps setNanosecond:nanosecond];
    }
    return comps;
}

- (NSDate *)dateByAddingComponents:(NSDateComponents *)comps toDate:(NSDate *)date options:(NSUInteger)opts
{
    if (comps == nil)
    {
        return nil;
    }
    
    if (date == nil)
    {
        return nil;
    }

    CFAbsoluteTime absTime = [date timeIntervalSinceReferenceDate];
    char format[MAX_COMPS];
    int componentVector[MAX_COMPS];

    int count = makeCFCalendarComponentVector(comps, componentVector, format, YES);
    if (count == 0)
    {
        return [NSDate dateWithTimeIntervalSinceReferenceDate:absTime];
    }

    // TODO handle "yMldHms" for day of week - also era, nanoseconds, etc.
    if (!_CFCalendarAddComponentsV((CFCalendarRef)self, &absTime, opts, format, componentVector, count))
    {
        return nil;
    }
    return [NSDate dateWithTimeIntervalSinceReferenceDate:absTime];
}

- (NSDateComponents *)components:(NSUInteger)unitFlags fromDate:(NSDate *)date
{
    if (date == nil)
    {
        return nil;
    }
    
    CFAbsoluteTime at = [date timeIntervalSinceReferenceDate];

    char format[MAX_COMPS];
    int componentVector[MAX_COMPS];
    int *v[MAX_COMPS];
    int count = makeCFCalendarComponentsVector(unitFlags, componentVector, v, format);

    if (!_CFCalendarDecomposeAbsoluteTimeV((CFCalendarRef)self, at, format, v, count))
    {
        return nil;
    }

    return componentsFromVector(self, unitFlags, componentVector);
}



- (NSDate *)dateFromComponents:(NSDateComponents *)comps
{
    if (comps == nil)
    {
        return nil;
    }

    char format[MAX_COMPS];
    int componentVector[MAX_COMPS];

    int count = makeCFCalendarComponentVector(comps, componentVector, format, NO);

    CFAbsoluteTime absTime;

    // TODO handle "yMldHms" for day of week
    if (!_CFCalendarComposeAbsoluteTimeV((CFCalendarRef)self, &absTime, format, componentVector, count))
    {
        return nil;
    }
    return [NSDate dateWithTimeIntervalSinceReferenceDate:absTime];
}

- (BOOL)rangeOfUnit:(NSCalendarUnit)unit startDate:(NSDate **)datep interval:(NSTimeInterval *)tip forDate:(NSDate *)date
{
    if (date == nil)
    {
        return NO;
    }
    CFTimeInterval at = [date timeIntervalSinceReferenceDate];
    CFTimeInterval start = at;
    BOOL success = CFCalendarGetTimeRangeOfUnit((CFCalendarRef)self, (CFCalendarUnit)unit, at, &start, (CFTimeInterval *)tip);
    if (success && datep)
    {
        *datep = [NSDate dateWithTimeIntervalSinceReferenceDate:start];
    }
    return success;
}

- (NSUInteger)ordinalityOfUnit:(NSCalendarUnit)smaller inUnit:(NSCalendarUnit)larger forDate:(NSDate *)date
{
    if (date == nil)
    {
        return NSNotFound;
    }
    CFIndex ordinality = CFCalendarGetOrdinalityOfUnit((CFCalendarRef)self, (CFCalendarUnit)smaller, (CFCalendarUnit)larger, [date timeIntervalSinceReferenceDate]);
    return ordinality == kCFNotFound ? NSNotFound : ordinality;
}

// CF reports "no range" as kCFNotFound, which as an NSUInteger is not NSNotFound.
static NSRange rangeFromCFRange(CFRange r)
{
    return NSMakeRange(r.location == kCFNotFound ? NSNotFound : r.location, r.length == kCFNotFound ? NSNotFound : r.length);
}

- (NSRange)rangeOfUnit:(NSCalendarUnit)smaller inUnit:(NSCalendarUnit)larger forDate:(NSDate *)date
{
    if (date == nil)
    {
        return NSMakeRange(NSNotFound, 0);
    }
    CFRange r = CFCalendarGetRangeOfUnit((CFCalendarRef)self, (CFCalendarUnit)smaller, (CFCalendarUnit)larger, [date timeIntervalSinceReferenceDate]);
    return rangeFromCFRange(r);
}

- (NSRange)minimumRangeOfUnit:(NSCalendarUnit)unit
{
    CFRange r = CFCalendarGetMinimumRangeOfUnit((CFCalendarRef)self, (CFCalendarUnit)unit);
    return rangeFromCFRange(r);
}

- (NSRange)maximumRangeOfUnit:(NSCalendarUnit)unit
{
    CFRange r = CFCalendarGetMaximumRangeOfUnit((CFCalendarRef)self, (CFCalendarUnit)unit);
    return rangeFromCFRange(r);
}

- (NSDate *)gregorianStartDate
{
    return [(NSDate *)CFCalendarCopyGregorianStartDate((CFCalendarRef)self) autorelease];
}

- (void)setGregorianStartDate:(NSDate *)date
{
    CFCalendarSetGregorianStartDate((CFCalendarRef)self, (CFDateRef)date);
}

- (void)setMinimumDaysInFirstWeek:(NSUInteger)mdw
{
    CFCalendarSetMinimumDaysInFirstWeek((CFCalendarRef)self, mdw);
}

- (NSUInteger)minimumDaysInFirstWeek
{
    return CFCalendarGetMinimumDaysInFirstWeek((CFCalendarRef)self);
}

- (void)setFirstWeekday:(NSUInteger)weekday
{
    CFCalendarSetFirstWeekday((CFCalendarRef)self, weekday);
}

- (NSUInteger)firstWeekday
{
    return CFCalendarGetFirstWeekday((CFCalendarRef)self);
}

- (void)setTimeZone:(NSTimeZone *)tz
{
    CFCalendarSetTimeZone((CFCalendarRef)self, (CFTimeZoneRef)tz);
}

- (NSTimeZone *)timeZone
{
    return [(NSTimeZone *)CFCalendarCopyTimeZone((CFCalendarRef)self) autorelease];
}

- (void)setLocale:(NSLocale *)locale
{
    if (locale == nil)
    {
        CFLocaleRef current = CFLocaleCopyCurrent();
        if (current != NULL)
        {
            CFCalendarSetLocale((CFCalendarRef)self, current);
            CFRelease(current);
        }
        return;
    }
    CFCalendarSetLocale((CFCalendarRef)self, (CFLocaleRef)locale);
}

- (NSLocale *)locale
{
    return [(NSLocale *)CFCalendarCopyLocale((CFCalendarRef)self) autorelease];
}

- (id)initWithCalendarIdentifier:(NSString *)ident
{
    if (ident == nil)
    {
        return nil;
    }
    return (id)CFCalendarCreateWithIdentifier(kCFAllocatorDefault, (CFStringRef)ident);
}

- (NSString *)calendarIdentifier
{
    return (NSString *)CFCalendarGetIdentifier((CFCalendarRef)self);
}

- (Class)classForCoder
{
    return [NSCalendar class];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    if (![coder allowsKeyedCoding])
    {
        [NSException raise:NSInvalidArgumentException format:@"NSCalendar requires a keyed coder"];
        return;
    }
    [coder encodeObject:[self calendarIdentifier] forKey:@"NS.identifier"];
    [coder encodeObject:[self locale] forKey:@"NS.locale"];
    [coder encodeObject:[self timeZone] forKey:@"NS.timezone"];
    [coder encodeInteger:(NSInteger)[self firstWeekday] forKey:@"NS.firstwkdy"];
    [coder encodeInteger:(NSInteger)[self minimumDaysInFirstWeek] forKey:@"NS.mindays"];
}

// self is the shared placeholder from +allocWithZone:, which must not be released.
- (id)initWithCoder:(NSCoder *)coder
{
    if (![coder allowsKeyedCoding])
    {
        [NSException raise:NSInvalidArgumentException format:@"NSCalendar requires a keyed coder"];
        return nil;
    }
    Class stringClass = objc_lookUpClass("NSString");
    NSString *identifier = [coder decodeObjectOfClass:stringClass forKey:@"NS.identifier"];
    NSLocale *locale = [coder decodeObjectOfClass:[NSLocale class] forKey:@"NS.locale"];
    NSTimeZone *timeZone = [coder decodeObjectOfClass:[NSTimeZone class] forKey:@"NS.timezone"];
    if (![identifier isKindOfClass:stringClass])
    {
        return nil;
    }
    CFCalendarRef calendar = CFCalendarCreateWithIdentifier(kCFAllocatorDefault, (CFStringRef)identifier);
    if (calendar == NULL)
    {
        return nil;
    }
    if ([locale isKindOfClass:[NSLocale class]])
    {
        CFCalendarSetLocale(calendar, (CFLocaleRef)locale);
    }
    if ([timeZone isKindOfClass:[NSTimeZone class]])
    {
        CFCalendarSetTimeZone(calendar, (CFTimeZoneRef)timeZone);
    }
    // After the locale and time zone: changing either rebuilds the ICU calendar, which resets these two.
    if ([coder containsValueForKey:@"NS.firstwkdy"])
    {
        CFCalendarSetFirstWeekday(calendar, (CFIndex)[coder decodeIntegerForKey:@"NS.firstwkdy"]);
    }
    if ([coder containsValueForKey:@"NS.mindays"])
    {
        CFCalendarSetMinimumDaysInFirstWeek(calendar, (CFIndex)[coder decodeIntegerForKey:@"NS.mindays"]);
    }
    return (id)calendar;
}

- (id)copyWithZone:(NSZone *)zone
{
    CFCalendarRef original = (CFCalendarRef)self;
    CFStringRef ident = CFCalendarGetIdentifier(original);
    if (ident == NULL)
    {
        return nil;
    }
    CFCalendarRef copy = CFCalendarCreateWithIdentifier(kCFAllocatorDefault, ident);
    if (copy == NULL)
    {
        return nil;
    }
    CFLocaleRef locale = CFCalendarCopyLocale(original);
    if (locale != NULL)
    {
        CFCalendarSetLocale(copy, locale);
        CFRelease(locale);
    }
    CFTimeZoneRef timeZone = CFCalendarCopyTimeZone(original);
    if (timeZone != NULL)
    {
        CFCalendarSetTimeZone(copy, timeZone);
        CFRelease(timeZone);
    }
    CFDateRef gregorianStart = CFCalendarCopyGregorianStartDate(original);
    if (gregorianStart)
    {
        CFCalendarSetGregorianStartDate(copy, gregorianStart);
        CFRelease(gregorianStart);
    }
    // After the locale and time zone: changing either rebuilds the ICU calendar, which resets these two.
    CFCalendarSetFirstWeekday(copy, CFCalendarGetFirstWeekday(original));
    CFCalendarSetMinimumDaysInFirstWeek(copy, CFCalendarGetMinimumDaysInFirstWeek(original));
    return (id)copy;
}

- (NSUInteger)retainCount
{
    return CFGetRetainCount((CFTypeRef)self);
}

- (BOOL)_isDeallocating
{
    return _CFIsDeallocating((CFTypeRef)self);
}

- (BOOL)_tryRetain
{
    return _CFTryRetain((CFTypeRef)self) != NULL;
}

- (oneway void)release
{
    CFRelease((CFTypeRef)self);
}

- (id)retain
{
    return (id)CFRetain((CFTypeRef)self);
}
- (NSUInteger)hash
{
    return CFHash((CFTypeRef)self);
}

- (BOOL)isEqual:(id)other
{
    if (other == self)
    {
        return YES;
    }
    if (other == nil)
    {
        return NO;
    }
    return CFEqual((CFTypeRef)self, (CFTypeRef)other);
}

@end

