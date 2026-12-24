// SPDX-License-Identifier: GPL-3.0-or-later
#include "mock.h"

NSString * const NSInvalidArgumentException = @"NSInvalidArgumentException";

static void mock_die(const char *msg) { fprintf(stderr, "MOCK_ABORT: %s\n", msg); abort(); }

static id g_pool[4096];
static int g_pool_count = 0;
static int g_cf_live = 0;
static int g_add_calls = 0;
static int g_last_add_ms = 0;
static int g_last_add_count = 0;
static char g_last_add_fmt[32] = "";
static int g_decomp_ms = 0;
static int g_range_fail = 0;
static int g_fail_copy_cal = 0;
static int g_fail_copy_loc = 0;
static int g_fail_copy_tz = 0;
static int g_fail_cur_loc = 0;
static int g_fail_get_ident = 0;
static int g_locale_set_calls = 0;
static int g_tz_set_calls = 0;
static int g_cfequal_calls = 0;
static int g_eq_depth = 0;
static int g_hash_depth = 0;
static id g_coder_ident = nil;
static id g_coder_loc = nil;
static id g_coder_tz = nil;

static void mock_drain_pool(void) {
    while (g_pool_count > 0) [g_pool[--g_pool_count] release];
}

static BOOL str_eq_c(id a, id b) {
    if (a == b) return YES;
    if (!a || !b) return NO;
    return strcmp([a UTF8String], [b UTF8String]) == 0;
}

@implementation NSObject
+ (id)alloc { return [self allocWithZone:NULL]; }
+ (id)allocWithZone:(NSZone *)zone {
    (void)zone;
    id o = class_createInstance(self, 0);
    if (o) ((NSObject *)o)->_rc = 1;
    return o;
}
+ (id)new { return [[self alloc] init]; }
+ (Class)class { return self; }
- (id)init { return self; }
- (id)retain { _rc++; return self; }
- (oneway void)release { if (--_rc <= 0) [self dealloc]; }
- (id)autorelease {
    if (g_pool_count >= 4096) mock_die("pool overflow");
    g_pool[g_pool_count++] = self;
    return self;
}
- (NSUInteger)retainCount { return (NSUInteger)_rc; }
- (void)dealloc { object_dispose(self); }
- (Class)class { return isa; }
- (BOOL)isKindOfClass:(Class)cls {
    for (Class c = isa; c; c = class_getSuperclass(c)) {
        if (c == cls) return YES;
    }
    return NO;
}
- (BOOL)isEqual:(id)other { return self == other; }
- (NSUInteger)hash { return (NSUInteger)(uintptr_t)self; }
- (BOOL)_isDeallocating { return NO; }
- (BOOL)_tryRetain { _rc++; return YES; }
- (NSTimeZone *)timeZone { return nil; }
@end

@implementation NSString
- (id)initWithUTF8String:(const char *)s {
    self = [super init];
    if (self && s) {
        _len = strlen(s); _buf = (char *)malloc(_len + 1); memcpy(_buf, s, _len + 1);
    }
    return self;
}
- (void)dealloc { free(_buf); [super dealloc]; }
- (const char *)UTF8String { return _buf ? _buf : ""; }
- (BOOL)isEqual:(id)other { return other ? str_eq_c(self, other) : NO; }
- (BOOL)isEqualToString:(NSString *)other { return other ? str_eq_c(self, other) : NO; }
@end

@implementation MockConstString
- (Class)class { return isa; }
- (BOOL)isKindOfClass:(Class)cls { return cls == [NSString class] || cls == [MockConstString class] || cls == [NSObject class]; }
- (id)retain { return self; }
- (oneway void)release {}
- (id)autorelease { return self; }
- (const char *)UTF8String { return _bytes ? _bytes : ""; }
- (BOOL)isEqual:(id)other { return other ? str_eq_c((id)self, other) : NO; }
- (BOOL)isEqualToString:(NSString *)other { return other ? str_eq_c((id)self, other) : NO; }
@end

