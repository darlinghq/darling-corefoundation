/*
 * Copyright (c) 2026 Lubos Dolezel. All rights reserved.
 */
#ifndef __COREFOUNDATION_CFONCE__
#define __COREFOUNDATION_CFONCE__ 1

#include <CoreFoundation/CFBase.h>
#include <stdint.h>
#if !DARLING_NO_LIBDISPATCH
#include <dispatch/dispatch.h>
#endif

/*
 * Run-once initialization: CF_ONCE_BEGIN(token) body CF_ONCE_END(token). With libdispatch it is dispatch_once with
 * the body as the block; without it (and without Blocks) the first thread to arrive runs the body and the
 * others wait for it. A `return` in the body leaves the function there, not just the body.
 */
#if DARLING_NO_LIBDISPATCH
#include <libkern/OSAtomic.h>
#include <sched.h>
typedef volatile int32_t __CFOnceToken; // 0 = not run, 1 = running, 2 = done
CF_INLINE int __CFOnceEnter(__CFOnceToken *token) {
    if (*token == 2) { OSMemoryBarrier(); return 0; }
    if (OSAtomicCompareAndSwap32Barrier(0, 1, token)) return 1;
    while (*token != 2) sched_yield();
    OSMemoryBarrier();
    return 0;
}
CF_INLINE void __CFOnceLeave(__CFOnceToken *token) { OSMemoryBarrier(); *token = 2; }
#define CF_ONCE_BEGIN(token) if (__CFOnceEnter(&(token))) {
#define CF_ONCE_END(token) __CFOnceLeave(&(token)); }
#else
typedef dispatch_once_t __CFOnceToken;
#define CF_ONCE_BEGIN(token) dispatch_once(&(token), ^{
#define CF_ONCE_END(token) })
#endif

/*
 * An autorelease pool around a block of statements: @autoreleasepool where the compiler has it, an
 * NSAutoreleasePool object (as the sources of Mac OS X 10.5 do) where it does not.
 */
#if defined(__clang__)
#define NS_AUTORELEASEPOOL_BEGIN @autoreleasepool {
#define NS_AUTORELEASEPOOL_END }
#else
#ifdef __OBJC__
#include <objc/runtime.h>
// A cleanup function drains the pool, so that a return, break or goto out of the statements drains it too, as it does with
// @autoreleasepool; what is returned is evaluated before.
static inline void __CFDrainAutoreleasePool(void **pool) { [(struct objc_object *)*pool drain]; }
#endif
// NSAutoreleasePool belongs to Foundation, which is above CoreFoundation: the class is looked up when it is needed
#define NS_AUTORELEASEPOOL_BEGIN { void *__autoreleasePool __attribute__((cleanup(__CFDrainAutoreleasePool), unused)) = [[(Class)objc_getClass("NSAutoreleasePool") alloc] init];
#define NS_AUTORELEASEPOOL_END }
#endif

#endif
