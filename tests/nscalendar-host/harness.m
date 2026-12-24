// SPDX-License-Identifier: GPL-3.0-or-later
#include "mock_objc.inc"
#include "nscalendar_body.inc"

static int g_pass = 0, g_fail = 0;
static void check(int cond, const char *name) {
    if (cond) g_pass++;
    else { g_fail++; fprintf(stderr, "FAIL: %s\n", name); }
}

int main(void) {
    /* 1. _NSPlaceholderCalendar retain/release/dealloc do not crash CFRelease */
    NSCalendar *ph = [NSCalendar alloc];
    [ph retain];
    [ph release];
    [ph release];
    check([ph retainCount] == (NSUInteger)-1 && [ph _tryRetain] == YES && [ph _isDeallocating] == NO,
          "placeholder calendar uses SINGLETON_RR safely");

    /* 2. initWithCalendarIdentifier:nil returns nil without calling CF */
    check([(id)[NSCalendar alloc] initWithCalendarIdentifier:nil] == nil, "initWithCalendarIdentifier:nil returns nil");

    __NSCFCalendar *cal = [(id)[NSCalendar alloc] initWithCalendarIdentifier:@"gregorian"];
    check(cal != nil, "gregorian calendar created");

    /* 3. Signed nanosecond/millisecond conversion (no unsigned wrap) */
    NSDate *now = [NSDate dateWithTimeIntervalSinceReferenceDate:100.0];
    NSDateComponents *negNs = [[[NSDateComponents alloc] init] autorelease];
    [negNs setNanosecond:-500000000L];
    g_add_calls = 0;
    (void)[cal dateByAddingComponents:negNs toDate:now options:0];
    check(g_add_calls == 1 && g_last_add_count == 1 && g_last_add_ms == -500 && strcmp(g_last_add_fmt, "S") == 0,
          "negative nanosecond converts to signed -500 ms with format S");

    g_decomp_ms = -500;
    NSDateComponents *dc = [cal components:NSCalendarUnitNanosecond fromDate:now];
    check([dc nanosecond] == -500000000L, "negative ms converts to signed -500000000 ns");

    /* 4. Empty NSDateComponents skips _CFCalendarAddComponentsV */
    NSDateComponents *empty = [[[NSDateComponents alloc] init] autorelease];
    g_add_calls = 0;
    NSDate *same = [cal dateByAddingComponents:empty toDate:now options:0];
    check(same != nil && [same timeIntervalSinceReferenceDate] == 100.0 && g_add_calls == 0,
          "empty dateByAddingComponents skips CF call");

    /* 5. rangeOfUnit: / ordinalityOfUnit: nil date, success with tip, and failed CF leave *datep intact */
    NSDate *sentinel = [NSDate dateWithTimeIntervalSinceReferenceDate:999.0];
    NSDate *outDate = sentinel;
    NSTimeInterval outTip = -1.0;
    check([cal rangeOfUnit:NSCalendarUnitDay startDate:&outDate interval:&outTip forDate:nil] == NO && outDate == sentinel && outTip == -1.0,
          "rangeOfUnit nil date returns NO without clobbering *datep or *tip");
    check([cal rangeOfUnit:NSCalendarUnitDay startDate:&outDate interval:&outTip forDate:now] == YES &&
          [outDate timeIntervalSinceReferenceDate] == 100.0 && outTip == 86400.0,
          "rangeOfUnit success writes *datep and *tip");
    outDate = sentinel;
    outTip = -1.0;
    g_range_fail = 1;
    check([cal rangeOfUnit:NSCalendarUnitDay startDate:&outDate interval:&outTip forDate:now] == NO && outDate == sentinel && outTip == -1.0,
          "rangeOfUnit failed CF does not clobber *datep or *tip");
    g_range_fail = 0;
    check([cal ordinalityOfUnit:NSCalendarUnitDay inUnit:NSCalendarUnitMonth forDate:nil] == NSNotFound,
          "ordinalityOfUnit nil date returns NSNotFound");
    NSRange nr = [cal rangeOfUnit:NSCalendarUnitDay inUnit:NSCalendarUnitMonth forDate:nil];
    check(nr.location == NSNotFound && nr.length == 0, "rangeOfUnit:inUnit nil date returns {NSNotFound, 0}");

    /* 6. setLocale:nil falls back to CFLocaleCopyCurrent and releases copy; non-nil & NULL copy safe */
    int liveBefore = g_cf_live;
    g_locale_set_calls = 0;
    [cal setLocale:nil];
    check(g_locale_set_calls == 1 && g_cf_live == liveBefore, "setLocale:nil uses CFLocaleCopyCurrent and releases it");
    NSLocale *validLoc = [[[NSLocale alloc] init] autorelease];
    g_locale_set_calls = 0;
    [cal setLocale:validLoc];
    check(g_locale_set_calls == 1 && g_cf_live == liveBefore, "setLocale: non-nil forwards directly");
    g_locale_set_calls = 0;
    g_fail_cur_loc = 1;
    [cal setLocale:nil];
    g_fail_cur_loc = 0;
    check(g_locale_set_calls == 0 && g_cf_live == liveBefore, "setLocale:nil handles NULL CFLocaleCopyCurrent");

    /* 7. initWithCoder: validates identifier/locale/timeZone types and applies valid ones */
    NSCoder *coder = [[[NSCoder alloc] init] autorelease];
    g_coder_ident = nil;
    check([(id)[NSCalendar alloc] initWithCoder:coder] == nil, "initWithCoder rejects nil identifier");
    g_coder_ident = [[[NSDate alloc] init] autorelease];
    check([(id)[NSCalendar alloc] initWithCoder:coder] == nil, "initWithCoder rejects non-NSString identifier");
    g_coder_ident = @"gregorian";
    g_coder_loc = @"not-a-locale";
    g_coder_tz = @"not-a-tz";
    g_locale_set_calls = 0;
    g_tz_set_calls = 0;
    NSCalendar *dec = [(id)[NSCalendar alloc] initWithCoder:coder];
    check(dec != nil && g_locale_set_calls == 0 && g_tz_set_calls == 0,
          "initWithCoder skips non-NSLocale/non-NSTimeZone objects");
    [dec release];
    g_coder_ident = [[[NSString alloc] initWithUTF8String:"gregorian"] autorelease];
    g_coder_loc = validLoc;
    g_coder_tz = [[[NSTimeZone alloc] init] autorelease];
    g_locale_set_calls = 0;
    g_tz_set_calls = 0;
    dec = [(id)[NSCalendar alloc] initWithCoder:coder];
    check(dec != nil && g_locale_set_calls == 1 && g_tz_set_calls == 1,
          "initWithCoder accepts heap NSString and applies valid NSLocale/NSTimeZone");
    [dec release];

    /* 8. copyWithZone: guards NULL ident/copy/locale/timeZone and copies valid locale/timeZone */
    g_fail_get_ident = 1;
    check([cal copyWithZone:NULL] == nil, "copyWithZone guards NULL identifier");
    g_fail_get_ident = 0;
    g_fail_copy_cal = 1;
    check([cal copyWithZone:NULL] == nil, "copyWithZone guards NULL copy");
    g_fail_copy_cal = 0;
    g_fail_copy_loc = 1;
    g_fail_copy_tz = 1;
    g_locale_set_calls = 0;
    g_tz_set_calls = 0;
    NSCalendar *cp = [cal copyWithZone:NULL];
    check(cp != nil && g_locale_set_calls == 0 && g_tz_set_calls == 0, "copyWithZone guards NULL locale and timeZone");
    [cp release];
    g_fail_copy_loc = 0;
    g_fail_copy_tz = 0;
    g_locale_set_calls = 0;
    g_tz_set_calls = 0;
    cp = [cal copyWithZone:NULL];
    check(cp != nil && g_locale_set_calls == 1 && g_tz_set_calls == 1, "copyWithZone copies valid locale and timeZone");
    [cp release];

    /* 9. isEqual: self/nil fast paths, distinct calendars via CFEqual, and placeholder safety */
    g_cfequal_calls = 0;
    check([cal isEqual:cal] == YES && [cal isEqual:nil] == NO && g_cfequal_calls == 0,
          "isEqual handles self and nil without calling CFEqual");
    __NSCFCalendar *cal2 = [(id)[NSCalendar alloc] initWithCalendarIdentifier:@"gregorian"];
    g_cfequal_calls = 0;
    check([cal isEqual:cal2] == NO && g_cfequal_calls == 1, "isEqual dispatches distinct calendars to CFEqual");
    [cal2 release];
    check([cal isEqual:ph] == NO && [ph isEqual:cal] == NO && [ph isEqual:ph] == YES &&
          [ph hash] == (NSUInteger)(uintptr_t)ph,
          "placeholder isEqual: and hash do not recurse through CF");

    [cal release];
    mock_drain_pool();
    check(g_cf_live == 0, "no leaked CF objects");
    printf("PASS=%d FAIL=%d cf_live=%d\n", g_pass, g_fail, g_cf_live);
    return g_fail ? 1 : 0;
}
