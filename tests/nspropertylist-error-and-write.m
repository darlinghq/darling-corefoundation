// Copyright (C) 2026 Darling Team
//
// Regression test for NSPropertyListSerialization / CFPropertyList error
// ownership (autoreleased NSError out-params, no CFErrorRef leak), invalid-write
// error reporting (3852 / kCFPropertyListWriteInvalidError), NULL stream guards,
// and dataFromPropertyList: returning nil on write failure.
// No ARC; ppc-GCC compatible.
#import <CoreFoundation/CoreFoundation.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures = 0;

static void expect(const char *name, BOOL ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) {
        failures++;
    }
}

static BOOL checkAutoreleasedError(NSError *err, NSAutoreleasePool *pool, NSInteger expectedCode)
{
    if (err == nil) {
        [pool drain];
        return NO;
    }
    NSInteger code = [err code];
    BOOL domainOK = [[err domain] isEqualToString:NSCocoaErrorDomain];
    NSUInteger rcBefore = [err retainCount];
    [err retain];
    [pool drain];
    NSUInteger rcAfter = [err retainCount];
    [err release];
    return domainOK && code == expectedCode && rcBefore == 1 && rcAfter == 1;
}

static void testWriteInvalidErrorsAndAutorelease(void)
{
    NSObject *nonPlist = [[[NSObject alloc] init] autorelease];
    NSDictionary *invalidDict = [NSDictionary dictionaryWithObject:nonPlist forKey:@"bad"];
    NSDictionary *validDict = [NSDictionary dictionaryWithObject:@"v" forKey:@"k"];

    // 1. dataWithPropertyList: with invalid object
    NSAutoreleasePool *p1 = [[NSAutoreleasePool alloc] init];
    NSError *err1 = nil;
    NSData *d1 = [NSPropertyListSerialization dataWithPropertyList:invalidDict
                                                            format:NSPropertyListXMLFormat_v1_0
                                                           options:0
                                                             error:&err1];
    expect("dataWithPropertyList: invalid object returns nil with autoreleased 3852 error",
           d1 == nil && checkAutoreleasedError(err1, p1, 3852));

    // 2. dataWithPropertyList: with unsupported OpenStep format
    NSAutoreleasePool *p2 = [[NSAutoreleasePool alloc] init];
    NSError *err2 = nil;
    NSData *d2 = [NSPropertyListSerialization dataWithPropertyList:validDict
                                                            format:NSPropertyListOpenStepFormat
                                                           options:0
                                                             error:&err2];
    expect("dataWithPropertyList: OpenStep format returns nil with autoreleased 3852 error",
           d2 == nil && checkAutoreleasedError(err2, p2, 3852));

    // 2b. dataWithPropertyList: unknown format, nil plist, and error:NULL on failure
    NSAutoreleasePool *p2b = [[NSAutoreleasePool alloc] init];
    NSError *err2b = nil;
    NSData *d2b = [NSPropertyListSerialization dataWithPropertyList:validDict
                                                             format:(NSPropertyListFormat)999
                                                            options:0
                                                              error:&err2b];
    expect("dataWithPropertyList: unknown format returns nil with autoreleased 3852 error",
           d2b == nil && checkAutoreleasedError(err2b, p2b, 3852));

    NSAutoreleasePool *p2c = [[NSAutoreleasePool alloc] init];
    NSError *err2c = nil;
    NSData *d2c = [NSPropertyListSerialization dataWithPropertyList:nil
                                                             format:NSPropertyListXMLFormat_v1_0
                                                            options:0
                                                              error:&err2c];
    expect("dataWithPropertyList: nil plist returns nil with autoreleased 3852 error",
           d2c == nil && checkAutoreleasedError(err2c, p2c, 3852));

    NSData *dNullErr = [NSPropertyListSerialization dataWithPropertyList:invalidDict
                                                                  format:NSPropertyListXMLFormat_v1_0
                                                                 options:0
                                                                   error:NULL];
    expect("dataWithPropertyList: invalid object with error:NULL returns nil cleanly",
           dNullErr == nil);

    // 3. writePropertyList:toStream: with invalid object
    NSOutputStream *os = [NSOutputStream outputStreamToMemory];
    [os open];
    NSAutoreleasePool *p3 = [[NSAutoreleasePool alloc] init];
    NSError *err3 = nil;
    NSInteger w3 = [NSPropertyListSerialization writePropertyList:invalidDict
                                                         toStream:os
                                                           format:NSPropertyListBinaryFormat_v1_0
                                                          options:0
                                                            error:&err3];
    expect("writePropertyList: invalid object returns 0 with autoreleased 3852 error",
           w3 == 0 && checkAutoreleasedError(err3, p3, 3852));

    NSAutoreleasePool *p3b = [[NSAutoreleasePool alloc] init];
    NSError *err3b = nil;
    NSInteger w3b = [NSPropertyListSerialization writePropertyList:validDict
                                                          toStream:os
                                                            format:NSPropertyListOpenStepFormat
                                                           options:0
                                                             error:&err3b];
    expect("writePropertyList: OpenStep format returns 0 with autoreleased 3852 error",
           w3b == 0 && checkAutoreleasedError(err3b, p3b, 3852));

    NSAutoreleasePool *p3c = [[NSAutoreleasePool alloc] init];
    NSError *err3c = nil;
    NSInteger w3c = [NSPropertyListSerialization writePropertyList:validDict
                                                          toStream:os
                                                            format:(NSPropertyListFormat)999
                                                           options:0
                                                             error:&err3c];
    expect("writePropertyList: unknown format returns 0 with autoreleased 3852 error",
           w3c == 0 && checkAutoreleasedError(err3c, p3c, 3852));
    [os close];

    // 4. writePropertyList:toStream: with nil stream
    NSAutoreleasePool *p4 = [[NSAutoreleasePool alloc] init];
    NSError *err4 = nil;
    NSInteger w4 = [NSPropertyListSerialization writePropertyList:validDict
                                                         toStream:nil
                                                           format:NSPropertyListXMLFormat_v1_0
                                                          options:0
                                                            error:&err4];
    expect("writePropertyList: nil stream returns 0 with autoreleased 3851 error",
           w4 == 0 && checkAutoreleasedError(err4, p4, kCFPropertyListWriteStreamError));

    // 5. writePropertyList:toStream: with unopened XML stream (underlyingError == NULL)
    NSOutputStream *closedOs = [NSOutputStream outputStreamToMemory];
    NSAutoreleasePool *p5 = [[NSAutoreleasePool alloc] init];
    NSError *err5 = nil;
    NSInteger w5 = [NSPropertyListSerialization writePropertyList:validDict
                                                         toStream:closedOs
                                                           format:NSPropertyListXMLFormat_v1_0
                                                          options:0
                                                            error:&err5];
    expect("writePropertyList: unopened XML stream returns 0 with autoreleased 3851 error",
           w5 == 0 && checkAutoreleasedError(err5, p5, kCFPropertyListWriteStreamError));

    NSOutputStream *closedBinOs = [NSOutputStream outputStreamToMemory];
    NSAutoreleasePool *p6 = [[NSAutoreleasePool alloc] init];
    NSError *err6 = nil;
    NSInteger w6 = [NSPropertyListSerialization writePropertyList:validDict
                                                         toStream:closedBinOs
                                                           format:NSPropertyListBinaryFormat_v1_0
                                                          options:0
                                                            error:&err6];
    expect("writePropertyList: unopened binary stream returns 0 with autoreleased 3851 error",
           w6 == 0 && checkAutoreleasedError(err6, p6, kCFPropertyListWriteStreamError));
}

