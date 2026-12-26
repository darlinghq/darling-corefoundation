// SPDX-License-Identifier: GPL-3.0-or-later
// Darling guest regression test for NSNumber, __NSCFBoolean, and CFNumberCompare bugs.
#import <Foundation/Foundation.h>
#import <CoreFoundation/CoreFoundation.h>
#import <objc/runtime.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

@interface NSNumber (PrivateTest)
- (Boolean)_getValue:(void *)value forType:(CFNumberType)type;
- (NSComparisonResult)_reverseCompare:(id)other;
@end

int main(void)
{
    @autoreleasepool
    {
        // __NSCFNumber -boolValue: fractional floats, -0.0, huge floats, Inf, NaN, ULLONG_MAX, SInt128.
        CHECK([@(0.5) boolValue] == YES);
        CHECK([@(-0.1) boolValue] == YES);
        CHECK([@(0.0) boolValue] == NO);
        CHECK([@(-0.0) boolValue] == NO);
        CHECK([@(1e30) boolValue] == YES);
        CHECK([@((double)INFINITY) boolValue] == YES);
        CHECK([@((double)-INFINITY) boolValue] == YES);
        CHECK([@((double)NAN) boolValue] == YES);
        CHECK([@(ULLONG_MAX) boolValue] == YES);
        CHECK([@(0ULL) boolValue] == NO);
        struct { int64_t high; uint64_t low; } s128 = {1, 0};
        CFNumberRef nHighOnly = CFNumberCreate(kCFAllocatorDefault, (CFNumberType)17, &s128);
        CHECK(nHighOnly != NULL && [(NSNumber *)nHighOnly boolValue] == YES);
        if (nHighOnly) CFRelease(nHighOnly);
        s128.high = -1; s128.low = 0;
        CFNumberRef nNegHighOnly = CFNumberCreate(kCFAllocatorDefault, (CFNumberType)17, &s128);
        CHECK(nNegHighOnly != NULL && [(NSNumber *)nNegHighOnly boolValue] == YES);
        if (nNegHighOnly) CFRelease(nNegHighOnly);

        // isEqual: / isEqualToNumber:nil return NO; compare:nil and _reverseCompare:nil throw.
        CHECK([@1 isEqual:nil] == NO);
        CHECK([@1 isEqual:@"1"] == NO);
        CHECK([@YES isEqual:nil] == NO);
        CHECK([@YES isEqual:@"1"] == NO);
        CHECK([@1 isEqualToNumber:nil] == NO);
        CHECK([@0 isEqualToNumber:nil] == NO);
        CHECK([@YES isEqualToNumber:nil] == NO);
        CHECK([@NO isEqualToNumber:nil] == NO);

        id nilTargets[] = {@1, @0, @YES, @NO};
        for (size_t i = 0; i < 4; i++) {
            BOOL threw = NO;
            @try {
                (void)[nilTargets[i] compare:nil];
            } @catch (NSException *e) {
                threw = [e.name isEqualToString:NSInvalidArgumentException];
            }
            CHECK(threw);

            threw = NO;
            @try {
                (void)[nilTargets[i] _reverseCompare:nil];
            } @catch (NSException *e) {
                threw = [e.name isEqualToString:NSInvalidArgumentException];
            }
            CHECK(threw);
        }

        // Boolean vs NaN and 128-bit/negative integers.
        NSNumber *nanNum = @(NAN);
        CHECK([@NO isEqualToNumber:nanNum] == NO);
        CHECK([@YES isEqualToNumber:nanNum] == NO);
        CHECK([@NO compare:nanNum] == NSOrderedDescending);
        CHECK([@YES compare:nanNum] == NSOrderedDescending);
        CHECK([@NO _reverseCompare:nanNum] == NSOrderedAscending);
        CHECK([@YES _reverseCompare:nanNum] == NSOrderedAscending);
        CHECK([@NO compare:@(ULLONG_MAX)] == NSOrderedAscending);
        CHECK([@YES compare:@(ULLONG_MAX)] == NSOrderedAscending);
        CHECK([@NO compare:@(INT64_MIN)] == NSOrderedDescending);
        CHECK([@YES compare:@((1ULL << 53) + 1)] == NSOrderedAscending);
        CHECK([@YES unsignedLongLongValue] == 1ULL);
        CHECK([@NO unsignedLongLongValue] == 0ULL);

        // CFNumberCompare NaN and negative fractional doubles vs integers.
        CFNumberRef nNeg = (CFNumberRef)@(-1);
        CFNumberRef nZero = (CFNumberRef)@0;
        CFNumberRef nPos = (CFNumberRef)@1;
        CHECK(CFNumberCompare(kCFNumberNaN, nNeg, NULL) == kCFCompareGreaterThan);
        CHECK(CFNumberCompare(nNeg, kCFNumberNaN, NULL) == kCFCompareLessThan);
        CHECK(CFNumberCompare(kCFNumberNaN, nZero, NULL) == kCFCompareLessThan);
        CHECK(CFNumberCompare(nZero, kCFNumberNaN, NULL) == kCFCompareGreaterThan);
        CHECK(CFNumberCompare(kCFNumberNaN, nPos, NULL) == kCFCompareLessThan);
        CHECK(CFNumberCompare(nPos, kCFNumberNaN, NULL) == kCFCompareGreaterThan);
        CHECK(CFNumberCompare(kCFNumberNaN, kCFNumberNaN, NULL) == kCFCompareEqualTo);
        CHECK(CFNumberCompare((CFNumberRef)@(-0.1), nNeg, NULL) == kCFCompareGreaterThan);
        CHECK(CFNumberCompare((CFNumberRef)@(-0.1), nZero, NULL) == kCFCompareLessThan);
        CHECK(CFNumberCompare((CFNumberRef)@(-0.5), nNeg, NULL) == kCFCompareGreaterThan);
        CHECK(CFNumberCompare((CFNumberRef)@(-0.5), nZero, NULL) == kCFCompareLessThan);
        CHECK(CFNumberCompare((CFNumberRef)@(-1.0), nNeg, NULL) == kCFCompareEqualTo);
        CHECK(CFNumberCompare((CFNumberRef)@(-1.5), nNeg, NULL) == kCFCompareLessThan);
        struct { int64_t high; uint64_t low; } nan128 = {-1, 1};
        (void)CFNumberGetValue(kCFNumberNaN, (CFNumberType)17, &nan128);
        CHECK(nan128.high == 0 && nan128.low == 0);

        // __NSCFBoolean -_getValue:forType: float32/float64/int32/long/CFIndex/NSInteger sizing.
        struct {
            float f;
            uint32_t guard;
        } fbuf = { -1.0f, 0xCAFEBABEU };
        CHECK([@YES _getValue:&fbuf.f forType:kCFNumberFloat32Type]);
        CHECK(fbuf.f == 1.0f && fbuf.guard == 0xCAFEBABEU);
        fbuf.f = -1.0f;
        CHECK([@NO _getValue:&fbuf.f forType:kCFNumberFloatType]);
        CHECK(fbuf.f == 0.0f && fbuf.guard == 0xCAFEBABEU);

        struct {
            int32_t i;
            uint32_t guard;
        } ibuf = { -1, 0xCAFEBABEU };
        CHECK([@YES _getValue:&ibuf.i forType:kCFNumberSInt32Type]);
        CHECK(ibuf.i == 1 && ibuf.guard == 0xCAFEBABEU);

        long lval = 0;
        memset(&lval, 0xA5, sizeof(lval));
        CHECK([@YES _getValue:&lval forType:kCFNumberLongType]);
        CHECK(lval == 1L);
        memset(&lval, 0xA5, sizeof(lval));
        CHECK([@NO _getValue:&lval forType:kCFNumberLongType]);
        CHECK(lval == 0L);

        CFIndex cfIdx = 0;
        memset(&cfIdx, 0xA5, sizeof(cfIdx));
        CHECK([@YES _getValue:&cfIdx forType:kCFNumberCFIndexType] && cfIdx == 1);
        NSInteger nsIdx = 0;
        memset(&nsIdx, 0xA5, sizeof(nsIdx));
        CHECK([@YES _getValue:&nsIdx forType:kCFNumberNSIntegerType] && nsIdx == 1);
        CHECK([@YES _getValue:&nan128 forType:(CFNumberType)17] == NO);

        // charValue / unsignedCharValue sanity.
        CHECK([@((char)-1) charValue] == (char)-1);
        CHECK([@((char)-128) charValue] == (char)-128);
        CHECK([@((char)127) charValue] == (char)127);
        CHECK([@((unsigned char)200) unsignedCharValue] == 200);

        // __NSCFBoolean integerValue / unsignedIntegerValue runtime return type encodings.
        Method mInt = class_getInstanceMethod([@YES class], @selector(integerValue));
        Method mUInt = class_getInstanceMethod([@YES class], @selector(unsignedIntegerValue));
        CHECK(mInt != NULL && mUInt != NULL);
        char retInt[16] = {0}, retUInt[16] = {0};
        if (mInt) method_getReturnType(mInt, retInt, sizeof(retInt));
        if (mUInt) method_getReturnType(mUInt, retUInt, sizeof(retUInt));
        CHECK(strcmp(retInt, @encode(NSInteger)) == 0);
        CHECK(strcmp(retUInt, @encode(NSUInteger)) == 0);

        // Canonicalized CGFloat CFNumber objCType matches @encode(CGFloat).
        CGFloat cg = 2.5;
        CFNumberRef cfCg = CFNumberCreate(kCFAllocatorDefault, kCFNumberCGFloatType, &cg);
        CHECK(cfCg != NULL);
        if (cfCg) {
            CHECK(strcmp([(NSNumber *)cfCg objCType], @encode(CGFloat)) == 0);
            CFRelease(cfCg);
        }
    }
    if (failures != 0) {
        printf("%d failures\n", failures);
        return 1;
    }
    printf("PASS: NSNumber, __NSCFBoolean, and CFNumberCompare regressions\n");
    return 0;
}
