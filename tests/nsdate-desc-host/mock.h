/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Minimal host ObjC mock header for testing real NSDate.m. */
#ifndef NSDATE_DESC_HOST_MOCK_H
#define NSDATE_DESC_HOST_MOCK_H

#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef signed char BOOL;
#define YES ((BOOL)1)
#define NO ((BOOL)0)
#define nil ((void *)0)
#define Nil ((Class)0)
typedef uintptr_t NSUInteger;
typedef intptr_t NSInteger;
typedef void NSZone;
typedef double NSTimeInterval;
typedef double CFAbsoluteTime;
typedef double CFTimeInterval;
typedef long NSComparisonResult;
#define NSOrderedAscending ((NSComparisonResult)-1)
#define NSOrderedSame ((NSComparisonResult)0)
#define NSOrderedDescending ((NSComparisonResult)1)
typedef NSComparisonResult CFComparisonResult;
typedef unsigned long CFTypeID;
typedef const void *CFTypeRef;
typedef const void *CFAllocatorRef;
#define kCFAllocatorDefault NULL
#define CF_PRIVATE
typedef long __CFOnceToken;
#define CF_ONCE_BEGIN(t) if (!(t)) { (t) = 1;
#define CF_ONCE_END(t) }
#define kCFDateFormatterFullStyle 4
#define kCFDateFormatterTimeZone "tz"
#define CFSTR(s) @s
#define NSTimeIntervalSince1970 978307200.0
#define NSRequestConcreteImplementation() ((void)0)
#define SINGLETON_RR() - (id)retain { return self; } - (oneway void)release {} - (id)autorelease { return self; }

extern id class_createInstance(Class cls, size_t extra);
extern void object_dispose(id obj);
static inline Class object_getClass(id obj) { return obj ? *(Class *)(void *)obj : Nil; }
static inline id ___CFAllocateObject(Class cls) {
    id o = class_createInstance(cls, 0);
    return o;
}

static const CFTypeID kMockLocaleTypeID = 10;
static const CFTypeID kMockDateTypeID = 11;
static long g_fmt_creates = 0, g_fmt_releases = 0, g_fmt_live = 0;
static long g_loc_creates = 0, g_loc_live = 0, g_tz_live = 0;
static long g_format_calls = 0, g_dead_messages = 0;
static const char *g_current_loc_id = "en_US";
static const char *g_last_fmt_loc_id = NULL;
static long g_return_null_fmt = 0, g_return_null_tz = 0, g_return_null_loc = 0;
static long g_return_null_fmt_str = 0;
static int g_return_fresh_current = 1;
static double g_last_fmt_at = 0.0;

static void reset_counters(void) {
    g_fmt_creates = 0; g_fmt_releases = 0;
    g_format_calls = 0; g_dead_messages = 0;
    g_return_null_fmt = 0; g_return_null_tz = 0; g_return_null_loc = 0;
    g_return_null_fmt_str = 0;
}

@interface NSObject {
@public
    Class isa;
    int _rc;
    int _kind; /* 1=loc, 2=fmt, 3=tz, 4=str */
    char _tag[32];
}
+ (id)alloc; + (id)allocWithZone:(NSZone *)z; + (Class)class;
- (id)init; - (id)retain; - (oneway void)release; - (id)autorelease; - (void)dealloc;
- (NSUInteger)hash; - (BOOL)isEqual:(id)other;
- (BOOL)isNSDate__;
- (NSTimeInterval)timeIntervalSinceReferenceDate;
@end

@interface NSObject (MockUnrec)
- (void)doesNotRecognizeSelector:(SEL)cmd;
@end

@interface NSString : NSObject
- (const char *)UTF8String;
- (BOOL)isEqualToString:(NSString *)other;
@end

@interface MockConstString { Class isa; const char *c_string; unsigned int c_len; }
- (id)retain; - (oneway void)release; - (id)autorelease;
- (const char *)UTF8String;
- (BOOL)isEqual:(id)other;
- (BOOL)isEqualToString:(NSString *)other;
- (BOOL)isNSDate__;
@end

@interface NSDate : NSObject
- (NSTimeInterval)timeIntervalSinceReferenceDate;
@end

@interface NSDate (NSExtendedDate)
- (NSDate *)earlierDate:(NSDate *)other;
- (NSDate *)laterDate:(NSDate *)other;
- (NSComparisonResult)compare:(NSDate *)other;
- (NSUInteger)hash;
- (BOOL)isEqual:(id)other;
- (BOOL)isEqualToDate:(NSDate *)other;
- (NSString *)description;
- (NSString *)descriptionWithLocale:(id)locale;
@end

@interface NSDate (NSDateCreation)
+ (id)date;
+ (id)dateWithTimeIntervalSinceReferenceDate:(NSTimeInterval)ti;
+ (id)dateWithTimeIntervalSince1970:(NSTimeInterval)ti;
+ (NSDate *)distantFuture;
+ (NSDate *)distantPast;
- (id)initWithTimeIntervalSinceReferenceDate:(NSTimeInterval)ti;
@end

typedef NSObject *CFLocaleRef;
typedef NSObject *CFDateFormatterRef;
typedef NSObject *CFTimeZoneRef;
typedef NSObject *CFDateRef;
typedef NSString *CFStringRef;

