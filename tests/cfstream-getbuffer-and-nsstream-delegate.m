// Copyright (C) 2026 Darling Team
//
// Regression test for CFReadStreamGetBuffer (dataGetBuffer remaining bytes &
// maxBytesToRead == 0), CFReadStreamCreateWithData(NULL), NSInputStream
// -getBuffer:length:, __NSCFOutputStream -_scheduleInCFRunLoop:forMode:,
// NSStream default/nil/optional delegate handling, and nil-mode/nil-path guards.
// No ARC; ppc-GCC compatible.
#import <CoreFoundation/CoreFoundation.h>
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <string.h>

extern CFReadStreamRef CFReadStreamCreateWithData(CFAllocatorRef alloc, CFDataRef data);

@interface NSOutputStream (PrivateScheduleTest)
- (void)_scheduleInCFRunLoop:(CFRunLoopRef)runLoop forMode:(CFStringRef)mode;
@end

static int failures = 0;

static void expect(const char *name, BOOL ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) {
        failures++;
    }
}

@interface RecordingStreamDelegate : NSObject <NSStreamDelegate> {
    NSUInteger _eventMask;
    NSUInteger _eventCount;
}
- (NSUInteger)eventMask;
- (NSUInteger)eventCount;
- (void)reset;
@end

@implementation RecordingStreamDelegate
- (NSUInteger)eventMask { return _eventMask; }
- (NSUInteger)eventCount { return _eventCount; }
- (void)reset { _eventMask = 0; _eventCount = 0; }
- (void)stream:(NSStream *)aStream handleEvent:(NSStreamEvent)eventCode
{
    (void)aStream;
    _eventMask |= (NSUInteger)eventCode;
    _eventCount++;
}
@end

@interface EmptyStreamDelegate : NSObject <NSStreamDelegate>
@end

@implementation EmptyStreamDelegate
@end

static void pumpRunLoopBriefly(void)
{
    for (int i = 0; i < 4; i++) {
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.01, false);
    }
}