static void testReadErrorsAndAutorelease(void)
{
    const char badBytes[] = "{ unclosed = ;";
    NSData *corrupt = [NSData dataWithBytes:badBytes length:sizeof(badBytes) - 1];

    // 1. propertyListWithData: corrupt data
    NSAutoreleasePool *p1 = [[NSAutoreleasePool alloc] init];
    NSError *err1 = nil;
    id r1 = [NSPropertyListSerialization propertyListWithData:corrupt
                                                      options:NSPropertyListImmutable
                                                       format:NULL
                                                        error:&err1];
    expect("propertyListWithData: corrupt data returns nil with autoreleased 3840 error",
           r1 == nil && checkAutoreleasedError(err1, p1, kCFPropertyListReadCorruptError));

    // 2. propertyListWithData: nil data
    NSAutoreleasePool *p2 = [[NSAutoreleasePool alloc] init];
    NSError *err2 = nil;
    id r2 = [NSPropertyListSerialization propertyListWithData:nil
                                                      options:NSPropertyListImmutable
                                                       format:NULL
                                                        error:&err2];
    expect("propertyListWithData: nil data returns nil with autoreleased 3840 error",
           r2 == nil && checkAutoreleasedError(err2, p2, kCFPropertyListReadCorruptError));

    // 3. propertyListWithStream: unopened stream
    NSInputStream *unopened = [NSInputStream inputStreamWithData:corrupt];
    NSAutoreleasePool *p3 = [[NSAutoreleasePool alloc] init];
    NSError *err3 = nil;
    id r3 = [NSPropertyListSerialization propertyListWithStream:unopened
                                                        options:NSPropertyListImmutable
                                                         format:NULL
                                                          error:&err3];
    expect("propertyListWithStream: unopened stream returns nil with autoreleased 3842 error",
           r3 == nil && checkAutoreleasedError(err3, p3, kCFPropertyListReadStreamError));

    // 4. propertyListWithStream: nil stream
    NSAutoreleasePool *p4 = [[NSAutoreleasePool alloc] init];
    NSError *err4 = nil;
    id r4 = [NSPropertyListSerialization propertyListWithStream:nil
                                                        options:NSPropertyListImmutable
                                                         format:NULL
                                                          error:&err4];
    expect("propertyListWithStream: nil stream returns nil with autoreleased 3842 error",
           r4 == nil && checkAutoreleasedError(err4, p4, kCFPropertyListReadStreamError));
}

