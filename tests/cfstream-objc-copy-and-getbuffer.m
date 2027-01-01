// Regression tests for CFStream ObjC subclass bridging:
// - CFWriteStreamCopyError dispatches to NSOutputStream subclasses
// - CFReadStream/CFWriteStream CopyError and CopyProperty retain (+1 Copy Rule)
// - CFReadStreamGetBuffer handles ObjC subclasses cleanly (and NULL numBytesRead on Darling)
// Build: clang cfstream-objc-copy-and-getbuffer.m -framework Foundation (add -DDARLING=1 on Darling)
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

static void expect(int cond, const char *name, int line)
{
    if (!cond)
    {
        printf("FAIL line %d: %s\n", line, name);
        failures++;
    }
}

#define EXPECT(cond, name) expect((cond), (name), __LINE__)

@interface PropTracker : NSObject
{
    int *_deallocCount;
}
- (id)initWithDeallocCounter:(int *)counter;
@end

@implementation PropTracker
- (id)initWithDeallocCounter:(int *)counter
{
    self = [super init];
    if (self != nil)
    {
        _deallocCount = counter;
    }
    return self;
}
- (void)dealloc
{
    if (_deallocCount != NULL)
    {
        (*_deallocCount)++;
    }
    [super dealloc];
}
@end

@interface SubInputStream : NSInputStream
{
    NSError *_err;
    id _prop;
    int *_ephemeralDealloc;
    uint8_t _buf[8];
    NSUInteger _bufLen;
    BOOL _hasBuf;
}
- (void)setTestError:(NSError *)err;
- (void)setTestProperty:(id)prop;
- (void)setEphemeralDeallocCounter:(int *)counter;
- (void)setHasBuffer:(BOOL)flag;
@end

@implementation SubInputStream
- (id)init
{
    self = [super init];
    if (self != nil)
    {
        memcpy(_buf, "hello", 5);
        _bufLen = 5;
        _hasBuf = YES;
    }
    return self;
}
- (void)dealloc
{
    [_err release];
    [_prop release];
    [super dealloc];
}
- (void)setTestError:(NSError *)err
{
    if (_err != err)
    {
        [_err release];
        _err = [err retain];
    }
}
- (void)setTestProperty:(id)prop
{
    if (_prop != prop)
    {
        [_prop release];
        _prop = [prop retain];
    }
}
- (void)setEphemeralDeallocCounter:(int *)counter { _ephemeralDealloc = counter; }
- (void)setHasBuffer:(BOOL)flag { _hasBuf = flag; }
- (NSError *)streamError { return _err; }
- (id)propertyForKey:(NSString *)key
{
    if ([key isEqualToString:@"TestKey"])
    {
        return _prop;
    }
    if ([key isEqualToString:@"EphemeralKey"])
    {
        return [[[PropTracker alloc] initWithDeallocCounter:_ephemeralDealloc] autorelease];
    }
    return nil;
}
- (BOOL)getBuffer:(uint8_t **)buffer length:(NSUInteger *)len
{
    if (!_hasBuf)
    {
        // Deliberately leave *len untouched when returning NO.
        return NO;
    }
    *buffer = _buf;
    *len = _bufLen;
    return YES;
}
@end

@interface SubOutputStream : NSOutputStream
{
    NSError *_err;
    id _prop;
    int *_ephemeralDealloc;
}
- (void)setTestError:(NSError *)err;
- (void)setTestProperty:(id)prop;
- (void)setEphemeralDeallocCounter:(int *)counter;
@end