static void testDataStreamGetBuffer(void)
{
    const char payload[] = "0123456789";
    NSData *data = [NSData dataWithBytes:payload length:10];

    NSInputStream *s1 = [NSInputStream inputStreamWithData:data];
    [s1 open];
    uint8_t *buf = NULL;
    NSUInteger len = 0;
    BOOL ok = [s1 getBuffer:&buf length:&len];
    expect("NSInputStream -getBuffer:length: returns full 10-byte buffer on fresh stream",
           ok && buf != NULL && len == 10 && memcmp(buf, payload, 10) == 0 &&
           [s1 streamStatus] == NSStreamStatusAtEnd);
    [s1 close];

    NSInputStream *s2 = [NSInputStream inputStreamWithData:data];
    [s2 open];
    CFIndex n1 = -1;
    const UInt8 *p1 = CFReadStreamGetBuffer((CFReadStreamRef)s2, 4, &n1);
    BOOL part1 = (p1 != NULL && n1 == 4 && memcmp(p1, "0123", 4) == 0 &&
                  [s2 streamStatus] == NSStreamStatusOpen);
    CFIndex n2 = -1;
    const UInt8 *p2 = CFReadStreamGetBuffer((CFReadStreamRef)s2, 10, &n2);
    BOOL part2 = (p2 != NULL && n2 == 6 && memcmp(p2, "456789", 6) == 0 &&
                  [s2 streamStatus] == NSStreamStatusAtEnd);
    expect("CFReadStreamGetBuffer returns chunk then exact remaining bytes without over-read",
           part1 && part2);
    [s2 close];

    NSInputStream *s3 = [NSInputStream inputStreamWithData:data];
    [s3 open];
    uint8_t tmp[8];
    NSInteger r = [s3 read:tmp maxLength:8];
    buf = NULL;
    len = 999;
    ok = [s3 getBuffer:&buf length:&len];
    expect("NSInputStream -getBuffer:length: after partial read returns only remaining 2 bytes",
           r == 8 && ok && buf != NULL && len == 2 && memcmp(buf, "89", 2) == 0);
    [s3 close];

    NSInputStream *sEmpty = [NSInputStream inputStreamWithData:[NSData data]];
    [sEmpty open];
    buf = (uint8_t *)0x1;
    len = 99;
    ok = [sEmpty getBuffer:&buf length:&len];
    expect("NSInputStream -getBuffer:length: on empty data returns NO with NULL/0",
           !ok && buf == NULL && len == 0);
    [sEmpty close];

    // Unopened stream: -getBuffer:length: must return NO with NULL/0 (not (NSUInteger)-1)
    NSInputStream *sUnopened = [NSInputStream inputStreamWithData:data];
    buf = (uint8_t *)0x1;
    len = 99;
    ok = [sUnopened getBuffer:&buf length:&len];
    expect("NSInputStream -getBuffer:length: on unopened stream returns NO with NULL/0",
           !ok && buf == NULL && len == 0);

    // Non-NULL pointer with 0 length via CFReadStreamCreateWithBytesNoCopy
    const UInt8 nonNullZero[1] = { 0 };
    CFReadStreamRef cfZero = CFReadStreamCreateWithBytesNoCopy(kCFAllocatorDefault, nonNullZero, 0, kCFAllocatorNull);
    CFReadStreamOpen(cfZero);
    CFIndex nZero = -1;
    const UInt8 *pZero = CFReadStreamGetBuffer(cfZero, 0, &nZero);
    expect("CFReadStreamGetBuffer on 0-length non-NULL buffer returns NULL/0/AtEnd",
           pZero == NULL && nZero == 0 && CFReadStreamGetStatus(cfZero) == kCFStreamStatusAtEnd);
    CFReadStreamClose(cfZero);
    CFRelease(cfZero);

    // Negative maxBytesToRead returns all remaining bytes rather than negative count
    NSInputStream *sNeg = [NSInputStream inputStreamWithData:data];
    [sNeg open];
    CFIndex nNeg = -99;
    const UInt8 *pNeg = CFReadStreamGetBuffer((CFReadStreamRef)sNeg, -1, &nNeg);
    expect("CFReadStreamGetBuffer with negative maxBytesToRead returns full buffer",
           pNeg != NULL && nNeg == 10 && memcmp(pNeg, payload, 10) == 0);
    [sNeg close];

    NSInputStream *sNullOut = [NSInputStream inputStreamWithData:data];
    [sNullOut open];
    ok = [sNullOut getBuffer:NULL length:NULL];
    expect("NSInputStream -getBuffer:NULL length:NULL does not crash", ok);
    [sNullOut close];
}

static void testOutputStreamPrivateSchedule(void)
{
    NSOutputStream *os = [NSOutputStream outputStreamToMemory];
    RecordingStreamDelegate *del = [[RecordingStreamDelegate alloc] init];
    [os setDelegate:del];
    [(id)os _scheduleInCFRunLoop:CFRunLoopGetCurrent() forMode:kCFRunLoopDefaultMode];
    [os open];
    pumpRunLoopBriefly();
    expect("__NSCFOutputStream -_scheduleInCFRunLoop:forMode: schedules and delivers events",
           ([del eventMask] & (NSStreamEventOpenCompleted | NSStreamEventHasSpaceAvailable)) != 0);
    [os removeFromRunLoop:[NSRunLoop currentRunLoop] forMode:NSDefaultRunLoopMode];
    [os close];
    [del release];
}

