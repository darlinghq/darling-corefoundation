//
//  NSInputStream.m
//  CoreFoundation
//
//  Copyright (c) 2014 Apportable. All rights reserved.
//

#import <Foundation/NSRunLoop.h>
#include "CFOnce.h"
#import <Foundation/NSError.h>
#import "NSStreamInternal.h"
#import "NSObjectInternal.h"

@implementation NSInputStream
// Declared in the header; the accessors are the methods of this class.
@dynamic hasBytesAvailable;

+ (id)allocWithZone:(NSZone *)zone
{
    if (self == [NSInputStream class])
    {
        return [__NSCFInputStream allocWithZone:zone];
    }
    else
    {
        return [super allocWithZone:zone];
    }
}

- (NSInteger)read:(uint8_t *)buffer maxLength:(NSUInteger)len
{
    NSRequestConcreteImplementation();
    return 0;
}

- (BOOL)getBuffer:(uint8_t **)buffer length:(NSUInteger *)len
{
    NSRequestConcreteImplementation();
    return NO;
}

- (BOOL)hasBytesAvailable
{
    NSRequestConcreteImplementation();
    return 0;
}

@end

@implementation NSInputStream (NSInputStreamExtensions)

+ (id)inputStreamWithData:(NSData *)data
{
    return [[[self alloc] initWithData:data] autorelease];
}

+ (id)inputStreamWithFileAtPath:(NSString *)path
{
    return [[[self alloc] initWithFileAtPath:path] autorelease];
}

+ (id)inputStreamWithURL:(NSURL *)url
{
    return [[[self alloc] initWithURL:url] autorelease];
}

- (id)initWithData:(NSData *)data
{
    NSRequestConcreteImplementation();
    [self release];
    return nil;
}

- (id)initWithFileAtPath:(NSString *)path
{
    NSRequestConcreteImplementation();
    [self release];
    return nil;
}

- (id)initWithURL:(NSURL *)url
{
    NSRequestConcreteImplementation();
    [self release];
    return nil;
}

@end

@implementation __NSCFInputStream

+ (id)allocWithZone:(NSZone *)zone
{
    static __NSCFInputStream *placeholder = nil;
    static __CFOnceToken once = 0L;
    CF_ONCE_BEGIN(once)
        placeholder = (__NSCFInputStream *)[super allocWithZone:zone];
    CF_ONCE_END(once);
    return (id)placeholder;
}

+ (BOOL)automaticallyNotifiesObserversForKey:(NSString *)key
{
    return NO;
}

- (void)_unscheduleFromCFRunLoop:(CFRunLoopRef)runLoop forMode:(CFStringRef)mode
{
    CFReadStreamUnscheduleFromRunLoop((CFReadStreamRef)self, runLoop, mode);
}

- (void)_scheduleInCFRunLoop:(CFRunLoopRef)runLoop forMode:(CFStringRef)mode
{
    CFReadStreamScheduleWithRunLoop((CFReadStreamRef)self, runLoop, mode);
}

- (BOOL)_setCFClientFlags:(CFOptionFlags)flags callback:(CFReadStreamClientCallBack)callback context:(CFStreamClientContext *)context
{
    return CFReadStreamSetClient((CFReadStreamRef)self, flags, callback, context);
}

- (BOOL)hasBytesAvailable
{
    return CFReadStreamHasBytesAvailable((CFReadStreamRef)self);
}

- (BOOL)getBuffer:(uint8_t **)bytes length:(NSUInteger *)len
{
    CFIndex numBytes = 0;
    const UInt8 *buffer = CFReadStreamGetBuffer((CFReadStreamRef)self, 0, &numBytes);
    if (buffer != NULL)
    {
        if (bytes != NULL)
        {
            *bytes = (uint8_t *)buffer;
        }
        if (len != NULL)
        {
            *len = (NSUInteger)numBytes;
        }
        return YES;
    }
    else
    {
        if (bytes != NULL)
        {
            *bytes = NULL;
        }
        if (len != NULL)
        {
            *len = 0;
        }
        return NO;
    }
}

- (NSInteger)read:(uint8_t *)buffer maxLength:(NSUInteger)len
{
    return CFReadStreamRead((CFReadStreamRef)self, buffer, len);
}

- (NSError *)streamError
{
    return [CFReadStreamCopyError((CFReadStreamRef)self) autorelease];
}

