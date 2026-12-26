#include "mock.h"

static int g_pass = 0, g_fail = 0;
static void check(const char *name, int ok) {
    if (ok) g_pass++;
    else { g_fail++; printf("FAIL: %s\n", name); }
}

@implementation NSObject
+ (id)alloc { return [self allocWithZone:nil]; }
+ (id)allocWithZone:(NSZone *)zone {
    (void)zone;
    id o = class_createInstance(self, 0);
    ((NSObject *)o)->_rc = 1;
    return o;
}
+ (Class)class { return self; }
- (Class)class { return isa; }
- (id)init { return self; }
- (id)retain { _rc++; return self; }
- (oneway void)release { if (--_rc <= 0) [self dealloc]; }
- (id)autorelease { return self; }
- (NSUInteger)retainCount { return (NSUInteger)_rc; }
- (void)dealloc { object_dispose(self); }
- (BOOL)isEqual:(id)other { return self == other; }
- (NSUInteger)hash { return (NSUInteger)(uintptr_t)self; }
- (BOOL)isNSTimeZone__ { return NO; }
- (NSString *)description { return (NSString *)@"NSObject"; }
@end

@implementation MockConstString
- (id)retain { return self; }
- (oneway void)release {}
- (id)autorelease { return self; }
- (id)copy { return self; }
- (id)copyWithZone:(NSZone *)zone { (void)zone; return self; }
- (const char *)UTF8String { return _bytes ? _bytes : ""; }
- (BOOL)isEqualToString:(NSString *)other {
    if ((id)self == (id)other) return YES;
    if (!other) return NO;
    return strcmp([self UTF8String], [other UTF8String]) == 0;
}
- (BOOL)isEqual:(id)other { return [self isEqualToString:(NSString *)other]; }
- (NSUInteger)hash {
    const char *s = [self UTF8String];
    NSUInteger h = 5381;
    while (*s) h = h * 33 + (unsigned char)*s++;
    return h;
}
- (Class)class { return isa; }
- (BOOL)isNSTimeZone__ { return NO; }
@end

@implementation NSString
+ (id)stringWithUTF8String:(const char *)s {
    NSString *o = [[NSString alloc] init];
    o->_buf = strdup(s ? s : "");
    return o;
}
- (void)dealloc { free(_buf); [super dealloc]; }
- (const char *)UTF8String { return _buf ? _buf : ""; }
- (BOOL)isEqualToString:(NSString *)other {
    if (self == other) return YES;
    if (!other) return NO;
    return strcmp([self UTF8String], [other UTF8String]) == 0;
}
- (BOOL)isEqual:(id)other { return [self isEqualToString:(NSString *)other]; }
- (NSUInteger)hash {
    const char *s = [self UTF8String];
    NSUInteger h = 5381;
    while (*s) h = h * 33 + (unsigned char)*s++;
    return h;
}
- (id)copy { return [self retain]; }
- (id)copyWithZone:(NSZone *)zone { (void)zone; return [self retain]; }
@end

@implementation NSData
+ (id)dataWithBytes:(const void *)b length:(NSUInteger)n {
    NSData *d = [[NSData alloc] init];
    d->_len = n;
    d->_bytes = n ? (char *)malloc(n) : NULL;
    if (n && b) memcpy(d->_bytes, b, n);
    return d;
}
- (void)dealloc { free(_bytes); [super dealloc]; }
- (NSUInteger)length { return _len; }
- (BOOL)isEqualToData:(NSData *)other {
    /* Mirror Darling NSData.m:668 where empty data vs nil erroneously returns YES. */
    if (self == other) return YES;
    NSUInteger olen = other ? other->_len : 0;
    if (_len != olen) return NO;
    return _len == 0 || memcmp(_bytes, other->_bytes, _len) == 0;
}
- (id)copy { return [self retain]; }
@end

@implementation NSDate
+ (id)allocWithZone:(NSZone *)zone { g_nsdate_allocs++; return [super allocWithZone:zone]; }
+ (NSDate *)date { return [NSDate dateWithTimeIntervalSinceReferenceDate:g_now]; }
+ (NSDate *)dateWithTimeIntervalSinceReferenceDate:(CFAbsoluteTime)t {
    NSDate *d = [[NSDate alloc] init]; d->_t = t; return d;
}
- (CFAbsoluteTime)timeIntervalSinceReferenceDate { return _t; }
@end

