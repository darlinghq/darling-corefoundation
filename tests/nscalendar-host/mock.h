// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NSCALENDAR_HOST_MOCK_H
#define NSCALENDAR_HOST_MOCK_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

typedef signed char BOOL;
typedef unsigned char Boolean;
typedef long NSInteger;
typedef unsigned long NSUInteger;
typedef long CFIndex;
typedef unsigned long CFTypeID;
typedef unsigned long CFOptionFlags;
typedef double CFAbsoluteTime;
typedef double CFTimeInterval;
typedef double NSTimeInterval;
typedef void *NSZone;
typedef const void *CFTypeRef;
typedef const void *CFAllocatorRef;
typedef const struct __CFString *CFStringRef;
typedef const struct __CFDate *CFDateRef;
typedef const struct __CFLocale *CFLocaleRef;
typedef const struct __CFTimeZone *CFTimeZoneRef;
typedef struct __CFCalendar *CFCalendarRef;
@class NSString;
@class NSTimeZone;
typedef NSString *NSCalendarIdentifier;
typedef NSUInteger NSCalendarUnit;
typedef CFIndex CFCalendarUnit;

#define YES ((BOOL)1)
#define NO ((BOOL)0)
#define true ((Boolean)1)
#define false ((Boolean)0)
#define nil ((void *)0)
#define Nil ((Class)0)
#define NSNotFound ((NSUInteger)-1)
#define kCFNotFound ((CFIndex)-1)
#define kCFAllocatorDefault ((CFAllocatorRef)NULL)
#define NSEC_PER_MSEC 1000000ULL
#define NSEC_PER_SEC 1000000000ULL
#define NSDateComponentUndefined NSIntegerMax
#define NSIntegerMax ((NSInteger)0x7fffffffffffffffL)
#define NSIntegerMin ((NSInteger)(-0x7fffffffffffffffL - 1))
#define DEBUG_BREAK() do {} while (0)

enum {
    NSCalendarUnitEra               = (1UL << 1),
    NSCalendarUnitYear              = (1UL << 2),
    NSCalendarUnitMonth             = (1UL << 3),
    NSCalendarUnitDay               = (1UL << 4),
    NSCalendarUnitHour              = (1UL << 5),
    NSCalendarUnitMinute            = (1UL << 6),
    NSCalendarUnitSecond            = (1UL << 7),
    NSCalendarUnitWeekday           = (1UL << 9),
    NSCalendarUnitWeekdayOrdinal    = (1UL << 10),
    NSCalendarUnitQuarter           = (1UL << 11),
    NSCalendarUnitWeekOfMonth       = (1UL << 12),
    NSCalendarUnitWeekOfYear        = (1UL << 13),
    NSCalendarUnitYearForWeekOfYear = (1UL << 14),
    NSCalendarUnitNanosecond        = (1UL << 15),
    NSCalendarUnitCalendar          = (1UL << 20),
    NSCalendarUnitTimeZone          = (1UL << 21)
};

typedef struct _NSRange { NSUInteger location; NSUInteger length; } NSRange;
static inline NSRange NSMakeRange(NSUInteger loc, NSUInteger len) { NSRange r = { loc, len }; return r; }
typedef struct _CFRange { CFIndex location; CFIndex length; } CFRange;

#define SINGLETON_RR() \
_Pragma("clang diagnostic push") \
_Pragma("clang diagnostic ignored \"-Wobjc-missing-super-calls\"") \
- (void)dealloc {} \
_Pragma("clang diagnostic pop") \
- (NSUInteger)retainCount { return (NSUInteger)-1; } \
- (oneway void)release {} \
- (id)retain { return self; } \
- (id)autorelease { return self; }

#if DARLING_NO_LIBDISPATCH
typedef volatile int32_t __CFOnceToken;
#define CF_ONCE_BEGIN(tok) if (__atomic_compare_exchange_n(&(tok), &(int32_t){0}, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) {
#define CF_ONCE_END(tok) __atomic_store_n(&(tok), 2, __ATOMIC_RELEASE); } else { while (__atomic_load_n(&(tok), __ATOMIC_ACQUIRE) != 2) {} }
#else
typedef long __CFOnceToken;
static inline void mock_dispatch_once(long *tok, void (^blk)(void)) {
    if (!*tok) { *tok = 1; blk(); }
}
#define CF_ONCE_BEGIN(tok) mock_dispatch_once(&(tok), ^{
#define CF_ONCE_END(tok) })
#endif

