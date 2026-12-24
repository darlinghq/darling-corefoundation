/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Discardable, delegate, lifecycle, re-entrancy, and overflow tests for NSCache host harness. */

static void test_discardable_and_delegate(void)
{
    /* Too dear object calls delegate outside lock */
    NSCache *c = [[NSCache alloc] init];
    TestDelegate *del = [[TestDelegate alloc] init];
    del->reenterAdd = YES;
    [c setDelegate:del];
    [c setTotalCostLimit:100];
    [c setObject:@"dear" forKey:@"dear" cost:1000];
    check(del->evictions == 1 && [del->lastEvicted isEqual:@"dear"] &&
          [[c objectForKey:@"probe"] isEqual:@"probe"] && [c objectForKey:@"dear"] == nil,
          "too dear delegate runs outside lock");
    [c setDelegate:nil];
    [c release];
    [del release];

    /* Too dear discardable content discarded outside lock */
    c = [[NSCache alloc] init];
    [c setTotalCostLimit:100];
    TestDiscardable *td = [[TestDiscardable alloc] init];
    td->cache = c; td->reenter = YES;
    [c setObject:td forKey:@"dc" cost:1000];
    check(td->discards == 1 && [[c objectForKey:@"added"] isEqual:@"added-by-discard"] &&
          [c objectForKey:@"dc"] == nil, "too dear discardable runs outside lock");
    [td release];
    [c release];

    /* Replaced discardable content discarded outside lock */
    c = [[NSCache alloc] init];
    [c setEvictsObjectsWithDiscardedContent:NO];
    TestDiscardable *oldD = [[TestDiscardable alloc] init];
    TestDiscardable *newD = [[TestDiscardable alloc] init];
    oldD->cache = c; oldD->reenter = YES;
    [c setObject:oldD forKey:@"k" cost:0];
    [c setObject:newD forKey:@"k" cost:0];
    id gotNewD = [c objectForKey:@"k"];
    check(oldD->discards == 1 && [[c objectForKey:@"added"] isEqual:@"added-by-discard"] &&
          gotNewD == newD, "replaced discardable runs outside lock");
    [gotNewD release];
    [oldD release];
    [newD release];
    [c release];

    /* Discarded content evicted lazily on lookup outside lock */
    c = [[NSCache alloc] init];
    TestDiscardable *gone = [[TestDiscardable alloc] init];
    gone->cache = c; gone->discarded = YES;
    [c setObject:gone forKey:@"gone" cost:0];
    [c setObject:@"other" forKey:@"other" cost:0];
    check([c objectForKey:@"other"] != nil, "storing under limit does not evict discarded entry");
    gone->reenter = YES;
    check([c objectForKey:@"gone"] == nil && [[c objectForKey:@"added"] isEqual:@"added-by-query"],
          "isContentDiscarded runs outside lock and evicts entry");
    [gone release];
    [c release];

    /* removeAllObjects discards NSDiscardableContent even with delegate == nil */
    c = [[NSCache alloc] init];
    TestDiscardable *noDel = [[TestDiscardable alloc] init];
    [c setObject:noDel forKey:@"nd" cost:0];
    [c removeAllObjects];
    check(noDel->discards == 1 && noDel->discarded, "removeAllObjects discards content without delegate");
    [noDel release];
    [c release];

    /* removeAllObjects preserves entries added by delegate during willEvictObject: */
    c = [[NSCache alloc] init];
    del = [[TestDelegate alloc] init];
    del->reenterAdd = YES;
    [c setDelegate:del];
    [c setObject:@"v1" forKey:@"k1"];
    [c setObject:@"v2" forKey:@"k2"];
    reset_counters();
    [c removeAllObjects];
    check(del->evictions == 2 && [[c objectForKey:@"probe"] isEqual:@"probe"] &&
          [c objectForKey:@"k1"] == nil && [c objectForKey:@"k2"] == nil,
          "removeAllObjects preserves delegate-added entry");
    check(g_mallocs == 0 && g_get_keys_values_calls == 0, "removeAllObjects with delegate zero malloc");
    [c setDelegate:nil];
    [c release];
    [del release];

    /* setDelegate:nil clears willEvictObject flag; delegate clearing itself mid-eviction is safe */
    c = [[NSCache alloc] init];
    del = [[TestDelegate alloc] init];
    [c setDelegate:del];
    [c setDelegate:nil];
    [c setObject:@"v1" forKey:@"k1"];
    [c removeObjectForKey:@"k1"];
    check(del->evictions == 0, "setDelegate:nil stops callbacks");
    del->clearSelf = YES;
    [c setDelegate:del];
    [c setObject:@"a" forKey:@"a"];
    [c setObject:@"b" forKey:@"b"];
    [c setObject:@"c" forKey:@"c"];
    [c removeAllObjects];
    check(del->evictions == 1, "delegate clearing self mid-removeAllObjects stops further callbacks");
    [c release];
    [del release];
}