- (NSStreamStatus)streamStatus
{
    return (NSStreamStatus)CFReadStreamGetStatus((CFReadStreamRef)self);
}

- (void)scheduleInRunLoop:(NSRunLoop *)aRunLoop forMode:(NSString *)mode
{
    if (aRunLoop == nil || mode == nil)
    {
        return;
    }
    CFRunLoopRef rl = [aRunLoop getCFRunLoop];
    if (rl == NULL)
    {
        return;
    }
    if ([mode isEqualToString:@"NSDefaultRunLoopMode"])
    {
        mode = (NSString *)kCFRunLoopDefaultMode;
    }
    CFReadStreamScheduleWithRunLoop((CFReadStreamRef)self, rl, (CFStringRef)mode);
}

- (void)removeFromRunLoop:(NSRunLoop *)aRunLoop forMode:(NSString *)mode
{
    if (aRunLoop == nil || mode == nil)
    {
        return;
    }
    CFRunLoopRef rl = [aRunLoop getCFRunLoop];
    if (rl == NULL)
    {
        return;
    }
    if ([mode isEqualToString:@"NSDefaultRunLoopMode"])
    {
        mode = (NSString *)kCFRunLoopDefaultMode;
    }
    CFReadStreamUnscheduleFromRunLoop((CFReadStreamRef)self, rl, (CFStringRef)mode);
}

- (id)propertyForKey:(NSString *)key
{
    return [(id)CFReadStreamCopyProperty((CFReadStreamRef)self, (CFStringRef)key) autorelease];
}

- (BOOL)setProperty:(id)property forKey:(NSString *)key
{
    return CFReadStreamSetProperty((CFReadStreamRef)self, (CFStringRef)key, (CFTypeRef)property);
}

- (id <NSStreamDelegate>)delegate
{
    id <NSStreamDelegate> d = _CFReadStreamGetClient((CFReadStreamRef)self);
    return d != nil ? d : (id <NSStreamDelegate>)self;
}

static void __NSCFInputStreamCallback(CFReadStreamRef stream, CFStreamEventType type, void *clientCallBackInfo)
{
    (void)clientCallBackInfo;
    id<NSStreamDelegate> delegate = [(NSStream *)stream delegate];
    if ([delegate respondsToSelector:@selector(stream:handleEvent:)])
    {
        [delegate stream:(NSStream *)stream handleEvent:(NSStreamEvent)type];
    }
}

- (void)setDelegate:(id <NSStreamDelegate>)delegate
{
    if (delegate == nil)
    {
        delegate = (id <NSStreamDelegate>)self;
    }
    if (delegate == (id <NSStreamDelegate>)self && ![delegate respondsToSelector:@selector(stream:handleEvent:)])
    {
        [self _setCFClientFlags:kCFStreamEventNone callback:NULL context:NULL];
        return;
    }
    CFStreamClientContext ctx = {
        0,
        delegate,
        NULL,
        NULL,
        (CFStringRef (*)(void *))&_NSCFCopyDescription
    };
    CFOptionFlags flags = kCFStreamEventOpenCompleted | kCFStreamEventHasBytesAvailable | kCFStreamEventErrorOccurred | kCFStreamEventEndEncountered;
    [self _setCFClientFlags:flags callback:&__NSCFInputStreamCallback context:&ctx];
}

- (void)close
{
    CFReadStreamClose((CFReadStreamRef)self);
}

- (void)open
{
    CFReadStreamOpen((CFReadStreamRef)self);
}

- (id)initWithURL:(NSURL *)url
{
    return (id)CFReadStreamCreateWithFile(kCFAllocatorDefault, (CFURLRef)url);
}

- (id)initWithFileAtPath:(NSString *)path
{
    if (path == nil)
    {
        return nil;
    }
    NSURL *url = [[NSURL alloc] initFileURLWithPath:path];
    id stream = [self initWithURL:url];
    [url release];
    return stream;
}

- (id)initWithData:(NSData *)data
{
    return (id)CFReadStreamCreateWithData(kCFAllocatorDefault, (CFDataRef)data);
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
    if (other == nil)
    {
        return NO;
    }
    return CFEqual((CFTypeRef)self, (CFTypeRef)other);
}

- (CFTypeID)_cfTypeID
{
    return CFReadStreamGetTypeID();
}

@end
