// SPDX-License-Identifier: GPL-3.0-or-later
#include "mock.h"

static void mock_die(const char *msg) { fprintf(stderr, "MOCK_ABORT: %s\n", msg); abort(); }

static id g_pool[1024];
static int g_pool_count = 0;
static int g_cf_live = 0;
static int g_block_copy_calls = 0;
static int g_block_release_calls = 0;
static int g_cfequal_calls = 0;
static int g_eq_depth = 0;
static int g_hash_depth = 0;
static int g_msg_calls = 0;
static int g_invalidate_on_fire = 0;
static int g_block_fired = 0;
static int g_target_rc_during_fire = 0;
static int g_timer_rc_during_fire = 0;
static int g_info_rc_during_fire = 0;
static int g_last_interval_set = 0;
static CFTimeInterval g_last_interval = 0.0;
static int g_target_deallocs = 0;
static Class g_timer_class = Nil;
static int g_block_copy_fail = 0;

static void mock_drain_pool(void) {
    while (g_pool_count > 0) [g_pool[--g_pool_count] release];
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
    if (g_pool_count >= 1024) mock_die("pool overflow");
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
@end

@implementation NSString
- (id)initWithUTF8String:(const char *)s {
    self = [super init];
    if (self && s) {
        size_t n = strlen(s) + 1;
        _buf = (char *)malloc(n);
        memcpy(_buf, s, n);
    }
    return self;
}
- (void)dealloc { free(_buf); [super dealloc]; }
- (const char *)UTF8String { return _buf ? _buf : ""; }
@end

@implementation MockConstString
- (Class)class { return isa; }
- (id)retain { return self; }
- (oneway void)release {}
- (id)autorelease { return self; }
- (const char *)UTF8String { return _bytes ? _bytes : ""; }
@end

@implementation NSDate
+ (id)dateWithTimeIntervalSinceReferenceDate:(NSTimeInterval)at {
    NSDate *d = [[NSDate alloc] init]; d->_at = at; return [d autorelease];
}
- (NSTimeInterval)timeIntervalSinceReferenceDate { return _at; }
@end

@interface MockTarget : NSObject
- (void)onTick:(id)sender;
@end

@implementation MockTarget
- (void)onTick:(id)sender {
    (void)sender;
}
- (void)dealloc {
    g_target_deallocs++;
    [super dealloc];
}
@end

typedef struct MockTimer {
    Class isa;
    int rc;
    Boolean valid;
    CFAbsoluteTime fireDate;
    CFTimeInterval interval;
    CFTimeInterval tolerance;
    CFRunLoopTimerCallBack callout;
    CFRunLoopTimerContext ctx;
} MockTimer;

static MockTimer *g_timers[32];
static int g_timers_n = 0;

static void reg_timer(MockTimer *t) {
    if (g_timers_n >= 32) mock_die("timer reg overflow");
    g_timers[g_timers_n++] = t;
}
static int is_timer(const void *p) {
    for (int i = 0; i < g_timers_n; i++) if (g_timers[i] == p) return 1;
    return 0;
}
static void unreg_timer(const void *p) {
    for (int i = 0; i < g_timers_n; i++) {
        if (g_timers[i] == p) { g_timers[i] = g_timers[--g_timers_n]; return; }
    }
}

@class __NSCFTimer;

static const void *_NSCFRetain(const void *info) { return info ? [(id)info retain] : NULL; }
static void _NSCFRelease(const void *info) { if (info) [(id)info release]; }

static CFRunLoopTimerRef CFRunLoopTimerCreate(CFAllocatorRef alloc, CFAbsoluteTime fireDate, CFTimeInterval interval, CFOptionFlags flags, CFIndex order, CFRunLoopTimerCallBack callout, CFRunLoopTimerContext *ctx) {
    (void)alloc; (void)flags; (void)order;
    if (isnan(interval)) mock_die("CFRunLoopTimerCreate(NaN interval)");
    MockTimer *t = (MockTimer *)class_createInstance(g_timer_class, sizeof(MockTimer));
    t->rc = 1;
    t->valid = true;
    t->fireDate = fireDate;
    t->interval = interval < 0.0 ? 0.0 : interval;
    t->tolerance = 0.0;
    t->callout = callout;
    g_last_interval_set = 1;
    g_last_interval = t->interval;
    if (ctx) {
        t->ctx = *ctx;
        if (ctx->retain) t->ctx.info = (void *)ctx->retain(ctx->info);
    }
    reg_timer(t);
    g_cf_live++;
    return (CFRunLoopTimerRef)t;
}

static void CFRunLoopTimerGetContext(CFRunLoopTimerRef rlt, CFRunLoopTimerContext *ctx) {
    MockTimer *t = (MockTimer *)rlt;
    if (!t || !is_timer(t)) mock_die("CFRunLoopTimerGetContext non-timer");
    if (ctx->version != 0) mock_die("CFRunLoopTimerGetContext version != 0");
    *ctx = t->ctx;
}

void *_CFRunLoopTimerCopyContextInfo(CFRunLoopTimerRef rlt) {
    if (!rlt) return NULL;
    MockTimer *t = (MockTimer *)rlt;
    if (!is_timer(t)) mock_die("_CFRunLoopTimerCopyContextInfo non-timer");
    if (!t->valid || !t->ctx.info) return NULL;
    return t->ctx.retain ? (void *)t->ctx.retain(t->ctx.info) : t->ctx.info;
}

static Boolean CFRunLoopTimerDoesRepeat(CFRunLoopTimerRef rlt) {
    if (!rlt || !is_timer(rlt)) mock_die("CFRunLoopTimerDoesRepeat non-timer");
    return ((MockTimer *)rlt)->interval > 0.0;
}
static Boolean CFRunLoopTimerIsValid(CFRunLoopTimerRef rlt) {
    if (!rlt || !is_timer(rlt)) mock_die("CFRunLoopTimerIsValid non-timer");
    return ((MockTimer *)rlt)->valid;
}
static void CFRunLoopTimerInvalidate(CFRunLoopTimerRef rlt) {
    MockTimer *t = (MockTimer *)rlt;
    if (!t || !is_timer(t)) mock_die("CFRunLoopTimerInvalidate non-timer");
    if (!t->valid) return;
    t->valid = false;
    void *info = t->ctx.info;
    t->ctx.info = NULL;
    if (t->ctx.release) t->ctx.release(info);
}
static void CFRunLoopTimerSetNextFireDate(CFRunLoopTimerRef rlt, CFAbsoluteTime fireDate) {
    if (!rlt || !is_timer(rlt)) mock_die("CFRunLoopTimerSetNextFireDate non-timer");
    ((MockTimer *)rlt)->fireDate = fireDate;
}
static CFAbsoluteTime CFRunLoopTimerGetNextFireDate(CFRunLoopTimerRef rlt) {
    if (!rlt || !is_timer(rlt)) mock_die("CFRunLoopTimerGetNextFireDate non-timer");
    return ((MockTimer *)rlt)->fireDate;
}
static CFTimeInterval CFRunLoopTimerGetInterval(CFRunLoopTimerRef rlt) {
    if (!rlt || !is_timer(rlt)) mock_die("CFRunLoopTimerGetInterval non-timer");
    return ((MockTimer *)rlt)->interval;
}
static CFTimeInterval CFRunLoopTimerGetTolerance(CFRunLoopTimerRef rlt) {
    if (!rlt || !is_timer(rlt)) mock_die("CFRunLoopTimerGetTolerance non-timer");
    return ((MockTimer *)rlt)->tolerance;
}
static void CFRunLoopTimerSetTolerance(CFRunLoopTimerRef rlt, CFTimeInterval tol) {
    if (!rlt || !is_timer(rlt)) mock_die("CFRunLoopTimerSetTolerance non-timer");
    ((MockTimer *)rlt)->tolerance = tol;
}

static NSUInteger CFGetRetainCount(CFTypeRef cf) {
    if (!is_timer(cf)) mock_die("CFGetRetainCount non-timer");
    return (NSUInteger)((MockTimer *)cf)->rc;
}
static Boolean _CFIsDeallocating(CFTypeRef cf) { (void)cf; return false; }
static CFTypeRef _CFTryRetain(CFTypeRef cf) { return CFRetain(cf); }
static CFTypeRef CFRetain(CFTypeRef cf) {
    if (!cf) mock_die("CFRetain(NULL)");
    if (!is_timer(cf)) mock_die("CFRetain non-timer");
    ((MockTimer *)cf)->rc++;
    return cf;
}
static void CFRelease(CFTypeRef cf) {
    if (!cf) mock_die("CFRelease(NULL)");
    if (!is_timer(cf)) mock_die("CFRelease non-timer");
    MockTimer *t = (MockTimer *)cf;
    if (--t->rc <= 0) {
        CFRunLoopTimerInvalidate((CFRunLoopTimerRef)t);
        unreg_timer(t);
        g_cf_live--;
        object_dispose((id)t);
    }
}
static NSUInteger CFHash(CFTypeRef cf) {
    if (!cf) mock_die("CFHash(NULL)");
    if (!is_timer(cf)) {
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
    if (!is_timer(a)) {
        if (++g_eq_depth > 8) mock_die("CFEqual recursion");
        BOOL r = [(id)a isEqual:(id)b];
        g_eq_depth--;
        return r ? true : false;
    }
    if (!is_timer(b)) {
        if (++g_eq_depth > 8) mock_die("CFEqual recursion");
        BOOL r = [(id)b isEqual:(id)a];
        g_eq_depth--;
        return r ? true : false;
    }
    return false;
}

#if __BLOCKS__
void *_NSConcreteGlobalBlock[32];
static void *mock_block_copy(const void *b) {
    if (!b) mock_die("Block_copy(NULL)");
    if (g_block_copy_fail) return NULL;
    g_block_copy_calls++;
    return (void *)b;
}
static void mock_block_release(const void *b) {
    if (!b) mock_die("Block_release(NULL)");
    g_block_release_calls++;
}
#endif

static void mock_msgSend(id target, SEL sel, id arg) {
    if (!target || !sel) mock_die("objc_msgSend(nil, NULL)");
    g_msg_calls++;
    g_target_rc_during_fire = ((NSObject *)target)->_rc;
    g_timer_rc_during_fire = ((MockTimer *)arg)->rc;
    g_info_rc_during_fire = ((MockTimer *)arg)->ctx.info ? ((NSObject *)((MockTimer *)arg)->ctx.info)->_rc : 0;
    if (g_invalidate_on_fire && arg) {
        CFRunLoopTimerInvalidate((CFRunLoopTimerRef)arg);
    }
}