extern id class_createInstance(Class cls, size_t extraBytes);
extern id object_dispose(id obj);
extern Class class_getSuperclass(Class cls);

@interface NSObject {
@public
    Class isa;
    int _rc;
}
+ (id)alloc;
+ (id)allocWithZone:(NSZone *)zone;
+ (id)new;
+ (Class)class;
- (id)init;
- (id)retain;
- (oneway void)release;
- (id)autorelease;
- (NSUInteger)retainCount;
- (void)dealloc;
- (Class)class;
- (BOOL)isKindOfClass:(Class)cls;
- (BOOL)isEqual:(id)other;
- (NSUInteger)hash;
- (BOOL)_isDeallocating;
- (BOOL)_tryRetain;
- (NSTimeZone *)timeZone;
@end

@interface NSString : NSObject {
@public
    char *_buf;
    NSUInteger _len;
}
- (id)initWithUTF8String:(const char *)s;
- (const char *)UTF8String;
- (BOOL)isEqualToString:(NSString *)other;
@end

@interface MockConstString {
    Class isa;
    const char *_bytes;
    unsigned int _len;
}
- (Class)class;
- (BOOL)isKindOfClass:(Class)cls;
- (id)retain;
- (oneway void)release;
- (id)autorelease;
- (const char *)UTF8String;
- (BOOL)isEqual:(id)other;
- (BOOL)isEqualToString:(NSString *)other;
@end

@interface NSDate : NSObject {
@public
    NSTimeInterval _at;
}
+ (id)dateWithTimeIntervalSinceReferenceDate:(NSTimeInterval)at;
- (NSTimeInterval)timeIntervalSinceReferenceDate;
@end

@interface NSLocale : NSObject
@end

@interface NSTimeZone : NSObject
@end

@interface NSCoder : NSObject
- (BOOL)allowsKeyedCoding;
- (id)decodeObjectOfClass:(Class)cls forKey:(NSString *)key;
- (BOOL)containsValueForKey:(NSString *)key;
- (NSInteger)decodeIntegerForKey:(NSString *)key;
- (void)encodeObject:(id)obj forKey:(NSString *)key;
- (void)encodeInteger:(NSInteger)v forKey:(NSString *)key;
@end

@interface NSException : NSObject
+ (void)raise:(NSString *)name format:(NSString *)fmt, ...;
@end

@interface NSDateComponents : NSObject {
@public
    NSInteger era, year, month, day, hour, minute, second, nanosecond;
    NSInteger weekOfYear, weekOfMonth, yearForWeekOfYear, weekday, weekdayOrdinal, quarter;
    id calendar, timeZone;
}
- (NSInteger)era; - (void)setEra:(NSInteger)v;
- (NSInteger)year; - (void)setYear:(NSInteger)v;
- (NSInteger)month; - (void)setMonth:(NSInteger)v;
- (NSInteger)day; - (void)setDay:(NSInteger)v;
- (NSInteger)hour; - (void)setHour:(NSInteger)v;
- (NSInteger)minute; - (void)setMinute:(NSInteger)v;
- (NSInteger)second; - (void)setSecond:(NSInteger)v;
- (NSInteger)nanosecond; - (void)setNanosecond:(NSInteger)v;
- (NSInteger)weekOfYear; - (void)setWeekOfYear:(NSInteger)v;
- (NSInteger)weekOfMonth; - (void)setWeekOfMonth:(NSInteger)v;
- (NSInteger)yearForWeekOfYear; - (void)setYearForWeekOfYear:(NSInteger)v;
- (NSInteger)weekday; - (void)setWeekday:(NSInteger)v;
- (NSInteger)weekdayOrdinal; - (void)setWeekdayOrdinal:(NSInteger)v;
- (NSInteger)quarter; - (void)setQuarter:(NSInteger)v;
- (void)setCalendar:(id)c;
- (void)setTimeZone:(id)tz;
@end

@interface NSCalendar : NSObject
+ (id)allocWithZone:(NSZone *)zone;
+ (BOOL)supportsSecureCoding;
+ (id)currentCalendar;
- (CFTypeID)_cfTypeID;
- (BOOL)rangeOfUnit:(NSCalendarUnit)unit startDate:(NSDate **)datep interval:(NSTimeInterval *)tip forDate:(NSDate *)date;
@end