@implementation SubOutputStream
- (void)dealloc
{
    [_err release];
    [_prop release];
    [super dealloc];
}
- (void)setTestError:(NSError *)err
{
    if (_err != err)
    {
        [_err release];
        _err = [err retain];
    }
}
- (void)setTestProperty:(id)prop
{
    if (_prop != prop)
    {
        [_prop release];
        _prop = [prop retain];
    }
}
- (void)setEphemeralDeallocCounter:(int *)counter { _ephemeralDealloc = counter; }
- (NSError *)streamError { return _err; }
- (id)propertyForKey:(NSString *)key
{
    if ([key isEqualToString:@"TestKey"])
    {
        return _prop;
    }
    if ([key isEqualToString:@"EphemeralKey"])
    {
        return [[[PropTracker alloc] initWithDeallocCounter:_ephemeralDealloc] autorelease];
    }
    return nil;
}
@end

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

    int inPropDealloc = 0;
    int outPropDealloc = 0;
    int inEphDealloc = 0;
    int outEphDealloc = 0;

    NSError *inErr = [[NSError alloc] initWithDomain:@"TestInDomain" code:11 userInfo:nil];
    NSError *outErr = [[NSError alloc] initWithDomain:@"TestOutDomain" code:22 userInfo:nil];
    PropTracker *inProp = [[PropTracker alloc] initWithDeallocCounter:&inPropDealloc];
    PropTracker *outProp = [[PropTracker alloc] initWithDeallocCounter:&outPropDealloc];

    SubInputStream *inSub = [[SubInputStream alloc] init];
    SubOutputStream *outSub = [[SubOutputStream alloc] init];
    [inSub setEphemeralDeallocCounter:&inEphDealloc];
    [outSub setEphemeralDeallocCounter:&outEphDealloc];

    // 1. nil error and missing property return NULL without crashing.
    EXPECT(CFReadStreamCopyError((CFReadStreamRef)inSub) == NULL, "CFReadStreamCopyError(sub, nil) is NULL");
    EXPECT(CFWriteStreamCopyError((CFWriteStreamRef)outSub) == NULL, "CFWriteStreamCopyError(sub, nil) is NULL");
    EXPECT(CFReadStreamCopyProperty((CFReadStreamRef)inSub, CFSTR("Missing")) == NULL, "CFReadStreamCopyProperty(sub, missing) is NULL");
    EXPECT(CFWriteStreamCopyProperty((CFWriteStreamRef)outSub, CFSTR("Missing")) == NULL, "CFWriteStreamCopyProperty(sub, missing) is NULL");

    [inSub setTestError:inErr];
    [inSub setTestProperty:inProp];
    [outSub setTestError:outErr];
    [outSub setTestProperty:outProp];
    // Drop our local strong refs so stream ivar is the sole owner (rc == 1).
    [inErr release];
    [outErr release];
    [inProp release];
    [outProp release];

    // 2. CFReadStreamCopyError / CFWriteStreamCopyError follow Copy Rule (+1).
    NSUInteger inErrRCBefore = [[inSub streamError] retainCount];
    CFErrorRef gotInErr = CFReadStreamCopyError((CFReadStreamRef)inSub);
    EXPECT(gotInErr == (CFErrorRef)[inSub streamError], "CFReadStreamCopyError returns subclass error");
    if (gotInErr != NULL)
    {
        EXPECT([(id)gotInErr retainCount] == inErrRCBefore + 1, "CFReadStreamCopyError retains (+1)");
        CFRelease(gotInErr);
    }
    EXPECT([[inSub streamError] retainCount] == inErrRCBefore, "CFRelease balances CFReadStreamCopyError");

    NSUInteger outErrRCBefore = [[outSub streamError] retainCount];
    CFErrorRef gotOutErr = CFWriteStreamCopyError((CFWriteStreamRef)outSub);
    EXPECT(gotOutErr == (CFErrorRef)[outSub streamError], "CFWriteStreamCopyError dispatches and returns subclass error");
    if (gotOutErr != NULL)
    {
        EXPECT([(id)gotOutErr retainCount] == outErrRCBefore + 1, "CFWriteStreamCopyError retains (+1)");
        CFRelease(gotOutErr);
    }
    EXPECT([[outSub streamError] retainCount] == outErrRCBefore, "CFRelease balances CFWriteStreamCopyError");

    // 3. CFReadStreamCopyProperty / CFWriteStreamCopyProperty follow Copy Rule (+1).
    NSUInteger inPropRCBefore = [[inSub propertyForKey:@"TestKey"] retainCount];
    CFTypeRef gotInProp = CFReadStreamCopyProperty((CFReadStreamRef)inSub, CFSTR("TestKey"));
    EXPECT(gotInProp == (CFTypeRef)[inSub propertyForKey:@"TestKey"], "CFReadStreamCopyProperty returns subclass property");
    if (gotInProp != NULL)
    {
        EXPECT([(id)gotInProp retainCount] == inPropRCBefore + 1, "CFReadStreamCopyProperty retains (+1)");
        CFRelease(gotInProp);
    }
    EXPECT(inPropDealloc == 0 && [[inSub propertyForKey:@"TestKey"] retainCount] == inPropRCBefore,
        "CFRelease balances CFReadStreamCopyProperty without UAF");

    NSUInteger outPropRCBefore = [[outSub propertyForKey:@"TestKey"] retainCount];
    CFTypeRef gotOutProp = CFWriteStreamCopyProperty((CFWriteStreamRef)outSub, CFSTR("TestKey"));
    EXPECT(gotOutProp == (CFTypeRef)[outSub propertyForKey:@"TestKey"], "CFWriteStreamCopyProperty returns subclass property");
    if (gotOutProp != NULL)
    {
        EXPECT([(id)gotOutProp retainCount] == outPropRCBefore + 1, "CFWriteStreamCopyProperty retains (+1)");
        CFRelease(gotOutProp);
    }
    EXPECT(outPropDealloc == 0 && [[outSub propertyForKey:@"TestKey"] retainCount] == outPropRCBefore,
        "CFRelease balances CFWriteStreamCopyProperty without UAF");

    // 4. Autoreleased subclass property survives pool drain until CFRelease (Copy Rule without retainCount).
    NSAutoreleasePool *inner = [[NSAutoreleasePool alloc] init];
    CFTypeRef ephIn = CFReadStreamCopyProperty((CFReadStreamRef)inSub, CFSTR("EphemeralKey"));
    CFTypeRef ephOut = CFWriteStreamCopyProperty((CFWriteStreamRef)outSub, CFSTR("EphemeralKey"));
    [inner drain];
    EXPECT(ephIn != NULL && inEphDealloc == 0, "CFReadStreamCopyProperty(+1) survives autorelease pool drain");
    EXPECT(ephOut != NULL && outEphDealloc == 0, "CFWriteStreamCopyProperty(+1) survives autorelease pool drain");
    if (ephIn != NULL)
    {
        CFRelease(ephIn);
    }
    if (ephOut != NULL)
    {
        CFRelease(ephOut);
    }
    EXPECT(inEphDealloc == 1 && outEphDealloc == 1, "ephemeral properties deallocate on CFRelease");

    // 5. CFReadStreamGetBuffer on ObjC subclass (and Darling defensive NULL/NO-zeroing guards).
    CFIndex nbytes = 999;
    const UInt8 *p = CFReadStreamGetBuffer((CFReadStreamRef)inSub, 0, &nbytes);
    EXPECT(p != NULL && nbytes == 5 && memcmp(p, "hello", 5) == 0, "CFReadStreamGetBuffer(sub, YES) returns buffer and length");
