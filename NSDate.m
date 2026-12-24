//
//  NSDate.m
//  CoreFoundation
//
//  Copyright (c) 2014 Apportable. All rights reserved.
//


#import <Foundation/NSDate.h>
#include "CFOnce.h"
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <string.h>
#import "NSObjectInternal.h"

NSString *const NSSystemClockDidChangeNotification = @"NSSystemClockDidChangeNotification";
#import "ForFoundationOnly.h"
#import <sys/time.h>

CF_PRIVATE
@interface __NSPlaceholderDate : NSDate
+ (id)immutablePlaceholder;
@end

CF_PRIVATE
@interface __NSDate : NSDate {
    NSTimeInterval _time;
}
@end

#define NSTimeInterval1970 978307200.0
#define NSTimeIntervalDistantFuture 63113904000.0
#define NSTimeIntervalDistantPast (-63114076800.0)


@implementation NSDate

+ (id)allocWithZone:(NSZone *)zone
{
    if (self == [NSDate class])
    {
        return [__NSPlaceholderDate immutablePlaceholder];
    }
    else
    {
        return [super allocWithZone:zone];
    }
}

- (NSTimeInterval)timeIntervalSinceReferenceDate
{
    NSRequestConcreteImplementation();
    return 0.0;
}

- (CFTypeID)_cfTypeID
{
    return CFDateGetTypeID();
}

/* Its coding is a single double (NS.time), as Apple's. */
+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

- (BOOL)isNSDate__
{
    return YES;
}

@end

@implementation NSDate (NSExtendedDate)

+ (NSTimeInterval)timeIntervalSinceReferenceDate
{
    return CFAbsoluteTimeGetCurrent();
}

- (NSTimeInterval)timeIntervalSinceDate:(NSDate *)other
{
    return [self timeIntervalSinceReferenceDate] - [other timeIntervalSinceReferenceDate];
}

- (NSTimeInterval)timeIntervalSinceNow
{
    return [self timeIntervalSinceReferenceDate] - CFAbsoluteTimeGetCurrent();
}

- (NSTimeInterval)timeIntervalSince1970
{
    return [self timeIntervalSinceReferenceDate] + NSTimeInterval1970;
}

- (id)addTimeInterval:(NSTimeInterval)seconds
{
    return [self dateByAddingTimeInterval:seconds];
}

- (id)dateByAddingTimeInterval:(NSTimeInterval)ti
{
    return [[[NSDate alloc] initWithTimeIntervalSinceReferenceDate:[self timeIntervalSinceReferenceDate] + ti] autorelease];
}

- (NSDate *)earlierDate:(NSDate *)other
{
    if (other == nil)
    {
        return self;
    }
    NSTimeInterval tSelf = [self timeIntervalSinceReferenceDate];
    NSTimeInterval tOther = [other timeIntervalSinceReferenceDate];
    return tOther < tSelf ? other : self;
}

- (NSDate *)laterDate:(NSDate *)other
{
    if (other == nil)
    {
        return self;
    }
    NSTimeInterval tSelf = [self timeIntervalSinceReferenceDate];
    NSTimeInterval tOther = [other timeIntervalSinceReferenceDate];
    return tOther > tSelf ? other : self;
}

- (NSComparisonResult)compare:(NSDate *)other
{
    NSTimeInterval t1 = [self timeIntervalSinceReferenceDate];
    NSTimeInterval t2 = [other timeIntervalSinceReferenceDate];
    if (t1 < t2)
    {
        return NSOrderedAscending;
    }
    else if (t1 > t2)
    {
        return NSOrderedDescending;
    }
    else
    {
        return NSOrderedSame;
    }
}

- (NSUInteger)hash
{
    NSTimeInterval t = [self timeIntervalSinceReferenceDate];
    if (t == 0.0)
    {
        return 0;
    }
    if (isnan(t))
    {
        return 0x7FF80000U;
    }
    uint64_t bits = 0;
    memcpy(&bits, &t, sizeof(bits));
    return (NSUInteger)bits ^ (NSUInteger)(bits >> 32);
}

- (BOOL)isEqual:(id)other
{
    if (![other isNSDate__])
    {
        return NO;
    }
    return [self isEqualToDate:other];
}

- (BOOL)isEqualToDate:(NSDate *)other
{
    if (other == nil)
    {
        return NO;
    }
    return [other timeIntervalSinceReferenceDate] == [self timeIntervalSinceReferenceDate];
}

