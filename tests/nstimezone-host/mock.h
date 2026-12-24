#ifndef NSTIMEZONE_HOST_MOCK_H
#define NSTIMEZONE_HOST_MOCK_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <sched.h>

typedef signed char BOOL;
#define YES ((BOOL)1)
#define NO ((BOOL)0)
#define nil ((void *)0)
#define Nil ((Class)0)
typedef long NSInteger;
typedef unsigned long NSUInteger;
typedef double NSTimeInterval;
typedef double CFAbsoluteTime;
typedef double CFTimeInterval;
typedef unsigned long CFTypeID;
typedef unsigned long CFHashCode;
typedef long CFIndex;
typedef unsigned char Boolean;
typedef void NSZone;
typedef const void *CFTypeRef;
typedef const void *CFAllocatorRef;
typedef const void *CFStringRef;
typedef const void *CFDataRef;
typedef const void *CFArrayRef;
typedef const void *CFDictionaryRef;
typedef const void *CFLocaleRef;
typedef const void *CFTimeZoneRef;
typedef NSInteger NSTimeZoneNameStyle;
typedef NSInteger CFTimeZoneNameStyle;
@class NSString, NSData, NSDate, NSArray, NSDictionary, NSLocale;
typedef NSString *NSNotificationName;

#define kCFAllocatorDefault NULL
#define CFSTR(s) ((CFStringRef)@"" s)

typedef volatile int32_t __CFOnceToken;
#if DARLING_NO_LIBDISPATCH
static inline int __CFOnceEnter(__CFOnceToken *tok) {
    if (*tok == 2) return 0;
    if (__sync_bool_compare_and_swap(tok, 0, 1)) return 1;
    while (*tok != 2) sched_yield();
    return 0;
}
static inline void __CFOnceLeave(__CFOnceToken *tok) { __sync_synchronize(); *tok = 2; }
#define CF_ONCE_BEGIN(tok) if (__CFOnceEnter(&(tok))) {
#define CF_ONCE_END(tok) __CFOnceLeave(&(tok)); }
#else
static inline void __mock_dispatch_once(__CFOnceToken *tok, void (^blk)(void)) {
    if (*tok == 2) { __sync_synchronize(); return; }
    if (__sync_bool_compare_and_swap(tok, 0, 1)) {
        blk();
        __sync_synchronize();
        *tok = 2;
        return;
    }
    while (*tok != 2) sched_yield();
    __sync_synchronize();
}
#define CF_ONCE_BEGIN(tok) __mock_dispatch_once(&(tok), ^{
#define CF_ONCE_END(tok) })
#endif

#define SINGLETON_RR() \
- (id)retain { return self; } \
- (oneway void)release {} \
- (id)autorelease { return self; } \
- (NSUInteger)retainCount { return (NSUInteger)LONG_MAX; }

extern Class objc_getClass(const char *name);
extern id class_createInstance(Class cls, size_t extraBytes);
extern id object_dispose(id obj);
void *_NSConcreteStackBlock[32];
void *_NSConcreteGlobalBlock[32];
void _Block_object_assign(void *dst, const void *src, int flags) { (void)dst; (void)src; (void)flags; }
void _Block_object_dispose(const void *obj, int flags) { (void)obj; (void)flags; }

/* Tracking counters & abort guards */
static int g_nscache_allocs = 0;
static int g_nsdate_allocs = 0;
static int g_cfdict_copy_calls = 0;
static int g_cfdict_return_null = 0;
static int g_cfdict_live = 0;
static int g_cflocale_return_null = 0;
static int g_cflocale_live = 0;
static int g_cfstr_live = 0;
static int g_cfabbrev_return_null = 0;
static int g_cftz_live = 0;
static int g_cfequal_non_cftz = 0;
static int g_req_concrete = 0;
static int g_throw_in_factory_init = 0;
static int g_last_fmt_had_ld = 0;
static NSInteger g_mock_tz_offset = 7200;
static CFAbsoluteTime g_mock_next_trans = 0.0;
static CFAbsoluteTime g_now = 800000000.0;

static void NSRequestConcreteImplementation(void) { g_req_concrete++; }
static CFAbsoluteTime CFAbsoluteTimeGetCurrent(void) { return g_now; }

@interface NSObject {
@public
    Class isa;
    int32_t _rc;
}
+ (id)alloc;
+ (id)allocWithZone:(NSZone *)zone;
+ (Class)class;
- (Class)class;
- (id)init;
- (id)retain;
- (oneway void)release;
- (id)autorelease;
- (NSUInteger)retainCount;
- (void)dealloc;
- (BOOL)isEqual:(id)other;
- (NSUInteger)hash;
- (BOOL)isNSTimeZone__;
- (NSString *)description;
@end