@implementation NSCache
+ (id)allocWithZone:(NSZone *)zone { g_nscache_allocs++; return [super allocWithZone:zone]; }
- (id)objectForKey:(id)key { (void)key; return nil; }
- (void)setObject:(id)obj forKey:(id)key cost:(NSUInteger)g { (void)obj; (void)key; (void)g; }
@end
@implementation NSArray @end
@implementation NSDictionary
- (void)dealloc { g_cfdict_live--; [super dealloc]; }
@end
@implementation NSLocale
- (void)dealloc { g_cflocale_live--; [super dealloc]; }
@end
@implementation NSException
+ (void)raise:(NSString *)name format:(NSString *)fmt, ... { (void)fmt; @throw name; }
@end

static CFTypeRef CFRetain(CFTypeRef cf) {
    if (!cf) return NULL;
    if ([(id)cf class] == objc_getClass("__NSTimeZone")) { ((NSObject *)cf)->_rc++; return cf; }
    return (CFTypeRef)[(id)cf retain];
}
static CFTypeRef _CFTryRetain(CFTypeRef cf) { return CFRetain(cf); }
static NSUInteger CFGetRetainCount(CFTypeRef cf) {
    if (!cf) return 0;
    if ([(id)cf class] == objc_getClass("__NSTimeZone")) return (NSUInteger)((NSObject *)cf)->_rc;
    return [(id)cf retainCount];
}
static void CFRelease(CFTypeRef cf) {
    if (!cf) return;
    if ([(id)cf class] == objc_getClass("__NSTimeZone")) {
        if (--((NSObject *)cf)->_rc <= 0) { g_cftz_live--; [(id)cf dealloc]; }
        return;
    }
    if ([(id)cf class] == [NSString class]) g_cfstr_live--;
    [(id)cf release];
}

#include "nstimezone_body.inc"

static CFTimeZoneRef make_tz(NSString *name, NSData *data) {
    __NSTimeZone *tz = (__NSTimeZone *)[[__NSTimeZone alloc] init];
    tz->_tzName = [name retain];
    tz->_tzData = [data retain];
    g_cftz_live++;
    return (CFTimeZoneRef)tz;
}
static CFTimeZoneRef CFTimeZoneCreate(CFAllocatorRef a, CFStringRef name, CFDataRef data) {
    (void)a;
    if (name == NULL || data == NULL) { fprintf(stderr, "ABORT: CFTimeZoneCreate NULL arg\n"); abort(); }
    return make_tz((NSString *)name, (NSData *)data);
}
static CFTimeZoneRef CFTimeZoneCreateWithName(CFAllocatorRef a, CFStringRef name, Boolean tryAbbrev) {
    (void)a; (void)tryAbbrev;
    if (name == NULL) { fprintf(stderr, "ABORT: CFTimeZoneCreateWithName NULL name\n"); abort(); }
    return make_tz((NSString *)name, [NSData dataWithBytes:"TZif" length:4]);
}
static CFTimeZoneRef CFTimeZoneCreateWithTimeIntervalFromGMT(CFAllocatorRef a, CFTimeInterval ti) {
    (void)a; (void)ti;
    return make_tz((NSString *)@"GMT", [NSData dataWithBytes:"TZif" length:4]);
}
static CFTimeZoneRef CFTimeZoneCopySystem(void) { return CFTimeZoneCreateWithTimeIntervalFromGMT(NULL, 0); }
static CFTimeZoneRef CFTimeZoneCopyDefault(void) { return CFTimeZoneCreateWithTimeIntervalFromGMT(NULL, 0); }
static CFStringRef CFTimeZoneGetName(CFTimeZoneRef tz) { return (CFStringRef)((__NSTimeZone *)tz)->_tzName; }
static CFDataRef CFTimeZoneGetData(CFTimeZoneRef tz) { return (CFDataRef)((__NSTimeZone *)tz)->_tzData; }

@interface CustomTZ : NSTimeZone {
    NSString *_n;
    NSData *_d;
}
- (id)initWithName:(NSString *)n data:(NSData *)d;
@end
@implementation CustomTZ
- (id)initWithName:(NSString *)n data:(NSData *)d {
    if ((self = [super init]) != nil) { _n = [n retain]; _d = [d retain]; }
    return self;
}
- (id)initWithName:(NSString *)n {
    if (g_throw_in_factory_init) [NSException raise:@"TZExc" format:@"boom"];
    return [self initWithName:n data:[NSData dataWithBytes:"TZif" length:4]];
}
- (void)dealloc { [_n release]; [_d release]; [super dealloc]; }
- (NSString *)name { return _n; }
- (NSData *)data { return _d; }
- (NSInteger)secondsFromGMTForDate:(NSDate *)aDate { (void)aDate; return 3600; }
- (NSString *)abbreviationForDate:(NSDate *)aDate { (void)aDate; return @"CST"; }
@end