@interface __NSCFCalendar : NSCalendar
- (id)initWithCalendarIdentifier:(NSString *)ident;
- (id)initWithCoder:(NSCoder *)coder;
- (id)copyWithZone:(NSZone *)zone;
- (NSDate *)dateByAddingComponents:(NSDateComponents *)comps toDate:(NSDate *)date options:(NSUInteger)opts;
- (NSDateComponents *)components:(NSUInteger)unitFlags fromDate:(NSDate *)date;
- (NSUInteger)ordinalityOfUnit:(NSCalendarUnit)smaller inUnit:(NSCalendarUnit)larger forDate:(NSDate *)date;
- (NSRange)rangeOfUnit:(NSCalendarUnit)smaller inUnit:(NSCalendarUnit)larger forDate:(NSDate *)date;
- (void)setLocale:(NSLocale *)locale;
@end

extern NSString * const NSInvalidArgumentException;

static Class objc_lookUpClass(const char *name);
static CFTypeID CFCalendarGetTypeID(void);
static CFCalendarRef CFCalendarCopyCurrent(void);
static CFCalendarRef CFCalendarCreateWithIdentifier(CFAllocatorRef alloc, CFStringRef ident);
static CFStringRef CFCalendarGetIdentifier(CFCalendarRef cal);
static CFLocaleRef CFLocaleCopyCurrent(void);
static CFLocaleRef CFCalendarCopyLocale(CFCalendarRef cal);
static void CFCalendarSetLocale(CFCalendarRef cal, CFLocaleRef loc);
static CFTimeZoneRef CFCalendarCopyTimeZone(CFCalendarRef cal);
static void CFCalendarSetTimeZone(CFCalendarRef cal, CFTimeZoneRef tz);
static CFDateRef CFCalendarCopyGregorianStartDate(CFCalendarRef cal);
static void CFCalendarSetGregorianStartDate(CFCalendarRef cal, CFDateRef d);
static CFIndex CFCalendarGetFirstWeekday(CFCalendarRef cal);
static void CFCalendarSetFirstWeekday(CFCalendarRef cal, CFIndex w);
static CFIndex CFCalendarGetMinimumDaysInFirstWeek(CFCalendarRef cal);
static void CFCalendarSetMinimumDaysInFirstWeek(CFCalendarRef cal, CFIndex m);
static Boolean CFCalendarGetTimeRangeOfUnit(CFCalendarRef cal, CFCalendarUnit unit, CFAbsoluteTime at, CFAbsoluteTime *start, CFTimeInterval *tip);
static CFIndex CFCalendarGetOrdinalityOfUnit(CFCalendarRef cal, CFCalendarUnit smaller, CFCalendarUnit larger, CFAbsoluteTime at);
static CFRange CFCalendarGetRangeOfUnit(CFCalendarRef cal, CFCalendarUnit smaller, CFCalendarUnit larger, CFAbsoluteTime at);
static CFRange CFCalendarGetMinimumRangeOfUnit(CFCalendarRef cal, CFCalendarUnit unit);
static CFRange CFCalendarGetMaximumRangeOfUnit(CFCalendarRef cal, CFCalendarUnit unit);
static Boolean _CFCalendarAddComponentsV(CFCalendarRef cal, CFAbsoluteTime *at, CFOptionFlags opts, const char *fmt, int *vec, int count);
static Boolean _CFCalendarDecomposeAbsoluteTimeV(CFCalendarRef cal, CFAbsoluteTime at, const char *fmt, int **vec, int count);
static Boolean _CFCalendarComposeAbsoluteTimeV(CFCalendarRef cal, CFAbsoluteTime *at, const char *fmt, int *vec, int count);
static Boolean _CFCalendarGetComponentDifferenceV(CFCalendarRef cal, CFAbsoluteTime start, CFAbsoluteTime res, CFOptionFlags opts, const char *fmt, int **vec, int count);
static NSUInteger CFGetRetainCount(CFTypeRef cf);
static Boolean _CFIsDeallocating(CFTypeRef cf);
static CFTypeRef _CFTryRetain(CFTypeRef cf);
static CFTypeRef CFRetain(CFTypeRef cf);
static void CFRelease(CFTypeRef cf);
static NSUInteger CFHash(CFTypeRef cf);
static Boolean CFEqual(CFTypeRef a, CFTypeRef b);

#endif
