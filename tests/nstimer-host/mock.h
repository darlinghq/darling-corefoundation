// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NSTIMER_HOST_MOCK_H
#define NSTIMER_HOST_MOCK_H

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
typedef struct __CFRunLoopTimer *CFRunLoopTimerRef;
typedef void (*CFRunLoopTimerCallBack)(CFRunLoopTimerRef timer, void *info);

typedef struct CFRunLoopTimerContext {
    CFIndex version;
    void *info;
    const void *(*retain)(const void *info);
    void (*release)(const void *info);
    const void *(*copyDescription)(const void *info);
} CFRunLoopTimerContext;

#define YES ((BOOL)1)
#define NO ((BOOL)0)
#define true ((Boolean)1)
#define false ((Boolean)0)
#define nil ((void *)0)
#define Nil ((Class)0)
#define kCFAllocatorDefault ((CFAllocatorRef)NULL)
#define CF_PRIVATE
#define NS_AUTORELEASEPOOL_BEGIN
#define NS_AUTORELEASEPOOL_END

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
@end

@interface NSString : NSObject {
@public
    char *_buf;
}
- (id)initWithUTF8String:(const char *)s;
- (const char *)UTF8String;
@end

@interface MockConstString {
    Class isa;
    const char *_bytes;
    unsigned int _len;
}
- (Class)class;
- (id)retain;
- (oneway void)release;
- (id)autorelease;
- (const char *)UTF8String;
@end

@interface NSDate : NSObject {
@public
    NSTimeInterval _at;
}
+ (id)dateWithTimeIntervalSinceReferenceDate:(NSTimeInterval)at;
- (NSTimeInterval)timeIntervalSinceReferenceDate;
@end

@interface NSTimer : NSObject
@end

static const void *_NSCFRetain(const void *info);
static void _NSCFRelease(const void *info);
static CFRunLoopTimerRef CFRunLoopTimerCreate(CFAllocatorRef alloc, CFAbsoluteTime fireDate, CFTimeInterval interval, CFOptionFlags flags, CFIndex order, CFRunLoopTimerCallBack callout, CFRunLoopTimerContext *ctx);
static void CFRunLoopTimerGetContext(CFRunLoopTimerRef rlt, CFRunLoopTimerContext *ctx);
extern void *_CFRunLoopTimerCopyContextInfo(CFRunLoopTimerRef rlt);
static Boolean CFRunLoopTimerDoesRepeat(CFRunLoopTimerRef rlt);
static Boolean CFRunLoopTimerIsValid(CFRunLoopTimerRef rlt);
static void CFRunLoopTimerInvalidate(CFRunLoopTimerRef rlt);
static void CFRunLoopTimerSetNextFireDate(CFRunLoopTimerRef rlt, CFAbsoluteTime fireDate);
static CFAbsoluteTime CFRunLoopTimerGetNextFireDate(CFRunLoopTimerRef rlt);
static CFTimeInterval CFRunLoopTimerGetInterval(CFRunLoopTimerRef rlt);
static CFTimeInterval CFRunLoopTimerGetTolerance(CFRunLoopTimerRef rlt);
static void CFRunLoopTimerSetTolerance(CFRunLoopTimerRef rlt, CFTimeInterval tol);
static NSUInteger CFGetRetainCount(CFTypeRef cf);
static Boolean _CFIsDeallocating(CFTypeRef cf);
static CFTypeRef _CFTryRetain(CFTypeRef cf);
static CFTypeRef CFRetain(CFTypeRef cf);
static void CFRelease(CFTypeRef cf);
static NSUInteger CFHash(CFTypeRef cf);
static Boolean CFEqual(CFTypeRef a, CFTypeRef b);

#if __BLOCKS__
static void *mock_block_copy(const void *b);
static void mock_block_release(const void *b);
#define Block_copy(b) mock_block_copy((const void *)(b))
#define Block_release(b) mock_block_release((const void *)(b))
#endif

static void mock_msgSend(id target, SEL sel, id arg);
#define objc_msgSend mock_msgSend

#endif