@interface MockConstString {
    Class isa;
    const char *_bytes;
    unsigned int _len;
}
- (id)retain;
- (oneway void)release;
- (id)autorelease;
- (id)copy;
- (id)copyWithZone:(NSZone *)zone;
- (const char *)UTF8String;
- (BOOL)isEqualToString:(NSString *)other;
- (BOOL)isEqual:(id)other;
- (NSUInteger)hash;
- (Class)class;
- (BOOL)isNSTimeZone__;
@end

@interface NSString : NSObject {
    char *_buf;
}
+ (id)stringWithUTF8String:(const char *)s;
- (const char *)UTF8String;
- (BOOL)isEqualToString:(NSString *)other;
- (id)copy;
- (id)copyWithZone:(NSZone *)zone;
@end

@interface NSData : NSObject {
    char *_bytes;
    NSUInteger _len;
}
+ (id)dataWithBytes:(const void *)b length:(NSUInteger)n;
- (BOOL)isEqualToData:(NSData *)other;
- (NSUInteger)length;
- (id)copy;
@end

@interface NSDate : NSObject {
    CFAbsoluteTime _t;
}
+ (NSDate *)date;
+ (NSDate *)dateWithTimeIntervalSinceReferenceDate:(CFAbsoluteTime)t;
- (CFAbsoluteTime)timeIntervalSinceReferenceDate;
@end

@interface NSCache : NSObject
- (id)objectForKey:(id)key;
- (void)setObject:(id)obj forKey:(id)key cost:(NSUInteger)g;
@end
@interface NSArray : NSObject
@end
@interface NSDictionary : NSObject
@end
@interface NSLocale : NSObject
@end
@interface NSException : NSObject
+ (void)raise:(NSString *)name format:(NSString *)fmt, ...;
@end

@interface NSTimeZone : NSObject
- (NSString *)name;
- (NSData *)data;
- (NSInteger)secondsFromGMTForDate:(NSDate *)aDate;
- (NSString *)abbreviationForDate:(NSDate *)aDate;
- (BOOL)isDaylightSavingTimeForDate:(NSDate *)aDate;
- (NSTimeInterval)daylightSavingTimeOffsetForDate:(NSDate *)aDate;
- (NSDate *)nextDaylightSavingTimeTransitionAfterDate:(NSDate *)aDate;
- (id)copyWithZone:(NSZone *)zone;
- (CFTypeID)_cfTypeID;
- (BOOL)isNSTimeZone__;
@end

@interface NSTimeZone (NSExtendedTimeZone)
+ (NSTimeZone *)systemTimeZone;
+ (void)resetSystemTimeZone;
+ (NSTimeZone *)defaultTimeZone;
+ (void)setDefaultTimeZone:(NSTimeZone *)aTimeZone;
+ (NSTimeZone *)localTimeZone;
+ (NSArray *)knownTimeZoneNames;
+ (NSDictionary *)abbreviationDictionary;
+ (void)setAbbreviationDictionary:(NSDictionary *)dict;
- (NSInteger)secondsFromGMT;
- (NSString *)abbreviation;
- (BOOL)isDaylightSavingTime;
- (NSTimeInterval)daylightSavingTimeOffset;
- (NSDate *)nextDaylightSavingTimeTransition;
- (BOOL)isEqualToTimeZone:(NSTimeZone *)aTimeZone;
- (NSString *)localizedName:(NSTimeZoneNameStyle)style locale:(NSLocale *)locale;
@end

@interface NSTimeZone (NSTimeZoneCreation)
+ (id)timeZoneWithName:(NSString *)tzName;
+ (id)timeZoneWithName:(NSString *)tzName data:(NSData *)aData;
+ (id)timeZoneForSecondsFromGMT:(NSInteger)seconds;
+ (id)timeZoneWithAbbreviation:(NSString *)abbreviation;
- (id)initWithName:(NSString *)tzName;
- (id)initWithName:(NSString *)tzName data:(NSData *)aData;
@end

@interface __NSPlaceholderTimeZone : NSTimeZone
+ (id)immutablePlaceholder;
- (id)__initWithName:(NSString *)name data:(NSData *)data cache:(BOOL)shouldCache;
@end

@interface __NSTimeZone : NSTimeZone {
@public
    NSString *_tzName;
    NSData *_tzData;
}
@end

/* Mock CF APIs */
static CFTypeID CFTimeZoneGetTypeID(void) { return 42; }
static Boolean _CFIsDeallocating(CFTypeRef cf) { (void)cf; return 0; }
static CFTypeRef _CFTryRetain(CFTypeRef cf);
static NSUInteger CFGetRetainCount(CFTypeRef cf);
static CFTypeRef CFRetain(CFTypeRef cf);
static void CFRelease(CFTypeRef cf);
static CFHashCode CFHash(CFTypeRef cf) { return [(id)cf hash]; }