static void testLegacyAndSuccessPaths(void)
{
    NSObject *nonPlist = [[[NSObject alloc] init] autorelease];
    NSDictionary *invalidDict = [NSDictionary dictionaryWithObject:nonPlist forKey:@"bad"];
    NSDictionary *validDict = [NSDictionary dictionaryWithObject:@"value" forKey:@"key"];

    // dataFromPropertyList: must return nil (not empty NSData) on invalid plist or OpenStep format
    NSString *errDesc = nil;
    NSData *badData = [NSPropertyListSerialization dataFromPropertyList:invalidDict
                                                                 format:NSPropertyListXMLFormat_v1_0
                                                       errorDescription:&errDesc];
    expect("dataFromPropertyList: invalid plist returns nil and sets errorDescription",
           badData == nil && errDesc != nil);
    [errDesc release];

    errDesc = nil;
    NSData *openStepData = [NSPropertyListSerialization dataFromPropertyList:validDict
                                                                      format:NSPropertyListOpenStepFormat
                                                            errorDescription:&errDesc];
    expect("dataFromPropertyList: OpenStep format returns nil and sets errorDescription",
           openStepData == nil && errDesc != nil);
    [errDesc release];

    // Valid round-trips leave error sentinel untouched
    NSError *sentinel = [NSError errorWithDomain:@"TestSentinel" code:1 userInfo:nil];
    NSError *err = sentinel;
    NSData *xml = [NSPropertyListSerialization dataWithPropertyList:validDict
                                                             format:NSPropertyListXMLFormat_v1_0
                                                            options:0
                                                              error:&err];
    NSPropertyListFormat fmt = 0;
    id decoded = [NSPropertyListSerialization propertyListWithData:xml
                                                           options:NSPropertyListImmutable
                                                            format:&fmt
                                                             error:&err];
    expect("valid XML round-trip succeeds and leaves error pointer untouched",
           xml != nil && err == sentinel && fmt == NSPropertyListXMLFormat_v1_0 &&
           [decoded isEqual:validDict]);

    NSData *legacyBin = [NSPropertyListSerialization dataFromPropertyList:validDict
                                                                   format:NSPropertyListBinaryFormat_v1_0
                                                         errorDescription:NULL];
    NSString *readErrDesc = @"stale";
    NSPropertyListFormat fmt2 = 0;
    id legacyDecoded = [NSPropertyListSerialization propertyListFromData:legacyBin
                                                        mutabilityOption:NSPropertyListImmutable
                                                                  format:&fmt2
                                                        errorDescription:&readErrDesc];
    expect("legacy dataFromPropertyList:/propertyListFromData: clears errorDescription on success",
           legacyBin != nil && readErrDesc == nil && fmt2 == NSPropertyListBinaryFormat_v1_0 &&
           [legacyDecoded isEqual:validDict]);

    NSAutoreleasePool *pLegacy = [[NSAutoreleasePool alloc] init];
    NSString *corruptDesc = nil;
    const char badLegacy[] = "{ unclosed = ;";
    id corruptDecoded = [NSPropertyListSerialization propertyListFromData:[NSData dataWithBytes:badLegacy length:sizeof(badLegacy) - 1]
                                                         mutabilityOption:NSPropertyListImmutable
                                                                   format:NULL
                                                         errorDescription:&corruptDesc];
    NSUInteger rcBefore = [corruptDesc retainCount];
    [pLegacy drain];
    NSUInteger rcAfter = [corruptDesc retainCount];
    expect("legacy propertyListFromData: returns nil and +1 owned errorDescription",
           corruptDecoded == nil && corruptDesc != nil && rcBefore >= 1 && rcAfter == rcBefore);
    [corruptDesc release];
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    testWriteInvalidErrorsAndAutorelease();
    testReadErrorsAndAutorelease();
    testLegacyAndSuccessPaths();
    [pool drain];
    printf("%s\n", failures ? "FAILED" : "ALL PASSED");
    return failures != 0;
}
