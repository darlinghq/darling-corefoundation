/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Host unit test harness for NSDate.m fixes and formatter caching. */
#include "mock.h"
#include "nsdate_body.inc"

@interface CountingDate : NSDate { @public NSTimeInterval _t; long _reads; }
@end
@implementation CountingDate
- (id)initWithTimeIntervalSinceReferenceDate:(NSTimeInterval)ti { _t = ti; return self; }
- (NSTimeInterval)timeIntervalSinceReferenceDate { _reads++; return _t; }
@end

static int g_pass = 0, g_fail = 0;
static void check(int cond, const char *name) {
    if (cond) g_pass++;
    else { g_fail++; printf("FAIL: %s\n", name); }
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);

    /* 1. isEqualToDate:nil must be NO even for epoch (0.0) */
    NSDate *epoch = [[NSDate alloc] initWithTimeIntervalSinceReferenceDate:0.0];
    NSDate *negZero = [[NSDate alloc] initWithTimeIntervalSinceReferenceDate:-0.0];
    check(![epoch isEqualToDate:nil] && ![epoch isEqual:nil], "epoch isEqualToDate:nil is NO");
    check([epoch isEqualToDate:negZero], "+0.0 equals -0.0");

    /* 2. hash: -0.0 == +0.0, sub-second distinct, negative/NaN/Inf safe (no UBSan) */
    check([epoch hash] == [negZero hash], "-0.0 and +0.0 share hash");
    NSDate *d1 = [[NSDate alloc] initWithTimeIntervalSinceReferenceDate:1.25];
    NSDate *d2 = [[NSDate alloc] initWithTimeIntervalSinceReferenceDate:1.75];
    check([d1 hash] != [d2 hash], "sub-second dates have distinct hashes");
    NSDate *past = [NSDate distantPast];
    NSDate *fut = [NSDate distantFuture];
    NSDate *nanD = [[NSDate alloc] initWithTimeIntervalSinceReferenceDate:NAN];
    NSDate *infD = [[NSDate alloc] initWithTimeIntervalSinceReferenceDate:INFINITY];
    NSDate *ninfD = [[NSDate alloc] initWithTimeIntervalSinceReferenceDate:-INFINITY];
    check([past hash] != [fut hash], "distantPast and distantFuture hashes differ");
    check([nanD hash] == [nanD hash] && [infD hash] != [ninfD hash], "NaN and +/-Inf hashes safe");

    /* 3. earlierDate:/laterDate: read timeIntervalSinceReferenceDate once each */
    CountingDate *c1 = [[CountingDate alloc] init]; c1->_t = 10.0;
    CountingDate *c2 = [[CountingDate alloc] init]; c2->_t = 20.0;
    check([c1 earlierDate:c2] == c1 && c1->_reads == 1 && c2->_reads == 1,
          "earlierDate reads each date once");
    c1->_reads = 0; c2->_reads = 0;
    check([c1 laterDate:c2] == c2 && c1->_reads == 1 && c2->_reads == 1,
          "laterDate reads each date once");
    [c1 release]; [c2 release];

    /* 4. Custom locale on first call must NOT poison primary cache */
    reset_counters();
    NSObject *customFr = make_loc("fr_FR");
    NSString *sFr = [epoch descriptionWithLocale:customFr];
    check(sFr && strcmp([sFr UTF8String], "fmt:fr_FR:0") == 0, "custom locale formats with fr_FR");
    check(g_fmt_creates == 1 && g_fmt_live == 0 && g_tz_live == 0,
          "custom locale does not poison cache or leak formatter");

    /* 5. Repeated [date description] with fresh CFLocaleCopyCurrent() hits cached formatter */
    reset_counters();
    g_current_loc_id = "en_US";
    g_return_fresh_current = 1;
    NSString *s1 = [epoch description];
    NSString *s2 = [epoch descriptionWithLocale:nil];
    NSString *s3 = [d1 description];
    check(s1 && s2 && s3 && strcmp([s1 UTF8String], "fmt:en_US:0") == 0 &&
          strcmp([s3 UTF8String], "fmt:en_US:1") == 0 &&
          g_fmt_creates == 1 && g_format_calls == 3 && g_fmt_live == 1 && g_tz_live == 0,
          "description hits cached formatter despite fresh CFLocaleCopyCurrent()");

    /* 6. Current locale change refreshes cache cleanly without leaking old formatter */
    reset_counters();
    g_current_loc_id = "de_DE";
    NSString *sDe = [epoch description];
    NSString *sDe2 = [epoch description];
    check(sDe && sDe2 && strcmp([sDe UTF8String], "fmt:de_DE:0") == 0 &&
          g_fmt_creates == 1 && g_fmt_releases == 1 && g_fmt_live == 1 && g_tz_live == 0,
          "current locale change swaps cached formatter cleanly");

    /* 7. Custom locale never falsely hits cached current formatter (protects overrides/prefs) */
    reset_counters();
    NSObject *deLoc = make_loc("de_DE");
    NSString *sDe3 = [epoch descriptionWithLocale:deLoc];
    check(sDe3 && strcmp([sDe3 UTF8String], "fmt:de_DE:0") == 0 && g_fmt_creates == 1 && g_fmt_live == 1,
          "custom locale formats with its own formatter without touching primary cache");
    NSString *sFr2 = [epoch descriptionWithLocale:customFr];
    check(sFr2 && strcmp([sFr2 UTF8String], "fmt:fr_FR:0") == 0 && g_fmt_creates == 2 && g_fmt_live == 1,
          "non-matching custom locale leaves primary cache intact");
    reset_counters();
    NSString *sDe4 = [epoch description];
    check(sDe4 && strcmp([sDe4 UTF8String], "fmt:de_DE:0") == 0 && g_fmt_creates == 0,
          "primary cache still intact after custom locale call");

    /* 8. Non-CFLocale object (including MockConstString) falls back to current locale cleanly */
    reset_counters();
    NSString *sNonLoc = [epoch descriptionWithLocale:@"not-a-locale"];
    check(sNonLoc && strcmp([sNonLoc UTF8String], "fmt:de_DE:0") == 0 && g_fmt_creates == 0,
          "non-CFLocale falls back to current cached formatter");
    check(![epoch isEqual:@"not-a-date"], "isEqual: with non-NSDate returns NO");

    /* 9. NULL formatter / NULL tz / NULL current locale / NULL formatted string fail cleanly */
    reset_counters();
    g_current_loc_id = "ja_JP";
    g_return_null_fmt = 1;
    check([epoch description] == nil && g_fmt_creates == 1 && g_fmt_live == 1,
          "NULL formatter calls create once and preserves prior cache");
    reset_counters();
    g_return_null_tz = 1;
    check([epoch description] == nil && g_fmt_creates == 1 && g_fmt_live == 1 && g_tz_live == 0,
          "NULL timezone fails loud without leaking formatter or overwriting cache");
    reset_counters();
    g_return_null_loc = 1;
    check([epoch description] == nil && g_fmt_creates == 0,
          "NULL CFLocaleCopyCurrent returns nil safely");
    reset_counters();
    g_current_loc_id = "de_DE";
    g_return_null_fmt_str = 1;
    check([epoch description] == nil && g_fmt_creates == 0,
          "NULL formatted string returns nil safely");

    /* 10. All temporary locales released (only cachedLoc + customFr + deLoc live) */
    [customFr release];
    [deLoc release];
    [epoch release]; [negZero release]; [d1 release]; [d2 release];
    [nanD release]; [infD release]; [ninfD release];
    check(g_loc_live == 1 && g_tz_live == 0 && g_dead_messages == 0,
          "exact locale/tz ownership and 0 unrecognized selectors");

    printf("PASS=%d FAIL=%d fmt_creates=%ld fmt_live=%ld loc_live=%ld tz_live=%ld dead_msgs=%ld\n",
           g_pass, g_fail, g_fmt_creates, g_fmt_live, g_loc_live, g_tz_live, g_dead_messages);
    return g_fail ? 1 : 0;
}