static Boolean CFEqual(CFTypeRef a, CFTypeRef b) {
    if ([(id)a class] != objc_getClass("__NSTimeZone") || [(id)b class] != objc_getClass("__NSTimeZone")) {
        g_cfequal_non_cftz++;
        return 0;
    }
    __NSTimeZone *t1 = (__NSTimeZone *)a;
    __NSTimeZone *t2 = (__NSTimeZone *)b;
    return ([[t1 name] isEqualToString:[t2 name]] && [[t1 data] isEqualToData:[t2 data]]) ? 1 : 0;
}

static CFDictionaryRef CFTimeZoneCopyAbbreviationDictionary(void) {
    g_cfdict_copy_calls++;
    if (g_cfdict_return_null) return NULL;
    g_cfdict_live++;
    return (CFDictionaryRef)[[NSDictionary alloc] init];
}
static const void *CFDictionaryGetValue(CFDictionaryRef d, const void *key) {
    (void)d;
    if (key == NULL) {
        fprintf(stderr, "ABORT: CFDictionaryGetValue NULL key\n");
        abort();
    }
    if (strcmp([(NSString *)key UTF8String], "UTC") == 0)
        return (const void *)@"UTC";
    return NULL;
}
static CFLocaleRef CFLocaleCopyCurrent(void) {
    if (g_cflocale_return_null) return NULL;
    g_cflocale_live++;
    return (CFLocaleRef)[[NSLocale alloc] init];
}
static CFStringRef CFTimeZoneCopyLocalizedName(CFTimeZoneRef tz, CFTimeZoneNameStyle st, CFLocaleRef loc) {
    (void)tz; (void)st;
    if (loc == NULL) {
        fprintf(stderr, "ABORT: CFTimeZoneCopyLocalizedName NULL locale\n");
        abort();
    }
    g_cfstr_live++;
    return (CFStringRef)[NSString stringWithUTF8String:"LocalizedTZ"];
}
static CFStringRef CFStringCreateWithFormat(CFAllocatorRef a, CFDictionaryRef o, CFStringRef fmt, ...) {
    (void)a; (void)o;
    const char *f = [(NSString *)fmt UTF8String];
    g_last_fmt_had_ld = (strstr(f, "%ld") != NULL);
    va_list ap;
    va_start(ap, fmt);
    NSString *s1 = va_arg(ap, NSString *);
    NSString *s2 = va_arg(ap, NSString *);
    long off = strstr(f, "%ld") ? va_arg(ap, long) : (long)va_arg(ap, int);
    va_end(ap);
    char buf[256];
    snprintf(buf, sizeof(buf), "%s (%s) %ld", s1 ? [s1 UTF8String] : "(null)", s2 ? [s2 UTF8String] : "(null)", off);
    g_cfstr_live++;
    return (CFStringRef)[NSString stringWithUTF8String:buf];
}

static CFTimeZoneRef CFTimeZoneCreate(CFAllocatorRef a, CFStringRef name, CFDataRef data);
static CFTimeZoneRef CFTimeZoneCreateWithName(CFAllocatorRef a, CFStringRef name, Boolean tryAbbrev);
static CFTimeZoneRef CFTimeZoneCreateWithTimeIntervalFromGMT(CFAllocatorRef a, CFTimeInterval ti);
static CFTimeZoneRef CFTimeZoneCopySystem(void);
static CFTimeZoneRef CFTimeZoneCopyDefault(void);
static void CFTimeZoneResetSystem(void) {}
static void CFTimeZoneSetDefault(CFTimeZoneRef tz) { (void)tz; }
static CFArrayRef CFTimeZoneCopyKnownNames(void) { return NULL; }
static void CFTimeZoneSetAbbreviationDictionary(CFDictionaryRef d) { (void)d; }
static CFStringRef CFTimeZoneGetName(CFTimeZoneRef tz);
static CFDataRef CFTimeZoneGetData(CFTimeZoneRef tz);
static CFTimeInterval CFTimeZoneGetSecondsFromGMT(CFTimeZoneRef tz, CFAbsoluteTime at) { (void)tz; (void)at; return (CFTimeInterval)g_mock_tz_offset; }
static CFStringRef CFTimeZoneCopyAbbreviation(CFTimeZoneRef tz, CFAbsoluteTime at) {
    (void)tz; (void)at;
    if (g_cfabbrev_return_null) return NULL;
    g_cfstr_live++;
    return (CFStringRef)[NSString stringWithUTF8String:"EET"];
}
static Boolean CFTimeZoneIsDaylightSavingTime(CFTimeZoneRef tz, CFAbsoluteTime at) { (void)tz; (void)at; return 1; }
static CFTimeInterval CFTimeZoneGetDaylightSavingTimeOffset(CFTimeZoneRef tz, CFAbsoluteTime at) { (void)tz; (void)at; return 3600.0; }
static CFAbsoluteTime CFTimeZoneGetNextDaylightSavingTimeTransition(CFTimeZoneRef tz, CFAbsoluteTime at) { (void)tz; (void)at; return g_mock_next_trans; }

#endif