@implementation NSDate
+ (id)dateWithTimeIntervalSinceReferenceDate:(NSTimeInterval)at {
    NSDate *d = [[NSDate alloc] init]; d->_at = at; return [d autorelease];
}
- (NSTimeInterval)timeIntervalSinceReferenceDate { return _at; }
@end

@implementation NSLocale
@end

@implementation NSTimeZone
@end

@implementation NSCoder
- (BOOL)allowsKeyedCoding { return YES; }
- (id)decodeObjectOfClass:(Class)cls forKey:(NSString *)key {
    (void)cls;
    if ([key isEqualToString:@"NS.identifier"]) return g_coder_ident;
    if ([key isEqualToString:@"NS.locale"]) return g_coder_loc;
    if ([key isEqualToString:@"NS.timezone"]) return g_coder_tz;
    return nil;
}
- (BOOL)containsValueForKey:(NSString *)key { (void)key; return NO; }
- (NSInteger)decodeIntegerForKey:(NSString *)key { (void)key; return 0; }
- (void)encodeObject:(id)obj forKey:(NSString *)key { (void)obj; (void)key; }
- (void)encodeInteger:(NSInteger)v forKey:(NSString *)key { (void)v; (void)key; }
@end

@implementation NSException
+ (void)raise:(NSString *)name format:(NSString *)fmt, ... { (void)name; (void)fmt; mock_die("NSException"); }
@end

@implementation NSDateComponents
- (id)init {
    self = [super init];
    if (self) {
        era = year = month = day = hour = minute = second = nanosecond = NSDateComponentUndefined;
        weekOfYear = weekOfMonth = yearForWeekOfYear = weekday = weekdayOrdinal = quarter = NSDateComponentUndefined;
    }
    return self;
}
- (NSInteger)era { return era; } - (void)setEra:(NSInteger)v { era = v; }
- (NSInteger)year { return year; } - (void)setYear:(NSInteger)v { year = v; }
- (NSInteger)month { return month; } - (void)setMonth:(NSInteger)v { month = v; }
- (NSInteger)day { return day; } - (void)setDay:(NSInteger)v { day = v; }
- (NSInteger)hour { return hour; } - (void)setHour:(NSInteger)v { hour = v; }
- (NSInteger)minute { return minute; } - (void)setMinute:(NSInteger)v { minute = v; }
- (NSInteger)second { return second; } - (void)setSecond:(NSInteger)v { second = v; }
- (NSInteger)nanosecond { return nanosecond; } - (void)setNanosecond:(NSInteger)v { nanosecond = v; }
- (NSInteger)weekOfYear { return weekOfYear; } - (void)setWeekOfYear:(NSInteger)v { weekOfYear = v; }
- (NSInteger)weekOfMonth { return weekOfMonth; } - (void)setWeekOfMonth:(NSInteger)v { weekOfMonth = v; }
- (NSInteger)yearForWeekOfYear { return yearForWeekOfYear; } - (void)setYearForWeekOfYear:(NSInteger)v { yearForWeekOfYear = v; }
- (NSInteger)weekday { return weekday; } - (void)setWeekday:(NSInteger)v { weekday = v; }
- (NSInteger)weekdayOrdinal { return weekdayOrdinal; } - (void)setWeekdayOrdinal:(NSInteger)v { weekdayOrdinal = v; }
- (NSInteger)quarter { return quarter; } - (void)setQuarter:(NSInteger)v { quarter = v; }
- (void)setCalendar:(id)c { calendar = c; }
- (void)setTimeZone:(id)tz { timeZone = tz; }
@end

static int g_dummy_loc = 1, g_dummy_tz = 1;
static struct __CFCalendar *g_cal_reg[32];
static int g_cal_reg_n = 0;

static void reg_cal(void *p) {
    if (g_cal_reg_n >= 32) mock_die("cal reg overflow");
    g_cal_reg[g_cal_reg_n++] = (struct __CFCalendar *)p;
}
static int is_cal(const void *p) {
    for (int i = 0; i < g_cal_reg_n; i++) if (g_cal_reg[i] == p) return 1;
    return 0;
}
static void unreg_cal(const void *p) {
    for (int i = 0; i < g_cal_reg_n; i++) {
        if (g_cal_reg[i] == p) { g_cal_reg[i] = g_cal_reg[--g_cal_reg_n]; return; }
    }
}

