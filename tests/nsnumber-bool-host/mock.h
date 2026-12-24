/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Minimal host ObjC mock header for testing real NSNumber.m. */
#ifndef NSNUMBER_BOOL_HOST_MOCK_H
#define NSNUMBER_BOOL_HOST_MOCK_H

#include <limits.h>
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
typedef unsigned char Boolean;
typedef uintptr_t NSUInteger;
typedef intptr_t NSInteger;
typedef void NSZone;
typedef int8_t SInt8;
typedef int16_t SInt16;
typedef int32_t SInt32;
typedef int64_t SInt64;
typedef float Float32;
typedef double Float64;
typedef intptr_t CFIndex;
typedef unsigned long CFTypeID;
typedef const void *CFTypeRef;
typedef const void *CFAllocatorRef;
typedef const void *CFDictionaryRef;
typedef const void *CFStringRef;
typedef struct {
    int64_t high;
    uint64_t low;
} _CFSInt128Struct;
typedef _CFSInt128Struct CFSInt128Struct;

typedef long NSComparisonResult;
#define NSOrderedAscending ((NSComparisonResult)-1)
#define NSOrderedSame ((NSComparisonResult)0)
#define NSOrderedDescending ((NSComparisonResult)1)

typedef NSComparisonResult CFComparisonResult;
#define kCFCompareLessThan ((CFComparisonResult)-1)
#define kCFCompareEqualTo ((CFComparisonResult)0)
#define kCFCompareGreaterThan ((CFComparisonResult)1)

typedef CFIndex CFNumberType;
enum {
    kCFNumberSInt8Type = 1,
    kCFNumberSInt16Type = 2,
    kCFNumberSInt32Type = 3,
    kCFNumberSInt64Type = 4,
    kCFNumberFloat32Type = 5,
    kCFNumberFloat64Type = 6,
    kCFNumberCharType = 7,
    kCFNumberShortType = 8,
    kCFNumberIntType = 9,
    kCFNumberLongType = 10,
    kCFNumberLongLongType = 11,
    kCFNumberFloatType = 12,
    kCFNumberDoubleType = 13,
    kCFNumberCFIndexType = 14,
    kCFNumberNSIntegerType = 15,
    kCFNumberCGFloatType = 16,
    _kCFNumberSInt128Type = 17,
};

#define kCFAllocatorDefault NULL
#define kCFAllocatorSystemDefault ((CFAllocatorRef)(uintptr_t)1)
#define HALT do { abort(); } while (0)
#define CF_EXPORT
#define CF_PRIVATE
typedef int __CFOnceToken;
static pthread_mutex_t g_once_lock = PTHREAD_MUTEX_INITIALIZER;
#define CF_ONCE_BEGIN(t) do { pthread_mutex_lock(&g_once_lock); if (!(t)) { (t) = 1;
#define CF_ONCE_END(t) } pthread_mutex_unlock(&g_once_lock); } while (0)
#define SINGLETON_RR() - (id)retain { return self; } - (oneway void)release {} - (id)autorelease { return self; }

typedef void *Method;
extern id class_createInstance(Class cls, size_t extra);
extern void object_dispose(id obj);
extern Class objc_getClass(const char *name);
extern Method class_getInstanceMethod(Class cls, SEL sel);
extern const char *method_getTypeEncoding(Method m);
extern void method_getReturnType(Method m, char *dst, size_t dst_len);
static inline Class object_getClass(id obj) { return obj ? *(Class *)(void *)obj : Nil; }

static const CFTypeID kMockNumberTypeID = 20;
static const CFTypeID kMockBooleanTypeID = 21;
static long g_cfnumber_creates = 0;
static long g_cfnumber_live = 0;
static long g_bool_passed_to_cfnumber_type2 = 0;
static long g_bool_passed_to_cfnumber_compare = 0;
static long g_dead_msgs = 0;
static long g_fail_next_get_value = 0;
static long g_reverse_compare_calls = 0;
static int g_null_default_alloc = 0;
static long g_default_alloc_calls = 0;