@implementation NSObject
+ (id)alloc { return [self allocWithZone:NULL]; }
+ (id)allocWithZone:(NSZone *)z {
    (void)z; NSObject *o = (NSObject *)class_createInstance(self, 0);
    o->_rc = 1; return o;
}
+ (Class)class { return self; }
- (id)init { return self; }
- (id)retain { _rc++; return self; }
- (oneway void)release { if (--_rc <= 0) [self dealloc]; }
- (id)autorelease { return self; }
- (void)dealloc {
    if (_kind == 1) g_loc_live--;
    else if (_kind == 2) { g_fmt_live--; g_fmt_releases++; }
    else if (_kind == 3) g_tz_live--;
    object_dispose(self);
}
- (NSUInteger)hash { return (NSUInteger)(uintptr_t)self; }
- (BOOL)isEqual:(id)other { return self == other; }
- (BOOL)isNSDate__ { return NO; }
- (NSTimeInterval)timeIntervalSinceReferenceDate { return 0.0; }
@end

@implementation NSObject (MockUnrec)
- (void)doesNotRecognizeSelector:(SEL)cmd { (void)cmd; g_dead_messages++; }
@end

@implementation NSString
- (const char *)UTF8String { return _tag; }
- (BOOL)isEqualToString:(NSString *)other {
    return other && strcmp([self UTF8String], [other UTF8String]) == 0;
}
@end

@implementation MockConstString
- (id)retain { return self; }
- (oneway void)release {}
- (id)autorelease { return self; }
- (const char *)UTF8String { return c_string ? c_string : ""; }
- (BOOL)isEqual:(id)other {
    return other && strcmp([self UTF8String], [(NSString *)other UTF8String]) == 0;
}
- (BOOL)isEqualToString:(NSString *)other { return [self isEqual:other]; }
- (BOOL)isNSDate__ { return NO; }
@end

static NSObject *make_loc(const char *idStr) {
    NSObject *o = [[NSObject alloc] init];
    o->_kind = 1;
    strncpy(o->_tag, idStr, sizeof(o->_tag) - 1);
    g_loc_creates++; g_loc_live++;
    return o;
}
static inline CFTypeRef CFRetain(CFTypeRef p) { return p ? (CFTypeRef)[(id)p retain] : NULL; }
static inline void CFRelease(CFTypeRef p) { if (p) [(id)p release]; }
static inline CFTypeID CFGetTypeID(CFTypeRef p) {
    if (!p) return 0;
    /* Avoid reading NSObject._kind on MockConstString (wrong-type access). */
    if (object_getClass((id)p) != [NSObject class]) return kMockDateTypeID;
    return ((NSObject *)p)->_kind == 1 ? kMockLocaleTypeID : kMockDateTypeID;
}
static inline CFTypeID CFLocaleGetTypeID(void) { return kMockLocaleTypeID; }
static inline CFTypeID CFDateGetTypeID(void) { return kMockDateTypeID; }
static inline int CFEqual(CFTypeRef a, CFTypeRef b) {
    if (!a || !b) abort(); /* Mirror real CFRuntime.c halt on NULL. */
    if (a == b) return 1;
    return strcmp(((NSObject *)a)->_tag, ((NSObject *)b)->_tag) == 0;
}
static NSObject *g_shared_loc = nil;
static inline CFLocaleRef CFLocaleCopyCurrent(void) {
    if (g_return_null_loc) return NULL;
    if (g_return_fresh_current) return make_loc(g_current_loc_id);
    if (!g_shared_loc) g_shared_loc = make_loc(g_current_loc_id);
    return (CFLocaleRef)[g_shared_loc retain];
}
static inline CFAbsoluteTime CFAbsoluteTimeGetCurrent(void) { return 100.0; }
static inline CFDateFormatterRef CFDateFormatterCreate(CFAllocatorRef a, CFLocaleRef loc, int d, int t) {
    (void)a; (void)d; (void)t;
    g_fmt_creates++;
    if (g_return_null_fmt) return NULL;
    NSObject *f = [[NSObject alloc] init];
    f->_kind = 2;
    strncpy(f->_tag, loc ? loc->_tag : "", sizeof(f->_tag) - 1);
    g_fmt_live++;
    return f;
}
static inline CFTimeZoneRef CFTimeZoneCreateWithTimeIntervalFromGMT(CFAllocatorRef a, NSTimeInterval ti) {
    (void)a; (void)ti;
    if (g_return_null_tz) return NULL;
    NSObject *tz = [[NSObject alloc] init];
    tz->_kind = 3; g_tz_live++;
    return tz;
}
static inline void CFDateFormatterSetProperty(CFDateFormatterRef f, const char *k, CFTypeRef v) { (void)f;(void)k;(void)v; }
static inline void CFDateFormatterSetFormat(CFDateFormatterRef f, CFStringRef fmt) { (void)f;(void)fmt; }
static inline CFStringRef CFDateFormatterCreateStringWithAbsoluteTime(CFAllocatorRef a, CFDateFormatterRef f, CFAbsoluteTime at) {
    (void)a;
    g_format_calls++;
    g_last_fmt_at = at;
    g_last_fmt_loc_id = f ? f->_tag : NULL;
    if (g_return_null_fmt_str) return NULL;
    NSString *s = [[NSString alloc] init];
    s->_kind = 4;
    snprintf(s->_tag, sizeof(s->_tag), "fmt:%s:%.0f", f ? f->_tag : "NULL", at);
    return s;
}
static inline CFStringRef CFDateFormatterCreateStringWithDate(CFAllocatorRef a, CFDateFormatterRef f, CFDateRef d) {
    return CFDateFormatterCreateStringWithAbsoluteTime(a, f, [(NSDate *)d timeIntervalSinceReferenceDate]);
}

#endif
