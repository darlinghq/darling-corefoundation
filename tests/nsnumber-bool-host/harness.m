/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Host unit test harness for real NSNumber.m (__NSCFNumber & __NSCFBoolean). */
#import "mock.h"

@implementation NSObject
+ (id)alloc {
    __NSCFType *o = (__NSCFType *)class_createInstance(self, 0);
    o->_rc = 1;
    return o;
}
+ (Class)class { return self; }
- (id)init { return self; }
- (id)retain { _rc++; return self; }
- (oneway void)release { if (--_rc == 0) [self dealloc]; }
- (id)autorelease { return self; }
- (void)dealloc { object_dispose(self); }
- (BOOL)isNSNumber__ { return NO; }
- (void)doesNotRecognizeSelector:(SEL)cmd { (void)cmd; g_dead_msgs++; }
@end

@implementation NSString
- (const char *)UTF8String { return ""; }
- (BOOL)isEqualToString:(NSString *)other {
    return other && strcmp([self UTF8String], [other UTF8String]) == 0;
}
@end

@implementation MockConstString
- (id)retain { return self; }
- (oneway void)release {}
- (id)autorelease { return self; }
- (const char *)UTF8String { return c_string; }
- (BOOL)isEqual:(id)other {
    return other && strcmp(c_string, [(NSString *)other UTF8String]) == 0;
}
- (BOOL)isEqualToString:(NSString *)other {
    return other && strcmp(c_string, [other UTF8String]) == 0;
}
- (BOOL)isNSNumber__ { return NO; }
@end

@implementation NSLocale
@end

@implementation NSException
+ (NSException *)exceptionWithName:(NSString *)name reason:(NSString *)reason userInfo:(id)ui {
    (void)ui;
    NSException *e = [NSException alloc];
    e->_name = name;
    e->_reason = reason;
    return e;
}
- (NSString *)name { return _name; }
@end

@implementation __NSCFType
@end

@implementation NSNumber
- (char)charValue { return 0; }
- (short)shortValue { return 0; }
- (int)intValue { return 0; }
- (long)longValue { return 0; }
- (long long)longLongValue { return 0; }
- (unsigned long long)unsignedLongLongValue { return 0; }
- (float)floatValue { return 0.0f; }
- (double)doubleValue { return 0.0; }
- (BOOL)boolValue { return NO; }
- (NSComparisonResult)compare:(id)other { (void)other; return NSOrderedSame; }
- (NSComparisonResult)_reverseCompare:(id)other { (void)other; return NSOrderedSame; }
- (CFNumberType)_cfNumberType { return kCFNumberDoubleType; }
- (Boolean)_getValue:(void *)value forType:(CFNumberType)type { (void)value; (void)type; return 0; }
@end

/* Real NSNumber.m body (includes stripped by run.sh). */
#import "nsnumber_body.inc"

@interface CustomNumber : NSNumber {
@public
    double _val;
}
+ (instancetype)withDouble:(double)v;
@end

@implementation CustomNumber
+ (instancetype)withDouble:(double)v {
    CustomNumber *c = [CustomNumber alloc];
    c->_val = v;
    return c;
}
- (BOOL)isNSNumber__ { return YES; }
- (double)doubleValue { return _val; }
- (long long)longLongValue { return (long long)_val; }
- (unsigned long long)unsignedLongLongValue { return (unsigned long long)_val; }
- (CFNumberType)_cfNumberType { return kCFNumberFloat64Type; }
- (Boolean)_getValue:(void *)value forType:(CFNumberType)type {
    if (type == kCFNumberFloat64Type || type == kCFNumberDoubleType) {
        *(double *)value = _val;
        return 1;
    }
    return 0;
}
- (NSComparisonResult)compare:(id)other {
    double o = [other doubleValue];
    if (_val < o) return NSOrderedAscending;
    if (_val > o) return NSOrderedDescending;
    return NSOrderedSame;
}
- (NSComparisonResult)_reverseCompare:(id)other {
    double o = [other doubleValue];
    if (o < _val) return NSOrderedAscending;
    if (o > _val) return NSOrderedDescending;
    return NSOrderedSame;
}
@end