@interface NSObject {
@public
    Class isa;
    int _rc;
}
+ (id)alloc; + (Class)class;
- (id)init; - (id)retain; - (oneway void)release; - (id)autorelease; - (void)dealloc;
- (BOOL)isNSNumber__;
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
- (BOOL)isNSNumber__;
@end

@interface NSLocale : NSObject
@end

@interface NSException : NSObject {
@public
    NSString *_name;
    NSString *_reason;
}
+ (NSException *)exceptionWithName:(NSString *)name reason:(NSString *)reason userInfo:(id)ui;
- (NSString *)name;
@end
static NSString *const NSInvalidArgumentException = (NSString *)@"NSInvalidArgumentException";

@interface __NSCFType : NSObject {
@public
    CFTypeID _cfTypeID;
    CFNumberType _numType;
    int _isFloat;
    int _boolVal;
    int _immortal;
    double _dval;
    int64_t _ival;
    _CFSInt128Struct _i128;
}
@end

typedef __NSCFType *CFNumberRef;
typedef __NSCFType *CFBooleanRef;

@interface NSNumber : NSObject
- (char)charValue;
- (short)shortValue;
- (int)intValue;
- (long)longValue;
- (long long)longLongValue;
- (unsigned long long)unsignedLongLongValue;
- (float)floatValue;
- (double)doubleValue;
- (BOOL)boolValue;
- (NSComparisonResult)compare:(id)other;
- (NSComparisonResult)_reverseCompare:(id)other;
- (CFNumberType)_cfNumberType;
- (Boolean)_getValue:(void *)value forType:(CFNumberType)type;
@end

static CFBooleanRef kCFBooleanTrue = NULL;
static CFBooleanRef kCFBooleanFalse = NULL;

static inline CFTypeID CFNumberGetTypeID(void) { return kMockNumberTypeID; }
static inline CFTypeID CFBooleanGetTypeID(void) { return kMockBooleanTypeID; }

static inline CFTypeID CFGetTypeID(CFTypeRef cf) {
    return cf ? ((__NSCFType *)cf)->_cfTypeID : 0;
}
static inline Boolean CFBooleanGetValue(CFBooleanRef b) { return b && b->_boolVal ? 1 : 0; }
static inline CFTypeRef CFRetain(CFTypeRef cf) {
    if (!cf) return NULL;
    __NSCFType *o = (__NSCFType *)cf;
    if (!o->_immortal) o->_rc++;
    return cf;
}
static inline void CFRelease(CFTypeRef cf) {
    if (!cf) return;
    __NSCFType *o = (__NSCFType *)cf;
    if (o->_immortal) return;
    if (--o->_rc == 0) {
        if (o->_cfTypeID == kMockNumberTypeID) g_cfnumber_live--;
        object_dispose(o);
    }
}
static inline NSUInteger CFGetRetainCount(CFTypeRef cf) { return cf ? (NSUInteger)((__NSCFType *)cf)->_rc : 0; }
static inline BOOL _CFIsDeallocating(CFTypeRef cf) { (void)cf; return NO; }
static inline CFTypeRef _CFTryRetain(CFTypeRef cf) { return CFRetain(cf); }
static inline NSUInteger CFHash(CFTypeRef cf) { return (NSUInteger)(uintptr_t)cf; }

static inline Boolean CFNumberIsFloatType(CFNumberRef n) {
    return n && n->_isFloat ? 1 : 0;
}
static inline CFNumberType _CFNumberGetType(CFNumberRef n) { return n ? n->_numType : 0; }
static inline CFNumberType _CFNumberGetType2(CFNumberRef n) {
    if (n && n->_cfTypeID == kMockBooleanTypeID) {
        g_bool_passed_to_cfnumber_type2++;
        return kCFNumberCharType;
    }
    if (n && n->_cfTypeID != kMockNumberTypeID) {
        return [(NSNumber *)n _cfNumberType];
    }
    return n ? n->_numType : 0;
}

#include "mock_cfnumber.h"

#endif
