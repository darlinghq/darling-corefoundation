//
//  NSTimer.m
//  CoreFoundation
//
//  Copyright (c) 2014 Apportable. All rights reserved.
//

#import <Foundation/NSTimer.h>
#include "CFOnce.h"

#import <Foundation/NSInvocation.h>
#import <Foundation/NSMethodSignature.h>
#import <Foundation/NSRunLoop.h>

#import <objc/message.h>

#import "NSObjectInternal.h"

@implementation NSTimer

@end

CF_PRIVATE
@interface _NSTimerInfo : NSObject {
@package
    id target;
    SEL selector;
    id userInfo;
#if __BLOCKS__
    void (^block)(NSTimer*);
#endif
}
@end

@implementation _NSTimerInfo

- (id)initWithTarget:(id)aTarget selector:(SEL)aSelector userInfo:(id)info
{
    self = [super init];

    if (self)
    {
        target = [aTarget retain];
        userInfo = [info retain];
        selector = aSelector;
    }

    return self;
}

#if __BLOCKS__
- (id)initWithBlock:(void (^)(NSTimer*)) aBlock
{
    if (aBlock == NULL)
    {
        [self release];
        return nil;
    }

    self = [super init];

    if (self)
    {
        block = Block_copy(aBlock);
        if (block == NULL)
        {
            [self release];
            return nil;
        }
    }

    return self;
}
#endif /* __BLOCKS__ */

- (void)dealloc
{
#if __BLOCKS__
    if (block != NULL)
    {
        Block_release(block);
    }
#endif
    [target release];
    [userInfo release];
    [super dealloc];
}

@end

CF_PRIVATE
@interface __NSCFTimer : NSTimer
@end

extern void *_CFRunLoopTimerCopyContextInfo(CFRunLoopTimerRef rlt);

static void __NSFireTimer(__NSCFTimer *timer, _NSTimerInfo *info);

static id __NSCreateTimer(NSDate *fireDate, NSTimeInterval ti, BOOL repeats, _NSTimerInfo *timerInfo)
{
    if (timerInfo == nil)
    {
        return nil;
    }

    CFRunLoopTimerContext ctx = {
        .version = 0,
        .info = timerInfo,
        .retain = &_NSCFRetain,
        .release = &_NSCFRelease,
    };

    if (repeats == NO)
    {
        ti = 0;
    }
    else if (!(ti > 0.0))
    {
        ti = 0.0001; // If [ti] is less than or equal to 0.0 (or NaN), choose 0.1 milliseconds instead.
    }

    id timer = (id)CFRunLoopTimerCreate(kCFAllocatorDefault, [fireDate timeIntervalSinceReferenceDate], ti, 0, 0, (void (*)(CFRunLoopTimerRef, void *))&__NSFireTimer, &ctx);
    [timerInfo release];
    return timer;
}

CF_PRIVATE
@interface _NSPlaceholderTimer : NSTimer
@end

@implementation _NSPlaceholderTimer
SINGLETON_RR()
- (BOOL)_isDeallocating { return NO; }
- (BOOL)_tryRetain { return YES; }
- (BOOL)isEqual:(id)other { return other == self; }
- (NSUInteger)hash { return (NSUInteger)(uintptr_t)self; }
- (id)init { return nil; }
- (id)initWithFireDate:(NSDate *)fireDate interval:(NSTimeInterval)ti target:(id)target selector:(SEL)selector userInfo:(id)userInfo repeats:(BOOL)repeats
{
    return __NSCreateTimer(fireDate, ti, repeats, [[_NSTimerInfo alloc] initWithTarget:target selector:selector userInfo:userInfo]);
}
#if __BLOCKS__
- (instancetype)initWithFireDate:(NSDate *)fireDate
                        interval:(NSTimeInterval)ti
                         repeats:(BOOL)repeats
                           block:(void (^)(NSTimer *))block
{
    if (block == NULL)
    {
        return nil;
    }
    return __NSCreateTimer(fireDate, ti, repeats, [[_NSTimerInfo alloc] initWithBlock:block]);
}
#endif /* __BLOCKS__ */
@end

@implementation __NSCFTimer