static Class objc_lookUpClass(const char *name) {
    if (name && strcmp(name, "NSString") == 0) return [NSString class];
    return Nil;
}
static CFTypeID CFCalendarGetTypeID(void) { return 77; }
static CFCalendarRef CFCalendarCopyCurrent(void) {
    return CFCalendarCreateWithIdentifier(kCFAllocatorDefault, (CFStringRef)@"gregorian");
}
static CFCalendarRef CFCalendarCreateWithIdentifier(CFAllocatorRef alloc, CFStringRef ident) {
    (void)alloc;
    if (!ident) mock_die("CFCalendarCreateWithIdentifier(NULL)");
    if (g_fail_copy_cal) return NULL;
    NSObject *o = (NSObject *)class_createInstance([__NSCFCalendar class], 0);
    o->_rc = 1;
    reg_cal(o);
    g_cf_live++;
    return (CFCalendarRef)o;
}
static CFStringRef CFCalendarGetIdentifier(CFCalendarRef cal) {
    (void)cal;
    return g_fail_get_ident ? NULL : (CFStringRef)@"gregorian";
}
static CFLocaleRef CFLocaleCopyCurrent(void) {
    if (g_fail_cur_loc) return NULL;
    g_cf_live++;
    return (CFLocaleRef)&g_dummy_loc;
}
static CFLocaleRef CFCalendarCopyLocale(CFCalendarRef cal) {
    (void)cal;
    if (g_fail_copy_loc) return NULL;
    g_cf_live++; return (CFLocaleRef)&g_dummy_loc;
}
static void CFCalendarSetLocale(CFCalendarRef cal, CFLocaleRef loc) {
    (void)cal;
    if (!loc) mock_die("CFCalendarSetLocale(NULL)");
    g_locale_set_calls++;
}
static CFTimeZoneRef CFCalendarCopyTimeZone(CFCalendarRef cal) {
    (void)cal;
    if (g_fail_copy_tz) return NULL;
    g_cf_live++; return (CFTimeZoneRef)&g_dummy_tz;
}
static void CFCalendarSetTimeZone(CFCalendarRef cal, CFTimeZoneRef tz) {
    (void)cal;
    if (!tz) mock_die("CFCalendarSetTimeZone(NULL)");
    g_tz_set_calls++;
}
static CFDateRef CFCalendarCopyGregorianStartDate(CFCalendarRef cal) { (void)cal; return NULL; }
static void CFCalendarSetGregorianStartDate(CFCalendarRef cal, CFDateRef d) { (void)cal; (void)d; }
static CFIndex CFCalendarGetFirstWeekday(CFCalendarRef cal) { (void)cal; return 1; }
static void CFCalendarSetFirstWeekday(CFCalendarRef cal, CFIndex w) { (void)cal; (void)w; }
static CFIndex CFCalendarGetMinimumDaysInFirstWeek(CFCalendarRef cal) { (void)cal; return 1; }
static void CFCalendarSetMinimumDaysInFirstWeek(CFCalendarRef cal, CFIndex m) { (void)cal; (void)m; }
static Boolean CFCalendarGetTimeRangeOfUnit(CFCalendarRef cal, CFCalendarUnit unit, CFAbsoluteTime at, CFAbsoluteTime *start, CFTimeInterval *tip) {
    (void)cal; (void)unit; (void)at;
    if (g_range_fail) return false;
    if (start) *start = 100.0;
    if (tip) *tip = 86400.0;
    return true;
}
static CFIndex CFCalendarGetOrdinalityOfUnit(CFCalendarRef cal, CFCalendarUnit s, CFCalendarUnit l, CFAbsoluteTime at) {
    (void)cal; (void)s; (void)l; (void)at; return 1;
}
static CFRange CFCalendarGetRangeOfUnit(CFCalendarRef cal, CFCalendarUnit s, CFCalendarUnit l, CFAbsoluteTime at) {
    (void)cal; (void)s; (void)l; (void)at; CFRange r = { 1, 31 }; return r;
}
static CFRange CFCalendarGetMinimumRangeOfUnit(CFCalendarRef cal, CFCalendarUnit u) { (void)cal; (void)u; CFRange r = { 1, 28 }; return r; }
static CFRange CFCalendarGetMaximumRangeOfUnit(CFCalendarRef cal, CFCalendarUnit u) { (void)cal; (void)u; CFRange r = { 1, 31 }; return r; }
static Boolean _CFCalendarAddComponentsV(CFCalendarRef cal, CFAbsoluteTime *at, CFOptionFlags opts, const char *fmt, int *vec, int count) {
    (void)cal; (void)at; (void)opts;
    if (!fmt) mock_die("_CFCalendarAddComponentsV(NULL fmt)");
    size_t flen = strnlen(fmt, sizeof(g_last_add_fmt) - 1);
    memcpy(g_last_add_fmt, fmt, flen);
    g_last_add_fmt[flen] = '\0';
    g_add_calls++;
    g_last_add_count = count;
    if (count > 0) g_last_add_ms = vec[0];
    return true;
}
static Boolean _CFCalendarDecomposeAbsoluteTimeV(CFCalendarRef cal, CFAbsoluteTime at, const char *fmt, int **vec, int count) {
    (void)cal; (void)at; (void)fmt;
    if (count > 0 && vec[0]) *vec[0] = g_decomp_ms;
    return true;
}
static Boolean _CFCalendarComposeAbsoluteTimeV(CFCalendarRef cal, CFAbsoluteTime *at, const char *fmt, int *vec, int count) {
    (void)cal; (void)fmt; (void)vec; (void)count;
    if (at) *at = 0.0;
    return true;
}
static Boolean _CFCalendarGetComponentDifferenceV(CFCalendarRef cal, CFAbsoluteTime start, CFAbsoluteTime res, CFOptionFlags opts, const char *fmt, int **vec, int count) {
    (void)cal; (void)start; (void)res; (void)opts; (void)fmt; (void)vec; (void)count;
    return true;
}
static NSUInteger CFGetRetainCount(CFTypeRef cf) { return is_cal(cf) ? (NSUInteger)((NSObject *)cf)->_rc : 1; }
static Boolean _CFIsDeallocating(CFTypeRef cf) { (void)cf; return false; }
static CFTypeRef _CFTryRetain(CFTypeRef cf) { return CFRetain(cf); }
static CFTypeRef CFRetain(CFTypeRef cf) {
    if (!cf) mock_die("CFRetain(NULL)");
    if (is_cal(cf)) { ((NSObject *)cf)->_rc++; return cf; }
    g_cf_live++;
    return cf;
}
static void CFRelease(CFTypeRef cf) {
    if (!cf) mock_die("CFRelease(NULL)");
    if (!is_cal(cf) && cf != &g_dummy_loc && cf != &g_dummy_tz) {
        mock_die("CFRelease non-CF object");
    }
    g_cf_live--;
    if (is_cal(cf)) {
        NSObject *o = (NSObject *)cf;
        if (--o->_rc <= 0) { unreg_cal(o); object_dispose(o); }
    }
}
static NSUInteger CFHash(CFTypeRef cf) {
    if (!cf) mock_die("CFHash(NULL)");
    if (!is_cal(cf)) {
        if (++g_hash_depth > 8) mock_die("CFHash recursion");
        NSUInteger h = [(id)cf hash];
        g_hash_depth--;
        return h;
    }
    return (NSUInteger)(uintptr_t)cf;
}
static Boolean CFEqual(CFTypeRef a, CFTypeRef b) {
    g_cfequal_calls++;
    if (!a || !b) mock_die("CFEqual(NULL)");
    if (a == b) return true;
    if (!is_cal(a)) {
        if (++g_eq_depth > 8) mock_die("CFEqual recursion");
        BOOL r = [(id)a isEqual:(id)b];
        g_eq_depth--;
        return r ? true : false;
    }
    if (!is_cal(b)) {
        if (++g_eq_depth > 8) mock_die("CFEqual recursion");
        BOOL r = [(id)b isEqual:(id)a];
        g_eq_depth--;
        return r ? true : false;
    }
    return false;
}