static int g_pass = 0, g_fail = 0;
#define CHECK(cond) do { \
    if (cond) { g_pass++; } \
    else { printf("FAIL line %d: %s\n", __LINE__, #cond); g_fail++; } \
} while (0)

static CFNumberRef mk_i64(int64_t v) { return CFNumberCreate(NULL, kCFNumberSInt64Type, &v); }
static CFNumberRef mk_i128(int64_t hi, uint64_t lo) {
    _CFSInt128Struct s = {hi, lo};
    return CFNumberCreate(NULL, _kCFNumberSInt128Type, &s);
}
static CFNumberRef mk_f64(double v) { return CFNumberCreate(NULL, kCFNumberFloat64Type, &v); }
static CFNumberRef mk_cg(double v) {
#if __LP64__
    return CFNumberCreate(NULL, kCFNumberCGFloatType, &v);
#else
    float f = (float)v;
    return CFNumberCreate(NULL, kCFNumberCGFloatType, &f);
#endif
}

static void call_compare_nil(id target) { (void)[target compare:nil]; }
static void call_rev_compare_nil(id target) { (void)[target _reverseCompare:nil]; }

static BOOL throws_invalid_arg(void (*fn)(id), id target) {
    BOOL caught = NO;
    @try {
        fn(target);
    } @catch (NSException *e) {
        caught = [[e name] isEqualToString:NSInvalidArgumentException];
    }
    return caught;
}

int main(void) {
    Class boolCls = objc_getClass("__NSCFBoolean");
    __NSCFType *bTrue = (__NSCFType *)class_createInstance(boolCls, 0);
    bTrue->_cfTypeID = kMockBooleanTypeID; bTrue->_boolVal = 1; bTrue->_immortal = 1; bTrue->_rc = 1;
    __NSCFType *bFalse = (__NSCFType *)class_createInstance(boolCls, 0);
    bFalse->_cfTypeID = kMockBooleanTypeID; bFalse->_boolVal = 0; bFalse->_immortal = 1; bFalse->_rc = 1;
    kCFBooleanTrue = bTrue;
    kCFBooleanFalse = bFalse;

    __NSCFNumber *nZero = (__NSCFNumber *)mk_i64(0);
    __NSCFNumber *nOne = (__NSCFNumber *)mk_i64(1);
    __NSCFNumber *nNeg = (__NSCFNumber *)mk_i64(-1);
    __NSCFNumber *nCharNeg1 = (__NSCFNumber *)CFNumberCreate(kCFAllocatorSystemDefault, kCFNumberCharType, &(int8_t){-1});
    __NSCFNumber *nCharMin = (__NSCFNumber *)CFNumberCreate(kCFAllocatorSystemDefault, kCFNumberCharType, &(int8_t){-128});
    __NSCFNumber *nCharMax = (__NSCFNumber *)CFNumberCreate(kCFAllocatorSystemDefault, kCFNumberCharType, &(int8_t){127});
    __NSCFNumber *nUChar200 = (__NSCFNumber *)mk_i64(200);
    __NSCFNumber *nUChar255 = (__NSCFNumber *)mk_i64(255);
    __NSCFNumber *nInt64Min = (__NSCFNumber *)mk_i64(INT64_MIN);
    __NSCFNumber *nPow53p1 = (__NSCFNumber *)mk_i64((1LL << 53) + 1);
    __NSCFNumber *nU64Max = (__NSCFNumber *)mk_i128(0, UINT64_MAX);
    __NSCFNumber *nHighOnly = (__NSCFNumber *)mk_i128(1, 0);
    __NSCFNumber *nNegHighOnly = (__NSCFNumber *)mk_i128(-1, 0);
    __NSCFNumber *nZero128 = (__NSCFNumber *)mk_i128(0, 0);
    __NSCFNumber *nHalf = (__NSCFNumber *)mk_f64(0.5);
    __NSCFNumber *nNegFrac = (__NSCFNumber *)mk_f64(-0.1);
    __NSCFNumber *nNegHalf = (__NSCFNumber *)mk_f64(-0.5);
    __NSCFNumber *nNegOneF = (__NSCFNumber *)mk_f64(-1.0);
    __NSCFNumber *nNegOneHalf = (__NSCFNumber *)mk_f64(-1.5);
    __NSCFNumber *nPosZeroF = (__NSCFNumber *)mk_f64(0.0);
    __NSCFNumber *nNegZeroF = (__NSCFNumber *)mk_f64(-0.0);
    __NSCFNumber *nHuge = (__NSCFNumber *)mk_f64(1e30);
    __NSCFNumber *nInf = (__NSCFNumber *)mk_f64(INFINITY);
    __NSCFNumber *nNegInf = (__NSCFNumber *)mk_f64(-INFINITY);
    __NSCFNumber *nNaN = (__NSCFNumber *)mk_f64(NAN);
    __NSCFNumber *nCg = (__NSCFNumber *)mk_cg(2.5);
    __NSCFBoolean *yesB = (__NSCFBoolean *)kCFBooleanTrue;
    __NSCFBoolean *noB = (__NSCFBoolean *)kCFBooleanFalse;

    /* 1. __NSCFNumber -boolValue */
    CHECK([nHalf boolValue] == YES);
    CHECK([nNegFrac boolValue] == YES);
    CHECK([nPosZeroF boolValue] == NO);
    CHECK([nNegZeroF boolValue] == NO);
    CHECK([nHuge boolValue] == YES);
    CHECK([nInf boolValue] == YES);
    CHECK([nNegInf boolValue] == YES);
    CHECK([nNaN boolValue] == YES);
    CHECK([nHighOnly boolValue] == YES);
    CHECK([nNegHighOnly boolValue] == YES);
    CHECK([nU64Max boolValue] == YES);
    CHECK([nZero128 boolValue] == NO);
    CHECK([nOne boolValue] == YES);
    CHECK([nZero boolValue] == NO);

    /* 2. isEqual:, isEqualToNumber:nil, compare:nil, and _reverseCompare:nil */
    CHECK([nOne isEqual:nil] == NO);
    CHECK([nOne isEqual:(id)@"1"] == NO);
    CHECK([yesB isEqual:nil] == NO);
    CHECK([yesB isEqual:(id)@"1"] == NO);
    CHECK([nOne isEqualToNumber:nil] == NO);
    CHECK([nZero isEqualToNumber:nil] == NO);
    CHECK([yesB isEqualToNumber:nil] == NO);
    CHECK([noB isEqualToNumber:nil] == NO);
    CHECK(throws_invalid_arg(call_compare_nil, nOne));
    CHECK(throws_invalid_arg(call_rev_compare_nil, nOne));
    CHECK(throws_invalid_arg(call_compare_nil, yesB));
    CHECK(throws_invalid_arg(call_compare_nil, noB));
    CHECK(throws_invalid_arg(call_rev_compare_nil, yesB));
    CHECK(throws_invalid_arg(call_rev_compare_nil, noB));

    /* 3. __NSCFBoolean vs NaN, negative ints, negative fractions, and 128-bit ints */
    /* Simulate kCFAllocatorNull as default allocator on first boolean cache init. */
    g_null_default_alloc = 1;
    g_default_alloc_calls = 0;
    CHECK([noB isEqualToNumber:nNaN] == NO);
    CHECK(g_default_alloc_calls == 0);
    g_null_default_alloc = 0;
    CHECK([yesB isEqualToNumber:nNaN] == NO);
    CHECK([noB compare:nNaN] == NSOrderedDescending);
    CHECK([yesB compare:nNaN] == NSOrderedDescending);
    CHECK([noB _reverseCompare:nNaN] == NSOrderedAscending);
    CHECK([yesB _reverseCompare:nNaN] == NSOrderedAscending);
    CHECK([noB compare:nNeg] == NSOrderedDescending);
    CHECK([noB compare:nNegHighOnly] == NSOrderedDescending);
    CHECK([yesB compare:nInt64Min] == NSOrderedDescending);
    CHECK([noB compare:nU64Max] == NSOrderedAscending);
    CHECK([yesB compare:nU64Max] == NSOrderedAscending);
    CHECK([yesB compare:nPow53p1] == NSOrderedAscending);
    CHECK([noB compare:nZero] == NSOrderedSame);
    CHECK([yesB compare:nOne] == NSOrderedSame);
    CHECK([noB compare:yesB] == NSOrderedAscending);
    CHECK([yesB compare:noB] == NSOrderedDescending);
    CHECK([noB _reverseCompare:yesB] == NSOrderedDescending);
    CHECK([yesB _reverseCompare:noB] == NSOrderedAscending);
    CHECK([nOne _reverseCompare:nZero] == NSOrderedAscending);
    CHECK([nZero _reverseCompare:nOne] == NSOrderedDescending);
    CHECK([nOne _reverseCompare:nOne] == NSOrderedSame);
    CHECK([nNegFrac compare:nNeg] == NSOrderedDescending);
    CHECK([nNegFrac compare:nZero] == NSOrderedAscending);
    CHECK([nNegHalf compare:nNeg] == NSOrderedDescending);
    CHECK([nNegHalf compare:nZero] == NSOrderedAscending);
    CHECK([nNegOneF compare:nNeg] == NSOrderedSame);
    CHECK([nNegOneHalf compare:nNeg] == NSOrderedAscending);
    CHECK([nNaN compare:nNeg] == NSOrderedDescending);
    CHECK([nNeg compare:nNaN] == NSOrderedAscending);
    CHECK([nNaN compare:nNegHighOnly] == NSOrderedDescending);
    CHECK([nNaN compare:nZero] == NSOrderedAscending);
    CHECK([nZero compare:nNaN] == NSOrderedDescending);
    CHECK([nNaN compare:nPosZeroF] == NSOrderedAscending);
    CHECK([nNaN compare:nNegZeroF] == NSOrderedDescending);
    CHECK([nNaN isEqualToNumber:nNaN] == YES);

    /* 4. Custom NSNumber subclass interop via _reverseCompare: */
    CustomNumber *customTwo = [CustomNumber withDouble:2.0];
    CHECK([yesB compare:customTwo] == NSOrderedAscending);
    CHECK([noB compare:customTwo] == NSOrderedAscending);
    CHECK([yesB _reverseCompare:customTwo] == NSOrderedDescending);
    CHECK([noB _reverseCompare:customTwo] == NSOrderedDescending);
    CHECK(g_reverse_compare_calls >= 4);
    [customTwo release];

    /* 5. Zero-alloc cached boolean CFNumbers after warm-up */
    (void)[nOne compare:yesB];
    (void)[nZero compare:noB];
    g_cfnumber_creates = 0;
    for (int i = 0; i < 1000; i++) {
        CHECK([nOne compare:yesB] == NSOrderedSame);
        CHECK([nZero compare:noB] == NSOrderedSame);
        CHECK([yesB compare:nOne] == NSOrderedSame);
        CHECK([noB compare:nZero] == NSOrderedSame);
    }
    CHECK(g_cfnumber_creates == 0);
    CHECK(g_bool_passed_to_cfnumber_compare == 0);

    /* 6. __NSCFBoolean -unsignedLongLongValue without type confusion */
    CHECK([yesB unsignedLongLongValue] == 1ULL);
    CHECK([noB unsignedLongLongValue] == 0ULL);
    CHECK(g_bool_passed_to_cfnumber_type2 == 0);

    /* 7. __NSCFBoolean -_getValue:forType: buffer sizes & upper bytes */
    struct { float f; uint32_t guard; } fbuf = { -1.0f, 0xCAFEBABEU };
    CHECK([yesB _getValue:&fbuf.f forType:kCFNumberFloat32Type]);
    CHECK(fbuf.f == 1.0f && fbuf.guard == 0xCAFEBABEU);
    fbuf.f = -1.0f;
    CHECK([noB _getValue:&fbuf.f forType:kCFNumberFloatType]);
    CHECK(fbuf.f == 0.0f && fbuf.guard == 0xCAFEBABEU);
    double dval = -1.0;
    CHECK([yesB _getValue:&dval forType:kCFNumberFloat64Type]);
    CHECK(dval == 1.0);
    dval = -1.0;
    CHECK([yesB _getValue:&dval forType:kCFNumberCGFloatType]);
    CHECK(dval == 1.0);
    long lval = 0;
    memset(&lval, 0xA5, sizeof(lval));
    CHECK([yesB _getValue:&lval forType:kCFNumberLongType]);
    CHECK(lval == 1L);
    memset(&lval, 0xA5, sizeof(lval));
    CHECK([noB _getValue:&lval forType:kCFNumberLongType]);
    CHECK(lval == 0L);
    CFIndex cfIdx = 0;
    memset(&cfIdx, 0xA5, sizeof(cfIdx));
    CHECK([yesB _getValue:&cfIdx forType:kCFNumberCFIndexType] && cfIdx == 1);
    NSInteger nsIdx = 0;
    memset(&nsIdx, 0xA5, sizeof(nsIdx));
    CHECK([yesB _getValue:&nsIdx forType:kCFNumberNSIntegerType] && nsIdx == 1);
    struct { int32_t i; uint32_t guard; } ibuf = { -1, 0xCAFEBABEU };
    CHECK([yesB _getValue:&ibuf.i forType:kCFNumberSInt32Type]);
    CHECK(ibuf.i == 1 && ibuf.guard == 0xCAFEBABEU);
    ibuf.i = -1;
    CHECK([noB _getValue:&ibuf.i forType:kCFNumberIntType]);
    CHECK(ibuf.i == 0 && ibuf.guard == 0xCAFEBABEU);
    _CFSInt128Struct dummy128 = {0, 0};
    CHECK([yesB _getValue:&dummy128 forType:_kCFNumberSInt128Type] == NO);

    /* 8. __NSCFBoolean integerValue / unsignedIntegerValue return encodings */
    Method mInt = class_getInstanceMethod(boolCls, @selector(integerValue));
    Method mUInt = class_getInstanceMethod(boolCls, @selector(unsignedIntegerValue));
    const char *encInt = mInt ? method_getTypeEncoding(mInt) : NULL;
    const char *encUInt = mUInt ? method_getTypeEncoding(mUInt) : NULL;
    size_t nInt = strlen(@encode(NSInteger));
    size_t nUInt = strlen(@encode(NSUInteger));
    CHECK(encInt != NULL && strncmp(encInt, @encode(NSInteger), nInt) == 0 && (encInt[nInt] >= '0' && encInt[nInt] <= '9'));
    CHECK(encUInt != NULL && strncmp(encUInt, @encode(NSUInteger), nUInt) == 0 && (encUInt[nUInt] >= '0' && encUInt[nUInt] <= '9'));

    /* 9. charValue / unsignedCharValue and kCFNumberCGFloatType objCType */
    CHECK([nCharNeg1 charValue] == (char)-1);
    CHECK([nCharMin charValue] == (char)-128);
    CHECK([nCharMax charValue] == (char)127);
    CHECK([nUChar200 unsignedCharValue] == 200);
    CHECK([nUChar255 unsignedCharValue] == 255);
#if __LP64__
    CHECK(strcmp([nCg objCType], @encode(double)) == 0);
#else
    CHECK(strcmp([nCg objCType], @encode(float)) == 0);
#endif

    /* 10. GET_VALUE zero-init on failed CFNumberGetValue */
    g_fail_next_get_value = 1;
    CHECK([nOne intValue] == 0);
    g_fail_next_get_value = 1;
    CHECK([nOne longLongValue] == 0);
    g_fail_next_get_value = 1;
    CHECK([nOne doubleValue] == 0.0);
    g_fail_next_get_value = 1;
    CHECK([nOne charValue] == 0);

    CHECK(g_dead_msgs == 0);

    CFRelease(nZero); CFRelease(nOne); CFRelease(nNeg);
    CFRelease(nCharNeg1); CFRelease(nCharMin); CFRelease(nCharMax);
    CFRelease(nUChar200); CFRelease(nUChar255);
    CFRelease(nInt64Min); CFRelease(nPow53p1); CFRelease(nU64Max);
    CFRelease(nHighOnly); CFRelease(nNegHighOnly); CFRelease(nZero128);
    CFRelease(nHalf); CFRelease(nNegFrac); CFRelease(nNegHalf);
    CFRelease(nNegOneF); CFRelease(nNegOneHalf);
    CFRelease(nPosZeroF); CFRelease(nNegZeroF);
    CFRelease(nHuge); CFRelease(nInf); CFRelease(nNegInf); CFRelease(nNaN); CFRelease(nCg);

    printf("PASS=%d FAIL=%d cfnumber_creates=%ld bool_type2=%ld dead_msgs=%ld\n",
           g_pass, g_fail, g_cfnumber_creates, g_bool_passed_to_cfnumber_type2, g_dead_msgs);
    return g_fail ? 1 : 0;
}