+ (id)allocWithZone:(NSZone *)zone
{
    if (self == [__NSCFTimer class])
    {
        static id sharedTimer = nil;
        static __CFOnceToken onceToken = 0L;
        CF_ONCE_BEGIN(onceToken)
            sharedTimer = [_NSPlaceholderTimer allocWithZone:nil];
        CF_ONCE_END(onceToken);
        return sharedTimer;
    }
    return [super allocWithZone:zone];
}

+ (BOOL)automaticallyNotifiesObserversForKey:(NSString *)key
{
    return NO;
}

- (id)init
{
    return nil;
}

static void __NSFireTimer(__NSCFTimer *timer, _NSTimerInfo *info)
{
    if (info == NULL || !CFRunLoopTimerIsValid((CFRunLoopTimerRef)timer))
    {
        return;
    }
    NS_AUTORELEASEPOOL_BEGIN
        [timer retain];
        [info retain];
#if __BLOCKS__
        if (info->block)
        {
            info->block(timer);
        }
        else
#endif
        {
            [timer fire];
        }
        [info release];
        [timer release];
    NS_AUTORELEASEPOOL_END
}

- (id)initWithFireDate:(NSDate *)fireDate interval:(NSTimeInterval)ti target:(id)target selector:(SEL)selector userInfo:(id)userInfo repeats:(BOOL)repeats
{
    return __NSCreateTimer(fireDate, ti, repeats, [[_NSTimerInfo alloc] initWithTarget:target selector:selector userInfo:userInfo]);
}

#if __BLOCKS__
- (instancetype)initWithFireDate:(NSDate *)fireDate
                        interval:(NSTimeInterval)ti
                         repeats:(BOOL)repeats
                           block:(void (^)(NSTimer *))block
{
    if (block == NULL)
    {
        return nil;
    }
    return __NSCreateTimer(fireDate, ti, repeats, [[_NSTimerInfo alloc] initWithBlock:block]);
}
#endif /* __BLOCKS__ */

- (void)fire
{
    _NSTimerInfo *timerInfo = (_NSTimerInfo *)_CFRunLoopTimerCopyContextInfo((CFRunLoopTimerRef)self);
    if (timerInfo == nil)
    {
        return;
    }

    [self retain];
#if __BLOCKS__
    if (timerInfo->block != NULL)
    {
        timerInfo->block(self);
    }
    else
#endif
    if (timerInfo->target != nil && timerInfo->selector != NULL)
    {
        id target = [timerInfo->target retain];
        ((void (*)(id, SEL, id))objc_msgSend)(target, timerInfo->selector, self);
        [target release];
    }

    if (CFRunLoopTimerIsValid((CFRunLoopTimerRef)self) && CFRunLoopTimerDoesRepeat((CFRunLoopTimerRef)self) == NO)
    {
        CFRunLoopTimerInvalidate((CFRunLoopTimerRef)self);
    }
    [timerInfo release];
    [self release];
}

- (id)userInfo
{
    _NSTimerInfo *timerInfo = (_NSTimerInfo *)_CFRunLoopTimerCopyContextInfo((CFRunLoopTimerRef)self);
    if (timerInfo == nil)
    {
        return nil;
    }
    id ui = [[timerInfo->userInfo retain] autorelease];
    [timerInfo release];
    return ui;
}

- (void)setFireDate:(NSDate *)date
{
    CFRunLoopTimerSetNextFireDate((CFRunLoopTimerRef)self, [date timeIntervalSinceReferenceDate]);
}

- (NSDate *)fireDate
{
    CFAbsoluteTime t = CFRunLoopTimerGetNextFireDate((CFRunLoopTimerRef)self);
    return [NSDate dateWithTimeIntervalSinceReferenceDate:t];
}

- (void)invalidate
{
    CFRunLoopTimerInvalidate((CFRunLoopTimerRef)self);
}

- (NSTimeInterval)timeInterval
{
    return CFRunLoopTimerGetInterval((CFRunLoopTimerRef)self);
}

- (BOOL)isValid
{
    return CFRunLoopTimerIsValid((CFRunLoopTimerRef)self);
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

- (NSTimeInterval)tolerance
{
    return CFRunLoopTimerGetTolerance((CFRunLoopTimerRef)self);
}

- (void)setTolerance:(NSTimeInterval)tolerance
{
    CFRunLoopTimerSetTolerance((CFRunLoopTimerRef)self, tolerance);
}

@end