static void test_lifecycle_and_safety(void)
{
    /* _cacheName copy freed on dealloc */
    NSCache *c = [[NSCache alloc] init];
    [c setName:@"my-cache"];
    NSString *nm1 = [c name];
    check([nm1 isEqual:@"my-cache"], "setName/name roundtrip");
    [nm1 release];
    [c setName:@"other-cache"];
    [c setName:nil];
    NSString *nm2 = [c name];
    check([nm2 isEqual:@"other-cache"], "setName:nil ignored");
    [nm2 release];
    [c release];

    /* Background eviction default NO -> YES -> NO -> YES and re-entrant release */
    NSCache *c1 = [[NSCache alloc] init];
    NSCache *c2 = [[NSCache alloc] init];
    TestDelegate *del = [[TestDelegate alloc] init];
    del->releaseVictim = c2;
    [c1 setEvictsObjectsWhenApplicationEntersBackground:YES];
    [c2 setEvictsObjectsWhenApplicationEntersBackground:YES];
    [c1 setDelegate:del];
    [c1 setObject:@"v1" forKey:@"a"];
    [c2 setObject:@"v2" forKey:@"b"];
    CFNotificationCenterPostNotification(CFNotificationCenterGetLocalCenter(),
        CFSTR("UIApplicationDidEnterBackgroundNotification"), NULL, NULL, true);
    check([c1 objectForKey:@"a"] == nil, "CF background notification evicted c1 safely with re-entrant c2 release");
    [c1 setDelegate:nil];
    [c1 release];
    [del release];

    /* didReceiveMemoryWarning uses weak slot (no UAF on re-entrant release) */
    c1 = [[NSCache alloc] init];
    c2 = [[NSCache alloc] init];
    del = [[TestDelegate alloc] init];
    del->releaseVictim = c2;
    [c1 setDelegate:del];
    [c1 setObject:@"v1" forKey:@"a"];
    [c2 setObject:@"v2" forKey:@"b"];
    CFNotificationCenterPostNotification(CFNotificationCenterGetLocalCenter(),
        CFSTR("UIApplicationDidReceiveMemoryWarningNotification"), NULL, NULL, true);
    check([c1 objectForKey:@"a"] == nil, "didReceiveMemoryWarning evicted c1 safely with re-entrant c2 release");
    [c1 setDelegate:nil];
    [c1 release];
    [del release];

    /* NSUIntegerMax cost overflow protection (2-word exact cost) */
    c = [[NSCache alloc] init];
    [c setObject:@"big1" forKey:@"b1" cost:NSUIntegerMax];
    [c setObject:@"big2" forKey:@"b2" cost:NSUIntegerMax];
    [c setTotalCostLimit:100];
    [c setObject:@"small" forKey:@"s" cost:10];
    check([[c objectForKey:@"s"] isEqual:@"small"] && [c objectForKey:@"b1"] == nil && [c objectForKey:@"b2"] == nil,
          "NSUIntegerMax cost saturates and trims cleanly when limit set");
    [c release];

    /* Finding 1 repro: replace saturated key does not over-evict live keys */
    c = [[NSCache alloc] init];
    [c setObject:@"a" forKey:@"a" cost:NSUIntegerMax];
    [c setObject:@"b" forKey:@"b" cost:10];
    [c setObject:@"c" forKey:@"c" cost:10];
    [c setTotalCostLimit:100];
    [c setObject:@"a2" forKey:@"a" cost:50];
    check([[c objectForKey:@"a"] isEqual:@"a2"] && [[c objectForKey:@"b"] isEqual:@"b"] &&
          [[c objectForKey:@"c"] isEqual:@"c"], "replace saturated key keeps b and c");
    [c release];

    /* b1(Max) + b2(Max) + b3(10): remove b1, remove b2 -> b3 stays and exact cost resumes */
    c = [[NSCache alloc] init];
    [c setObject:@"b1" forKey:@"b1" cost:NSUIntegerMax];
    [c setObject:@"b2" forKey:@"b2" cost:NSUIntegerMax];
    [c setObject:@"b3" forKey:@"b3" cost:10];
    [c setTotalCostLimit:100];
    [c removeObjectForKey:@"b1"];
    [c removeObjectForKey:@"b2"];
    [c setObject:@"fit" forKey:@"fit" cost:90];
    check([c objectForKey:@"b3"] != nil && [c objectForKey:@"fit"] != nil,
          "exact cost resumes after removing two NSUIntegerMax entries (90 fits)");
    [c setObject:@"over" forKey:@"over" cost:1];
    check([c objectForKey:@"b3"] == nil && [c objectForKey:@"over"] != nil,
          "exact cost resumes after removing two NSUIntegerMax entries (91 evicts LRU)");
    [c release];

    /* Replace NSUIntegerMax with 0, then add 10 under limit 100 */
    c = [[NSCache alloc] init];
    [c setObject:@"b1" forKey:@"b1" cost:NSUIntegerMax];
    [c setObject:@"z" forKey:@"b1" cost:0];
    [c setTotalCostLimit:100];
    [c setObject:@"t" forKey:@"t" cost:10];
    check([c objectForKey:@"b1"] != nil && [c objectForKey:@"t"] != nil,
          "replacing NSUIntegerMax with 0 leaves exact cost 0");
    [c release];

    /* Lazy discard eviction while _costHigh != 0 */
    c = [[NSCache alloc] init];
    TestDiscardable *satDisc = [[TestDiscardable alloc] init];
    satDisc->discarded = YES;
    [c setObject:satDisc forKey:@"sd" cost:NSUIntegerMax];
    [c setObject:@"b2" forKey:@"b2" cost:NSUIntegerMax];
    check([c objectForKey:@"sd"] == nil, "lazy discard eviction works when _costHigh != 0");
    [satDisc release];
    [c release];

    /* tooDear + replacing with same discardable object: 2 callbacks, 1 discard */
    c = [[NSCache alloc] init];
    TestDelegate *tdDel = [[TestDelegate alloc] init];
    TestDiscardable *same = [[TestDiscardable alloc] init];
    [c setDelegate:tdDel];
    [c setObject:same forKey:@"same" cost:10];
    [c setTotalCostLimit:100];
    [c setObject:same forKey:@"same" cost:200];
    check(tdDel->evictions == 2 && same->discards == 1 && [c objectForKey:@"same"] == nil,
          "tooDear replacing same discardable fires 2 callbacks and 1 discard");
    [c setDelegate:nil];
    [same release];
    [tdDel release];
    [c release];

    /* countLimit == 1, equal-but-distinct key replacement, NSUIntegerMax limit round-trip */
    c = [[NSCache alloc] init];
    [c setCountLimit:NSUIntegerMax];
    [c setTotalCostLimit:NSUIntegerMax];
    check([c countLimit] == NSUIntegerMax && [c totalCostLimit] == NSUIntegerMax,
          "countLimit and totalCostLimit NSUIntegerMax round-trip");
    [c setCountLimit:1];
    [c setTotalCostLimit:0];
    MockHeapString *dk1 = [MockHeapString stringWithCString:"dup"];
    MockHeapString *dk2 = [MockHeapString stringWithCString:"dup"];
    [c setObject:@"one" forKey:dk1];
    [c setObject:@"two" forKey:dk2];
    check([[c objectForKey:dk1] isEqual:@"two"] && [[c objectForKey:dk2] isEqual:@"two"],
          "equal-but-distinct key replacement works at countLimit=1");
    [dk1 release];
    [dk2 release];
    [c release];

    /* Evicted object whose -dealloc re-enters cache must not deadlock */
    c = [[NSCache alloc] init];
    [c setCountLimit:1];
    ReentrantDeallocObj *obj = [[ReentrantDeallocObj alloc] init];
    obj->cache = c;
    [c setObject:obj forKey:@"first"];
    [obj release];
    [c setObject:@"second" forKey:@"second"];
    check([[c objectForKey:@"second"] isEqual:@"second"], "re-entrant -dealloc during eviction did not deadlock");
    [c release];

    /* nil key / nil value handling */
    c = [[NSCache alloc] init];
    long exBefore = g_exception_raises;
    [c setObject:@"v" forKey:nil];
    check([c objectForKey:nil] == nil, "nil key returns nil");
    [c removeObjectForKey:nil];
    [c setObject:nil forKey:@"k"];
    check(g_exception_raises == exBefore + 1, "nil object raises NSInvalidArgumentException");
    [c release];
}