static CFDateFormatterRef _createDescriptionFormatter(CFLocaleRef locale)
{
    CFDateFormatterRef formatter = CFDateFormatterCreate(kCFAllocatorDefault, locale, kCFDateFormatterFullStyle, kCFDateFormatterFullStyle);
    if (formatter == NULL)
    {
        return NULL;
    }
    CFTimeZoneRef tz = CFTimeZoneCreateWithTimeIntervalFromGMT(kCFAllocatorDefault, 0.0);
    if (tz == NULL)
    {
        CFRelease(formatter);
        return NULL;
    }
    CFDateFormatterSetProperty(formatter, kCFDateFormatterTimeZone, tz);
    CFRelease(tz);
    CFDateFormatterSetFormat(formatter, CFSTR("yyyy-MM-dd HH:mm:ss '+0000'"));
    return formatter;
}

- (NSString *)description
{
    return [self descriptionWithLocale:nil];
}

- (NSString *)descriptionWithLocale:(id)locale
{
    static pthread_mutex_t descLock = PTHREAD_MUTEX_INITIALIZER;
    static CFLocaleRef cachedLoc = NULL;
    static CFDateFormatterRef cachedFormatter = NULL;

    // Read timestamp before taking descLock so subclass overrides cannot deadlock.
    NSTimeInterval at = [self timeIntervalSinceReferenceDate];
    CFLocaleRef effectiveLocale = NULL;
    BOOL ownsLocale = NO;

    if (locale != nil && CFGetTypeID(locale) == CFLocaleGetTypeID())
    {
        effectiveLocale = (CFLocaleRef)locale;
    }
    else
    {
        effectiveLocale = CFLocaleCopyCurrent();
        ownsLocale = YES;
    }

    if (effectiveLocale == NULL)
    {
        return nil;
    }

    CFStringRef desc = NULL;
    CFDateFormatterRef localFormatter = NULL;
    @try
    {
        if (ownsLocale)
        {
            // Only cache real CF current locales; custom NSLocale subclasses may override
            // objectForKey: or _prefs while comparing equal by identifier alone.
            pthread_mutex_lock(&descLock);
            @try
            {
                BOOL matched = (cachedLoc != NULL && cachedFormatter != NULL && CFEqual(cachedLoc, effectiveLocale));
                if (!matched)
                {
                    CFDateFormatterRef next = _createDescriptionFormatter(effectiveLocale);
                    if (next != NULL)
                    {
                        if (cachedFormatter != NULL)
                        {
                            CFRelease(cachedFormatter);
                        }
                        if (cachedLoc != NULL)
                        {
                            CFRelease(cachedLoc);
                        }
                        cachedLoc = (CFLocaleRef)CFRetain(effectiveLocale);
                        cachedFormatter = next;
                        matched = YES;
                    }
                }
                if (matched)
                {
                    desc = CFDateFormatterCreateStringWithAbsoluteTime(kCFAllocatorDefault, cachedFormatter, at);
                }
            }
            @finally
            {
                pthread_mutex_unlock(&descLock);
            }
        }
        else
        {
            localFormatter = _createDescriptionFormatter(effectiveLocale);
            if (localFormatter != NULL)
            {
                desc = CFDateFormatterCreateStringWithAbsoluteTime(kCFAllocatorDefault, localFormatter, at);
            }
        }
    }
    @finally
    {
        if (localFormatter != NULL)
        {
            CFRelease(localFormatter);
        }
        if (ownsLocale)
        {
            CFRelease(effectiveLocale);
        }
    }

    return [(NSString *)desc autorelease];
}

@end

@implementation NSDate (NSDateCreation)

+ (id)date
{
    return [[[self alloc] initWithTimeIntervalSinceReferenceDate:CFAbsoluteTimeGetCurrent()] autorelease];
}

+ (id)dateWithTimeIntervalSinceNow:(NSTimeInterval)ti
{
    return [[[self alloc] initWithTimeIntervalSinceReferenceDate:CFAbsoluteTimeGetCurrent() + ti] autorelease];
}

+ (id)dateWithTimeIntervalSinceReferenceDate:(NSTimeInterval)ti
{
    return [[[self alloc] initWithTimeIntervalSinceReferenceDate:ti] autorelease];
}

+ (id)dateWithTimeIntervalSince1970:(NSTimeInterval)ti
{
    return [[[self alloc] initWithTimeIntervalSinceReferenceDate:ti - NSTimeIntervalSince1970] autorelease];
}