int main(void) {
    memcpy(_NSConcreteStackBlock, [NSObject class], sizeof(void *) * 10);
    memcpy(_NSConcreteGlobalBlock, [NSObject class], sizeof(void *) * 10);

    /* 1. No dead NSCache allocated (must touch __NSPlaceholderTimeZone first). */
    NSTimeZone *gmt = [NSTimeZone timeZoneForSecondsFromGMT:0];
    NSTimeZone *ph = [NSTimeZone timeZoneWithName:(NSString *)@"GMT"];
    [ph release];
    check("no dead NSCache allocated", g_nscache_allocs == 0);

    /* 2. Nil and unknown guards in factory and init methods. */
    check("timeZoneWithAbbreviation:nil returns nil", [NSTimeZone timeZoneWithAbbreviation:nil] == nil);
    check("timeZoneWithAbbreviation:unknown returns nil", [NSTimeZone timeZoneWithAbbreviation:(NSString *)@"NO_SUCH_TZ"] == nil);
    g_cfdict_return_null = 1;
    check("timeZoneWithAbbreviation dict NULL returns nil", [NSTimeZone timeZoneWithAbbreviation:(NSString *)@"UTC"] == nil);
    g_cfdict_return_null = 0;
    check("timeZoneWithName:nil returns nil", [NSTimeZone timeZoneWithName:nil] == nil);
    NSData *d = [NSData dataWithBytes:"TZif" length:4];
    check("initWithName:nil data:d returns nil", [[__NSPlaceholderTimeZone immutablePlaceholder] __initWithName:nil data:d cache:YES] == nil);
    check("initWithName:n data:nil returns nil", [[__NSPlaceholderTimeZone immutablePlaceholder] __initWithName:(NSString *)@"GMT" data:nil cache:YES] == nil);
    [d release];

    /* 3. timeZoneWithAbbreviation: resolves and releases dict even on throw. */
    g_cfdict_live = 0;
    CustomTZ *utc = [CustomTZ timeZoneWithAbbreviation:(NSString *)@"UTC"];
    check("timeZoneWithAbbreviation valid uses subclass", utc != nil && [utc class] == [CustomTZ class] && g_cfdict_live == 0);
    [utc release];
    g_throw_in_factory_init = 1;
    int caught = 0;
    @try { [CustomTZ timeZoneWithAbbreviation:(NSString *)@"UTC"]; } @catch (id e) { (void)e; caught = 1; }
    g_throw_in_factory_init = 0;
    check("timeZoneWithAbbreviation throw releases dict", caught && g_cfdict_live == 0);

    /* 4. +timeZoneWithName: allocates [self alloc]. */
    CustomTZ *sub = [CustomTZ timeZoneWithName:(NSString *)@"MyZone"];
    check("timeZoneWithName respects subclass", sub != nil && [sub class] == [CustomTZ class]);
    [sub release];

    /* 5. Zero NSDate allocations on __NSTimeZone no-arg queries & description. */
    int d0 = g_nsdate_allocs;
    check("__NSTimeZone secondsFromGMT", [gmt secondsFromGMT] == 7200);
    check("__NSTimeZone isDaylightSavingTime", [gmt isDaylightSavingTime] == YES);
    check("__NSTimeZone daylightSavingTimeOffset", [gmt daylightSavingTimeOffset] == 3600.0);
    NSString *ab = [gmt abbreviation];
    check("__NSTimeZone abbreviation", ab != nil && strcmp([ab UTF8String], "EET") == 0);
    [ab release]; g_cfstr_live--;
    g_mock_next_trans = 0.0;
    check("__NSTimeZone nextDST nil when 0.0", [gmt nextDaylightSavingTimeTransition] == nil);
    check("__NSTimeZone no-arg queries allocate zero NSDate", g_nsdate_allocs == d0);
    g_mock_next_trans = g_now + 86400.0;
    NSDate *nt = [gmt nextDaylightSavingTimeTransition];
    check("__NSTimeZone nextDST non-zero returns date", nt != nil && [nt timeIntervalSinceReferenceDate] == g_now + 86400.0);
    [nt release];
    d0 = g_nsdate_allocs;
    g_mock_next_trans = 0.0;
    g_mock_tz_offset = -18000;
    g_last_fmt_had_ld = 0;
    NSString *desc = [gmt description];
    int d1 = g_nsdate_allocs;
    check("__NSTimeZone description uses %ld, negative offset, zero NSDate", g_last_fmt_had_ld == 1 && strcmp([desc UTF8String], "GMT (EET) -18000") == 0 && d1 == d0);
    [desc release]; g_cfstr_live--;
    g_cfabbrev_return_null = 1;
    check("__NSTimeZone abbreviation NULL safe", [gmt abbreviation] == nil);
    NSString *ndesc = [gmt description];
    check("__NSTimeZone description NULL abbrev safe", ndesc != nil && strcmp([ndesc UTF8String], "GMT ((null)) -18000") == 0);
    [ndesc release]; g_cfstr_live--;
    g_cfabbrev_return_null = 0;
    check("__NSTimeZone description releases copied abbrev", g_cfstr_live == 0);

    /* 6. Base subclass abbreviation/hash/isEqual/isEqualToTimeZone/description & cross-class equality. */
    CustomTZ *same = [[CustomTZ alloc] initWithName:[gmt name] data:[gmt data]];
    CustomTZ *diff = [[CustomTZ alloc] initWithName:(NSString *)@"Other" data:[gmt data]];
    NSData *emptyData = [NSData dataWithBytes:"" length:0];
    CustomTZ *emptyD = [[CustomTZ alloc] initWithName:(NSString *)@"Same" data:emptyData];
    CustomTZ *nilD = [[CustomTZ alloc] initWithName:(NSString *)@"Same" data:nil];
    CustomTZ *nilN = [[CustomTZ alloc] initWithName:nil data:emptyData];
    [emptyData release];
    NSString *subAb = [same abbreviation];
    check("base abbreviation delegates without req concrete", g_req_concrete == 0 && strcmp([subAb UTF8String], "CST") == 0);
    check("base hash matches name hash", [same hash] == [[gmt name] hash]);
    check("cfTZ isEqual custom subclass", [gmt isEqual:same] && ![gmt isEqual:diff] && g_cfequal_non_cftz == 0);
    check("custom subclass isEqual cfTZ", [same isEqual:gmt] && ![diff isEqual:gmt]);
    check("empty data != nil data symmetrically", ![emptyD isEqualToTimeZone:nilD] && ![nilD isEqualToTimeZone:emptyD]);
    check("nil name != non-nil name symmetrically", ![nilN isEqualToTimeZone:emptyD] && ![emptyD isEqualToTimeZone:nilN]);
    check("isEqual nil and non-TZ return NO", ![gmt isEqual:nil] && ![gmt isEqual:(id)@"GMT"] && ![same isEqual:nil] && ![same isEqual:(id)@"GMT"]);
    check("isEqualToTimeZone nil returns NO", ![gmt isEqualToTimeZone:nil] && ![same isEqualToTimeZone:nil]);
    g_last_fmt_had_ld = 0;
    NSString *sdesc = [same description];
    check("base description formats offset with %ld", g_last_fmt_had_ld == 1 && strcmp([sdesc UTF8String], "GMT (CST) 3600") == 0);
    [sdesc release]; g_cfstr_live--;
    [same release]; [diff release]; [emptyD release]; [nilD release]; [nilN release];

    /* 7. localizedName:locale:nil falls back to current locale and releases it. */
    g_cflocale_live = 0;
    NSString *ln = [gmt localizedName:0 locale:nil];
    check("localizedName nil locale falls back and releases", ln != nil && g_cflocale_live == 0);
    [ln release]; g_cfstr_live--;
    g_cflocale_return_null = 1;
    check("localizedName current locale NULL returns nil", [gmt localizedName:0 locale:nil] == nil && g_cflocale_live == 0);
    g_cflocale_return_null = 0;

    [gmt release];
    printf("PASS=%d FAIL=%d nscache_allocs=%d nsdate_delta=%d cfdict_live=%d cflocale_live=%d cfstr_live=%d cftz_live=%d\n",
           g_pass, g_fail, g_nscache_allocs, d1 - d0, g_cfdict_live, g_cflocale_live, g_cfstr_live, g_cftz_live);
    return g_fail != 0;
}
