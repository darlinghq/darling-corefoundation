/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Host unit test harness for NSCache O(1) LRU eviction, single-lock paths, and bug fixes. */
#include "mock.h"
#include "nscache_body.inc"

@interface NSCache (BgTest)
- (BOOL)evictsObjectsWhenApplicationEntersBackground;
- (void)setEvictsObjectsWhenApplicationEntersBackground:(BOOL)evicts;
@end

static int g_pass = 0;
static int g_fail = 0;

static void check(int cond, const char *name)
{
    if (cond) g_pass++;
    else { g_fail++; printf("FAIL: %s\n", name); }
}

@interface TestDiscardable : NSObject <NSDiscardableContent> {
@public
    NSCache *cache;
    int discards;
    BOOL discarded;
    BOOL pinned;
    BOOL reenter;
    BOOL inside;
    id seenOnQuery;
}
@end

@implementation TestDiscardable
- (BOOL)conformsToProtocol:(Protocol *)proto { (void)proto; return YES; }
- (BOOL)beginContentAccess { return !discarded; }
- (void)endContentAccess {}
- (void)discardContentIfPossible {
    discards++;
    if (!pinned) discarded = YES;
    if (reenter && !inside && cache) {
        inside = YES;
        (void)[cache objectForKey:@"reenter"];
        [cache setObject:@"added-by-discard" forKey:@"added" cost:1];
        inside = NO;
    }
}
- (BOOL)isContentDiscarded {
    if (reenter && !inside && cache) {
        inside = YES;
        seenOnQuery = [cache objectForKey:@"other"];
        [cache setObject:@"added-by-query" forKey:@"added" cost:0];
        inside = NO;
    }
    return discarded;
}
@end

@interface TestDelegate : NSObject <NSCacheDelegate> {
@public
    int evictions;
    id lastEvicted;
    id evictedList[16];
    BOOL reenterAdd;
    BOOL addedOnce;
    BOOL clearSelf;
    NSCache *releaseVictim;
}
@end

@implementation TestDelegate
- (void)cache:(NSCache *)c willEvictObject:(id)obj {
    if (evictions < 16) evictedList[evictions] = obj;
    evictions++;
    lastEvicted = obj;
    if (reenterAdd && !addedOnce) {
        addedOnce = YES;
        [c setObject:@"probe" forKey:@"probe" cost:0];
    }
    if (clearSelf) {
        clearSelf = NO;
        [c setDelegate:nil];
    }
    if (releaseVictim != nil) {
        NSCache *v = releaseVictim;
        releaseVictim = nil;
        [v release];
    }
}
@end

@interface ReentrantDeallocObj : NSObject {
@public
    NSCache *cache;
    BOOL reentered;
}
@end

@implementation ReentrantDeallocObj
- (void)dealloc {
    if (cache != nil) {
        reentered = YES;
        (void)[cache objectForKey:@"x"];
    }
    [super dealloc];
}
@end

static void test_lru_and_steady_state(void)
{
    NSCache *c = [[NSCache alloc] init];
    [c setCountLimit:3];
    [c setObject:@"v1" forKey:@"k1"];
    [c setObject:@"v2" forKey:@"k2"];
    [c setObject:@"v3" forKey:@"k3"];
    /* Touch k1 so LRU order (MRU -> LRU) is k1, k3, k2. */
    check([[c objectForKey:@"k1"] isEqual:@"v1"], "LRU hit k1");
    [c setObject:@"v4" forKey:@"k4"];
    check([c objectForKey:@"k2"] == nil, "LRU evicted oldest untouched k2");
    check([[c objectForKey:@"k1"] isEqual:@"v1"] && [[c objectForKey:@"k3"] isEqual:@"v3"] &&
          [[c objectForKey:@"k4"] isEqual:@"v4"], "LRU kept k1, k3, k4");
    [c release];

    /* Steady-state 1000 inserts at countLimit=32 and totalCostLimit=320 */
    c = [[NSCache alloc] init];
    [c setCountLimit:32];
    [c setTotalCostLimit:320];
    MockHeapString *keys[1000];
    for (int i = 0; i < 1000; i++) {
        char buf[16];
        snprintf(buf, sizeof(buf), "k%d", i);
        keys[i] = [MockHeapString stringWithCString:buf];
    }
    reset_counters();
    for (int i = 0; i < 1000; i++) {
        [c setObject:@"val" forKey:keys[i] cost:10];
    }
    check(g_mallocs == 0, "1000 steady-state inserts zero mallocs");
    check(g_get_keys_values_calls == 0, "1000 steady-state inserts zero CFDictionaryGetKeysAndValues");
    check(g_spinlock_locks == 1000, "1000 steady-state inserts exactly 1 lock per insert");

    /* objectForKey: hit on non-discardable object takes 1 lock and 0 mallocs */
    reset_counters();
    id hit = [c objectForKey:keys[999]];
    check([hit isEqual:@"val"] && g_spinlock_locks == 1 && g_mallocs == 0,
          "objectForKey non-discardable hit 1 lock zero malloc");

    /* removeAllObjects without delegate: zero mallocs, zero GetKeysAndValues */
    reset_counters();
    [c removeAllObjects];
    check(g_mallocs == 0 && g_get_keys_values_calls == 0, "removeAllObjects zero malloc and zero GetKeysAndValues");
    check([c objectForKey:keys[999]] == nil, "removeAllObjects cleared entries");

    for (int i = 0; i < 1000; i++) [keys[i] release];
    [c release];
}