+ (id)dateWithTimeInterval:(NSTimeInterval)ti sinceDate:(NSDate *)date
{
    return [[[self alloc] initWithTimeIntervalSinceReferenceDate:[date timeIntervalSinceReferenceDate] + ti] autorelease];
}

+ (NSDate *)distantFuture
{
    static NSDate *distantFuture = nil;
    static __CFOnceToken onceToken;
    CF_ONCE_BEGIN(onceToken)
        distantFuture = [[self alloc] initWithTimeIntervalSinceReferenceDate:NSTimeIntervalDistantFuture];
    CF_ONCE_END(onceToken);
    return distantFuture;
}

+ (NSDate *)distantPast
{
    static NSDate *distantPast = nil;
    static __CFOnceToken onceToken;
    CF_ONCE_BEGIN(onceToken)
        distantPast = [[self alloc] initWithTimeIntervalSinceReferenceDate:NSTimeIntervalDistantPast];
    CF_ONCE_END(onceToken);
    return distantPast;
}

- (id)init
{
    return [self initWithTimeIntervalSinceReferenceDate:CFAbsoluteTimeGetCurrent()];
}

- (id)initWithTimeIntervalSinceNow:(NSTimeInterval)ti
{
    return [self initWithTimeIntervalSinceReferenceDate:CFAbsoluteTimeGetCurrent() + ti];
}

- (id)initWithTimeIntervalSinceReferenceDate:(NSTimeInterval)ti
{
    NSRequestConcreteImplementation();
    [self release];
    return nil;
}

- (id)initWithTimeIntervalSince1970:(NSTimeInterval)ti
{
    return [self initWithTimeIntervalSinceReferenceDate:ti - NSTimeIntervalSince1970];
}

- (id)initWithTimeInterval:(NSTimeInterval)ti sinceDate:(NSDate *)other
{
    return [self initWithTimeIntervalSinceReferenceDate:ti + [other timeIntervalSinceReferenceDate]];
}

@end

@implementation __NSDate

+ (id)allocWithZone:(NSZone *)zone
{
    return [__NSPlaceholderDate immutablePlaceholder];
}

+ (id)__new:(NSTimeInterval)t
{
    __NSDate *date = ___CFAllocateObject(self);
    date->_time = t;
    return date;
}

+ (BOOL)automaticallyNotifiesObserversForKey:(NSString *)key
{
    return NO;
}

- (id)initWithTimeIntervalSinceReferenceDate:(NSTimeInterval)t
{
    return (id)[[NSDate alloc] initWithTimeIntervalSinceReferenceDate:t];
}

- (NSTimeInterval)timeIntervalSinceReferenceDate
{
    return _time;
}

- (void)dealloc
{
    // this seems strange to implement but it seems to be implemented
    [super dealloc];
}

@end

@implementation __NSPlaceholderDate

+ (id)immutablePlaceholder
{
    static __CFOnceToken once = 0L;
    static __NSPlaceholderDate *immutablePlaceholder = nil;
    CF_ONCE_BEGIN(once)
        immutablePlaceholder = [__NSPlaceholderDate alloc];
    CF_ONCE_END(once);
    return immutablePlaceholder;
}

- (NSTimeInterval)timeIntervalSinceReferenceDate
{
    return 0.0;
}

SINGLETON_RR()

- (id)init
{
    return [self initWithTimeIntervalSinceReferenceDate:CFAbsoluteTimeGetCurrent()];
}

- (id)initWithTimeIntervalSinceReferenceDate:(NSTimeInterval)t
{
    return (id)[__NSDate __new:t];
}

@end

CFDateRef CFDateCreate(CFAllocatorRef allocator, CFAbsoluteTime at) {
    return (CFDateRef)[[NSDate alloc] initWithTimeIntervalSinceReferenceDate: (NSTimeInterval)at];
}

CFTimeInterval CFDateGetAbsoluteTime(CFDateRef date) {
    return (CFTimeInterval)[(NSDate *)date timeIntervalSinceReferenceDate];
}

CFTimeInterval CFDateGetTimeIntervalSinceDate(CFDateRef date, CFDateRef otherDate) {
    return (CFTimeInterval)[(NSDate *)date timeIntervalSinceDate: (NSDate *)otherDate];
}

CFComparisonResult CFDateCompare(CFDateRef date, CFDateRef otherDate, void *context) {
    return (CFComparisonResult)[(NSDate *)date compare: (NSDate *)otherDate];
}
