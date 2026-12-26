// SPDX-License-Identifier: GPL-3.0-or-later
#include "mock_objc.inc"
#include "nstimer_body.inc"

static int g_pass = 0, g_fail = 0;
static void check(int cond, const char *name) {
    if (cond) g_pass++;
    else { g_fail++; fprintf(stderr, "FAIL: %s\n", name); }
}

int main(void) {
    g_timer_class = [__NSCFTimer class];
    /* 1. _NSPlaceholderTimer inherits from NSTimer (not __NSCFTimer) and uses SINGLETON_RR */
    id ph = [__NSCFTimer alloc];
    check([ph isKindOfClass:[NSTimer class]] && ![ph isKindOfClass:[__NSCFTimer class]],
          "placeholder timer inherits from NSTimer, not __NSCFTimer");
    [ph retain];
    [ph release];
    [ph release];
    check([ph retainCount] == (NSUInteger)-1 && [ph _tryRetain] == YES && [ph _isDeallocating] == NO,
          "placeholder timer uses SINGLETON_RR safely");
    check([ph isEqual:ph] == YES && [ph isEqual:nil] == NO && [ph hash] == (NSUInteger)(uintptr_t)ph,
          "placeholder timer isEqual:/hash safe");
    check([(id)[__NSCFTimer alloc] init] == nil, "placeholder init returns nil");

    NSDate *now = [NSDate dateWithTimeIntervalSinceReferenceDate:100.0];
    MockTarget *target = [[MockTarget alloc] init];
    NSString *ui = [[NSString alloc] initWithUTF8String:"payload"];

    /* 2. Target/selector timer: NaN & edge interval clamping, userInfo, fire retains */
    const NSTimeInterval clampInputs[] = { 0.0, -0.0, -5.0, -INFINITY, NAN };
    for (int i = 0; i < 5; i++) {
        g_last_interval_set = 0;
        id tc = [(id)[__NSCFTimer alloc] initWithFireDate:now interval:clampInputs[i] target:target selector:@selector(onTick:) userInfo:nil repeats:YES];
        check(tc != nil && g_last_interval_set == 1 && g_last_interval == 0.0001, "repeating non-positive/NaN interval clamps");
        [tc release];
    }
    id tInf = [(id)[__NSCFTimer alloc] initWithFireDate:now interval:INFINITY target:target selector:@selector(onTick:) userInfo:nil repeats:YES];
    check(tInf != nil && isinf(g_last_interval) && g_last_interval > 0.0, "repeating +INFINITY preserved");
    [tInf release];

    id t1 = [(id)[__NSCFTimer alloc] initWithFireDate:now interval:NAN target:target selector:@selector(onTick:) userInfo:ui repeats:YES];
    check([t1 userInfo] == ui, "userInfo returns object while valid");
    check([t1 isEqual:t1] == YES && [t1 isEqual:nil] == NO && [t1 isEqual:ph] == NO && [ph isEqual:t1] == NO,
          "timer isEqual: handles self, nil, and placeholder without recursion");

    g_msg_calls = 0;
    g_target_rc_during_fire = 0;
    g_timer_rc_during_fire = 0;
    g_info_rc_during_fire = 0;
    g_invalidate_on_fire = 1;
    [t1 fire];
    g_invalidate_on_fire = 0;
    check(g_msg_calls == 1 && g_target_rc_during_fire >= 3 && g_timer_rc_during_fire >= 2 && g_info_rc_during_fire >= 2,
          "fire retains self, target (rc>=3), and timerInfo (rc>=2) across invalidating callback");
    check([t1 isValid] == NO, "timer invalidated during fire callback");
    check([t1 userInfo] == nil, "userInfo returns nil after invalidate");
    g_msg_calls = 0;
    [t1 fire];
    check(g_msg_calls == 0, "fire on invalidated timer is a safe no-op");

    /* 3. Non-repeating timer, CFEqual, and __NSFireTimer non-NULL target + invalidated skip */
    id t2 = [(id)[__NSCFTimer alloc] initWithFireDate:now interval:5.0 target:target selector:@selector(onTick:) userInfo:nil repeats:NO];
    g_cfequal_calls = 0;
    check([t1 isEqual:t2] == NO && g_cfequal_calls == 1, "distinct timers compare via CFEqual");
    g_msg_calls = 0;
    CFRunLoopTimerContext ctx2 = {0};
    CFRunLoopTimerGetContext((CFRunLoopTimerRef)t2, &ctx2);
    _NSTimerInfo *info2 = [(_NSTimerInfo *)ctx2.info retain];
    __NSFireTimer(t2, info2);
    check(g_msg_calls == 1 && [t2 isValid] == NO, "__NSFireTimer fires non-repeating target timer and invalidates");
    g_msg_calls = 0;
    __NSFireTimer(t2, info2);
    check(g_msg_calls == 0, "__NSFireTimer skips invalidated timer");
    [info2 release];

    /* 4. Valid timer with NULL ctx.info, nil target alone, and NULL selector alone */
    id tNullInfo = [(id)[__NSCFTimer alloc] initWithFireDate:now interval:1.0 target:target selector:@selector(onTick:) userInfo:nil repeats:NO];
    _NSTimerInfo *oldInfo = (_NSTimerInfo *)((MockTimer *)tNullInfo)->ctx.info;
    ((MockTimer *)tNullInfo)->ctx.info = NULL;
    [tNullInfo fire];
    check([tNullInfo isValid] == YES, "fire with valid timer and NULL ctx.info is safe no-op");
    ((MockTimer *)tNullInfo)->ctx.info = oldInfo;
    [tNullInfo release];

    id tNilT = [(id)[__NSCFTimer alloc] initWithFireDate:now interval:1.0 target:nil selector:@selector(onTick:) userInfo:nil repeats:NO];
    g_msg_calls = 0;
    [tNilT fire];
    check(g_msg_calls == 0 && [tNilT isValid] == NO, "nil target with non-NULL selector does not crash");
    [tNilT release];

    id tNilS = [(id)[__NSCFTimer alloc] initWithFireDate:now interval:1.0 target:target selector:NULL userInfo:nil repeats:NO];
    g_msg_calls = 0;
    [tNilS fire];
    check(g_msg_calls == 0 && [tNilS isValid] == NO, "non-nil target with NULL selector does not crash");
    [tNilS release];

    __NSFireTimer(nil, NULL);
    check(1, "__NSFireTimer NULL info returns safely");
    [t1 release];
    [t2 release];

#if __BLOCKS__
    /* 5. Block timer: _NSTimerInfo NULL, Block_copy failure, direct fire, __NSFireTimer block, no leak */
    check([[_NSTimerInfo alloc] initWithBlock:NULL] == nil, "_NSTimerInfo initWithBlock:NULL returns nil");
    check([(id)[__NSCFTimer alloc] initWithFireDate:now interval:1.0 repeats:NO block:NULL] == nil,
          "block timer rejects NULL block");
    g_block_copy_fail = 1;
    check([(id)[__NSCFTimer alloc] initWithFireDate:now interval:1.0 repeats:NO block:^(NSTimer *tm){ (void)tm; }] == nil,
          "block timer handles Block_copy returning NULL");
    g_block_copy_fail = 0;

    g_block_fired = 0;
    g_block_copy_calls = 0;
    g_block_release_calls = 0;
    g_last_interval_set = 0;
    id tb = [(id)[__NSCFTimer alloc] initWithFireDate:now interval:NAN repeats:YES block:^(NSTimer *tm) {
        (void)tm;
        g_block_fired++;
    }];
    check(tb != nil && g_last_interval_set == 1 && g_last_interval == 0.0001 && g_block_copy_calls == 1,
          "block timer clamps NaN interval and copies block");
    [tb fire];
    check(g_block_fired == 1 && [tb isValid] == YES, "direct fire invokes block on repeating block timer");
    CFRunLoopTimerContext ctxb = {0};
    CFRunLoopTimerGetContext((CFRunLoopTimerRef)tb, &ctxb);
    _NSTimerInfo *infob = [(_NSTimerInfo *)ctxb.info retain];
    __NSFireTimer(tb, infob);
    check(g_block_fired == 2, "__NSFireTimer invokes block on valid block timer");
    [tb invalidate];
    __NSFireTimer(tb, infob);
    check(g_block_fired == 2, "__NSFireTimer skips invalidated block timer");
    [infob release];
    [tb release];
    check(g_block_release_calls == 1, "block timer releases copied block once");

    g_block_fired = 0;
    id tbOne = [(id)[__NSCFTimer alloc] initWithFireDate:now interval:1.0 repeats:NO block:^(NSTimer *tm) {
        (void)tm;
        g_block_fired++;
    }];
    [tbOne fire];
    check(g_block_fired == 1 && [tbOne isValid] == NO, "non-repeating block timer fires and invalidates");
    [tbOne release];
#endif

    [target release];
    [ui release];
    mock_drain_pool();
    check(g_cf_live == 0 && g_target_deallocs == 1, "no leaked CF timers or targets");
    printf("PASS=%d FAIL=%d cf_live=%d\n", g_pass, g_fail, g_cf_live);
    return g_fail ? 1 : 0;
}