static void testDelegatesAndRunLoopGuards(void)
{
    NSData *data = [NSData dataWithBytes:"abc" length:3];
    NSInputStream *is = [NSInputStream inputStreamWithData:data];
    NSOutputStream *os = [NSOutputStream outputStreamToMemory];
    expect("NSInputStream default delegate is self", [is delegate] == (id)is);
    expect("NSOutputStream default delegate is self", [os delegate] == (id)os);

    RecordingStreamDelegate *rec = [[RecordingStreamDelegate alloc] init];
    [is setDelegate:rec];
    [os setDelegate:rec];
    expect("setDelegate: updates delegate on input and output streams",
           [is delegate] == rec && [os delegate] == rec);

    [is setDelegate:nil];
    [os setDelegate:nil];
    expect("setDelegate:nil restores self as delegate on input and output streams",
           [is delegate] == (id)is && [os delegate] == (id)os);

    // After setDelegate:nil, old delegate must not receive events
    [is scheduleInRunLoop:[NSRunLoop currentRunLoop] forMode:NSDefaultRunLoopMode];
    [os scheduleInRunLoop:[NSRunLoop currentRunLoop] forMode:NSDefaultRunLoopMode];
    [is open];
    [os open];
    pumpRunLoopBriefly();
    expect("setDelegate:nil stops event delivery to previous delegate", [rec eventCount] == 0);
    [is close];
    [os close];

    // Optional stream:handleEvent: delegate must not throw unrecognized selector
    EmptyStreamDelegate *emptyDel = [[EmptyStreamDelegate alloc] init];
    NSInputStream *is2 = [NSInputStream inputStreamWithData:data];
    NSOutputStream *os2 = [NSOutputStream outputStreamToMemory];
    volatile BOOL threw = NO;
    @try {
        [is2 setDelegate:emptyDel];
        [os2 setDelegate:emptyDel];
        [is2 scheduleInRunLoop:[NSRunLoop currentRunLoop] forMode:NSDefaultRunLoopMode];
        [os2 scheduleInRunLoop:[NSRunLoop currentRunLoop] forMode:NSDefaultRunLoopMode];
        [is2 open];
        [os2 open];
        pumpRunLoopBriefly();
    } @catch (NSException *ex) {
        threw = YES;
    }
    expect("delegate without optional stream:handleEvent: does not throw",
           !threw && [is2 delegate] == emptyDel && [os2 delegate] == emptyDel);
    [is2 close];
    [os2 close];
    [emptyDel release];

    // Legacy @"NSDefaultRunLoopMode" string and nil mode guard
    NSInputStream *is3 = [NSInputStream inputStreamWithData:data];
    [rec reset];
    [is3 setDelegate:rec];
    [is3 scheduleInRunLoop:[NSRunLoop currentRunLoop] forMode:nil];
    [is3 removeFromRunLoop:[NSRunLoop currentRunLoop] forMode:nil];
    [is3 scheduleInRunLoop:[NSRunLoop currentRunLoop] forMode:@"NSDefaultRunLoopMode"];
    [is3 open];
    pumpRunLoopBriefly();
    expect("scheduleInRunLoop handles nil mode safely and normalizes legacy NSDefaultRunLoopMode",
           ([rec eventMask] & (NSStreamEventOpenCompleted | NSStreamEventHasBytesAvailable)) != 0);
    [is3 removeFromRunLoop:[NSRunLoop currentRunLoop] forMode:@"NSDefaultRunLoopMode"];
    [is3 close];
    [rec release];
}

static void testNilCreators(void)
{
    volatile BOOL threw = NO;
    NSInputStream * volatile isPath = nil;
    NSOutputStream * volatile osPath = nil;
    @try {
        isPath = [NSInputStream inputStreamWithFileAtPath:nil];
        osPath = [NSOutputStream outputStreamToFileAtPath:nil append:NO];
    } @catch (NSException *ex) {
        threw = YES;
    }
    expect("inputStreamWithFileAtPath:nil and outputStreamToFileAtPath:nil return nil without throwing",
           !threw && isPath == nil && osPath == nil);

    CFReadStreamRef cfNull = CFReadStreamCreateWithData(kCFAllocatorDefault, NULL);
    NSInputStream *nsNull = [NSInputStream inputStreamWithData:nil];
    expect("CFReadStreamCreateWithData(NULL) and inputStreamWithData:nil return nil without crashing",
           cfNull == NULL && nsNull == nil);

    const UInt8 dummyByte = 1;
    CFReadStreamRef cfNullAlloc = CFReadStreamCreateWithBytesNoCopy(kCFAllocatorNull, &dummyByte, 1, kCFAllocatorNull);
    expect("CFReadStreamCreateWithBytesNoCopy with kCFAllocatorNull returns NULL cleanly",
           cfNullAlloc == NULL);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    testDataStreamGetBuffer();
    testOutputStreamPrivateSchedule();
    testDelegatesAndRunLoopGuards();
    testNilCreators();
    [pool drain];
    printf("%s\n", failures ? "FAILED" : "ALL PASSED");
    return failures != 0;
}