static void test_replace_and_too_dear(void)
{
    /* Count limit: replacing a key never evicts another one */
    NSCache *counted = [[NSCache alloc] init];
    [counted setCountLimit:2];
    [counted setObject:@"a0" forKey:@"a"];
    [counted setObject:@"b0" forKey:@"b"];
    [counted setObject:@"a1" forKey:@"a"];
    [counted setObject:@"b1" forKey:@"b"];
    check([[counted objectForKey:@"a"] isEqual:@"a1"] && [[counted objectForKey:@"b"] isEqual:@"b1"],
          "replace at count limit keeps both keys");
    [counted setObject:@"c" forKey:@"c"];
    int kept = ([counted objectForKey:@"a"] != nil) + ([counted objectForKey:@"b"] != nil) + ([counted objectForKey:@"c"] != nil);
    check(kept == 2 && [counted objectForKey:@"c"] != nil, "new key at count limit evicts down to 2");
    [counted release];

    /* Cost limit: replacing same cost fits; dearer replacement trims to fit */
    NSCache *priced = [[NSCache alloc] init];
    [priced setTotalCostLimit:100];
    [priced setObject:@"a" forKey:@"a" cost:60];
    [priced setObject:@"b" forKey:@"b" cost:40];
    [priced setObject:@"a2" forKey:@"a" cost:60];
    [priced setObject:@"b2" forKey:@"b" cost:40];
    check([[priced objectForKey:@"a"] isEqual:@"a2"] && [[priced objectForKey:@"b"] isEqual:@"b2"],
          "replace same cost evicts nothing");
    [priced setObject:@"a3" forKey:@"a" cost:10];
    [priced setObject:@"c" forKey:@"c" cost:50];
    check([priced objectForKey:@"a"] && [priced objectForKey:@"b"] && [priced objectForKey:@"c"],
          "cheaper replacement frees cost");
    [priced release];

    /* Too dear object clears existing entries and is not kept (matches trim-incoming-object) */
    NSCache *huge = [[NSCache alloc] init];
    [huge setTotalCostLimit:100];
    [huge setObject:@"old" forKey:@"a" cost:60];
    [huge setObject:@"too dear" forKey:@"a" cost:150];
    check([huge objectForKey:@"a"] == nil, "too dear replacement removes old key and is not stored");
    [huge setObject:@"x" forKey:@"x" cost:50];
    [huge setObject:@"y" forKey:@"y" cost:50];
    check([huge objectForKey:@"x"] && [huge objectForKey:@"y"], "removed old cost not counted");
    [huge removeObjectForKey:@"a"];
    [huge setObject:@"z" forKey:@"z" cost:1];
    int held = ([huge objectForKey:@"x"] != nil) + ([huge objectForKey:@"y"] != nil);
    check(held == 1 && [huge objectForKey:@"z"], "removing absent key leaves cost exact");
    [huge release];

    /* Trim does not leave incoming cost visible to delegate callback */
    TestDelegate *del = [[TestDelegate alloc] init];
    del->reenterAdd = YES;
    NSCache *watched = [[NSCache alloc] init];
    [watched setDelegate:del];
    [watched setTotalCostLimit:100];
    [watched setObject:@"a" forKey:@"a" cost:30];
    [watched setObject:@"b" forKey:@"b" cost:30];
    [watched setObject:@"c" forKey:@"c" cost:30];
    [watched setObject:@"d" forKey:@"d" cost:30];
    check(del->evictions == 1 && [[watched objectForKey:@"probe"] isEqual:@"probe"],
          "delegate add during trim sees exact cost and evicts nothing extra");
    [watched setDelegate:nil];
    [watched release];
    [del release];
}

#include "harness-extra.inc"

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    alarm(5);
    NSInvalidArgumentException = @"NSInvalidArgumentException";
    (void)[NSNotificationCenter defaultCenter];
    long baseObjs = g_live_objs;
    reset_counters();
    test_lru_and_steady_state();
    test_replace_and_too_dear();
    test_discardable_and_delegate();
    test_lifecycle_and_safety();
    check(g_live_objs == baseObjs, "no leaked Objective-C objects");
    check(g_live_copies == 0, "no leaked _cacheName copies");
    check(g_deadlocks == 0, "no spinlock deadlocks");
    check(g_dead_messages == 0, "no unrecognized selectors");
    check(g_live_mallocs == 0, "no leaked mallocs");
    printf("PASS=%d FAIL=%d mallocs=%ld live_mallocs=%ld live_copies=%ld gkv=%ld deadlocks=%ld dead_msgs=%ld\n",
           g_pass, g_fail, g_mallocs, g_live_mallocs, g_live_copies, g_get_keys_values_calls, g_deadlocks, g_dead_messages);
    return g_fail ? 1 : 0;
}