#if defined(__DARLING__) || defined(DARLING)
    p = CFReadStreamGetBuffer((CFReadStreamRef)inSub, 0, NULL);
    EXPECT(p != NULL && memcmp(p, "hello", 5) == 0, "CFReadStreamGetBuffer(sub, YES, NULL len) succeeds");
#endif

    [inSub setHasBuffer:NO];
    nbytes = 999;
    p = CFReadStreamGetBuffer((CFReadStreamRef)inSub, 0, &nbytes);
    EXPECT(p == NULL, "CFReadStreamGetBuffer(sub, NO) returns NULL");
#if defined(__DARLING__) || defined(DARLING)
    EXPECT(nbytes == 0, "CFReadStreamGetBuffer(sub, NO) zeros numBytesRead");
    p = CFReadStreamGetBuffer((CFReadStreamRef)inSub, 0, NULL);
    EXPECT(p == NULL, "CFReadStreamGetBuffer(sub, NO, NULL len) returns NULL safely");

    // 6. CFReadStreamGetBuffer with NULL numBytesRead on native CFReadStream (unopened and open).
    const UInt8 raw[] = "xyz";
    CFReadStreamRef cfIn = CFReadStreamCreateWithBytesNoCopy(kCFAllocatorDefault, raw, 3, kCFAllocatorNull);
    EXPECT(CFReadStreamGetBuffer(cfIn, 0, NULL) == NULL, "CFReadStreamGetBuffer(CF unopened, NULL len) returns NULL");
    EXPECT(CFReadStreamOpen(cfIn), "CFReadStreamOpen succeeds");
    p = CFReadStreamGetBuffer(cfIn, 3, NULL);
    EXPECT(p == NULL || memcmp(p, "xyz", 3) == 0, "CFReadStreamGetBuffer(CF open, NULL len) does not crash");
    CFReadStreamClose(cfIn);
    CFRelease(cfIn);
#else
    const UInt8 raw[] = "xyz";
#endif

    // 7. Native CFWriteStream CopyError / CopyProperty still work cleanly.
    CFWriteStreamRef cfOut = CFWriteStreamCreateWithAllocatedBuffers(kCFAllocatorDefault, kCFAllocatorDefault);
    EXPECT(CFWriteStreamCopyError(cfOut) == NULL, "CFWriteStreamCopyError(CF no error) is NULL");
    EXPECT(CFWriteStreamOpen(cfOut), "CFWriteStreamOpen succeeds");
    EXPECT(CFWriteStreamWrite(cfOut, raw, 3) == 3, "CFWriteStreamWrite writes 3 bytes");
    CFDataRef written = (CFDataRef)CFWriteStreamCopyProperty(cfOut, kCFStreamPropertyDataWritten);
    EXPECT(written != NULL && CFDataGetLength(written) == 3, "CFWriteStreamCopyProperty(CF) returns written data");
    if (written != NULL)
    {
        CFRelease(written);
    }
    CFWriteStreamClose(cfOut);
    CFRelease(cfOut);

    [inSub release];
    [outSub release];
    EXPECT(inPropDealloc == 1 && outPropDealloc == 1, "tracked properties deallocate exactly once on stream release");

    [pool drain];
    if (failures == 0)
    {
        puts("ALL PASSED");
        return 0;
    }
    printf("FAILED (%d)\n", failures);
    return 1;
}
