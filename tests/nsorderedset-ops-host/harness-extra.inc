    /* 6. Creation/copy cleanup on throw + nil firstObj. */
    reset_counters();
    NSOrderedSet *nilFirst = [NSOrderedSet orderedSetWithObjects:nil];
    check("orderedSetWithObjects:nil returns empty", [nilFirst count] == 0);
    NSOrderedSet *initNilFirst = [[NSOrderedSet alloc] initWithObjects:nil];
    check("initWithObjects:nil returns empty", [initNilFirst count] == 0);
    NSArray *copySrc = [NSArray arrayWithObjects:arr1 count:5];
    g_copy_throw_after = 2;
    int copyCaught = 0;
    @try { [[NSOrderedSet alloc] initWithArray:copySrc range:NSMakeRange(0, 5) copyItems:YES]; }
    @catch (NSException *e) { (void)e; copyCaught = 1; }
    check("initWithArray:copyItems throw releases partial copies", copyCaught && g_live_copies == 0 && g_live_allocs == 0);

    /* 7. Overflow-safe range checks & indexOfObject:inRange:. */
    NSRange ovf = NSMakeRange(NSUIntegerMax, 2);
    id immArr[] = {a, b, c};
    NSOrderedSet *os3 = [[NSOrderedSet alloc] initWithObjects:immArr count:3];
    check("initWithOrderedSet overflow throws", catch_name(^{ [[NSOrderedSet alloc] initWithOrderedSet:os3 range:ovf copyItems:NO]; }, NSRangeException));
    check("indexOfObject:inRange: returns index not BOOL", [os3 indexOfObject:b inRange:NSMakeRange(1, 2)] == 1);
    check("indexOfObject:inRange: miss returns NSNotFound", [os3 indexOfObject:a inRange:NSMakeRange(1, 2)] == NSNotFound);
    check("indexOfObject:inRange: overflow throws", catch_name(^{ [os3 indexOfObject:a inRange:ovf]; }, NSRangeException));

    /* 8. Equality, intersects (O(min)), isSubset. */
    NSOrderedSet *emptyOs = [[NSOrderedSet alloc] initWithObjects:NULL count:0];
    check("empty isEqualToOrderedSet:nil == NO", ![emptyOs isEqualToOrderedSet:nil]);
    check("os3 isEqualToOrderedSet:os3 == YES", [os3 isEqualToOrderedSet:os3]);
    check("empty isSubsetOfOrderedSet:nil == YES", [emptyOs isSubsetOfOrderedSet:nil]);
    MockObj *d = [MockObj val:4 hash:1], *e = [MockObj val:5 hash:2], *f = [MockObj val:6 hash:3];
    id big6Arr[] = {a, b, c, d, e, f};
    NSOrderedSet *big6 = [[NSOrderedSet alloc] initWithObjects:big6Arr count:6];
    id sm1Arr[] = {f};
    NSOrderedSet *sm1 = [[NSOrderedSet alloc] initWithObjects:sm1Arr count:1];
    reset_counters();
    check("big6 intersectsOrderedSet:sm1 == YES", [big6 intersectsOrderedSet:sm1]);
    check("intersects iterates smaller (<= 2 hash probes)", g_hash_calls <= 2);
    check("sm1 isSubsetOfOrderedSet:big6 == YES", [sm1 isSubsetOfOrderedSet:big6]);
    check("big6 isSubsetOfOrderedSet:sm1 == NO", ![big6 isSubsetOfOrderedSet:sm1]);
    NSSet *set1 = [NSSet setWithObjects:sm1Arr count:1];
    check("big6 intersectsSet:set1 == YES", [big6 intersectsSet:set1]);
    check("sm1 isSubsetOfSet:set1 == YES", [sm1 isSubsetOfSet:set1]);

    /* 9. Enumerate / search / indexes off-by-one & concurrent early return. */
    __block NSUInteger seen = 0;
    [os3 enumerateObjectsWithOptions:NSEnumerationReverse usingBlock:^(id obj, NSUInteger i, BOOL *stop) {
        (void)obj; (void)i; seen++; if (seen == 1) *stop = YES;
    }];
    check("enumerate reverse stop works", seen == 1);
    check("indexOfObjectWithOptions forward == 2", [os3 indexOfObjectWithOptions:0 passingTest:^BOOL(id o, NSUInteger i, BOOL *s) { (void)i; (void)s; return o == c; }] == 2);
    __block NSUInteger concCalls = 0;
    NSUInteger cidx = [os3 indexOfObjectWithOptions:NSEnumerationConcurrent passingTest:^BOOL(id o, NSUInteger i, BOOL *s) {
        (void)i; (void)s; concCalls++; return o == b;
    }];
    check("indexOfObjectWithOptions concurrent returns without falling through", cidx == 1 && concCalls <= 3);
    NSIndexSet *foundIdxs = [os3 indexesOfObjectsWithOptions:0 passingTest:^BOOL(id o, NSUInteger i, BOOL *s) {
        (void)i; (void)s; return o == b || o == c;
    }];
    check("indexesOfObjectsWithOptions forward exact", [foundIdxs count] == 2 && [foundIdxs containsIndex:1] && [foundIdxs containsIndex:2]);

    /* 10. sortedArrayFromRange OOM (2nd alloc must free objs, not stack buffer) + partial sort. */
    reset_counters();
    MockObj *s300[300];
    for (int i = 0; i < 300; i++) s300[i] = [MockObj val:299 - i hash:(NSUInteger)i];
    NSOrderedSet *os300 = [[NSOrderedSet alloc] initWithObjects:s300 count:300];
    g_fail_alloc_after = 1; /* allow objs, fail indexes */
    check("sortedArrayFromRange 2nd alloc OOM throws & frees objs", catch_name(^{
        [os300 sortedArrayFromRange:NSMakeRange(0, 300) options:0 usingComparator:^NSComparisonResult(id x, id y) {
            return [(MockObj *)x val] < [(MockObj *)y val] ? NSOrderedAscending : NSOrderedDescending;
        }];
    }, NSMallocException) && g_live_allocs == 0);
    g_fail_alloc_after = -1;
    NSArray *pSorted = [os300 sortedArrayFromRange:NSMakeRange(297, 3) options:0 usingComparator:^NSComparisonResult(id x, id y) {
        return [(MockObj *)x val] < [(MockObj *)y val] ? NSOrderedAscending : NSOrderedDescending;
    }];
    check("sortedArrayFromRange partial order", [(MockObj *)[pSorted objectAtIndex:0] val] == 0 && [(MockObj *)[pSorted objectAtIndex:2] val] == 2);

    /* 11. __NSOrderedSetReverseEnumerator. */
    __NSOrderedSetReverseEnumerator *rev = [[__NSOrderedSetReverseEnumerator alloc] initWithObject:os3];
    check("reverseEnum non-nil & order", rev != nil && [rev nextObject] == c && [rev nextObject] == b && [rev nextObject] == a && [rev nextObject] == nil && [rev nextObject] == nil);
    [rev release];

    /* 12. NSMutableOrderedSet setObject:atIndex:count, setOrderedSet:self, intersect*, sortRange, roll. */
    NSMutableOrderedSet *m = [[NSMutableOrderedSet alloc] initWithObjects:big6Arr count:6];
    [m setObject:a atIndex:0]; /* dup noop */
    MockObj *g = [MockObj val:7 hash:4];
    [m setObject:g atIndex:6];
    check("setObject:atIndex:count appends", [m count] == 7 && [m objectAtIndex:6] == g);
    [m setOrderedSet:m];
    check("setOrderedSet:self noop", [m count] == 7);
    id keep2[] = {b, d};
    NSOrderedSet *k2os = [[NSOrderedSet alloc] initWithObjects:keep2 count:2];
    [m intersectOrderedSet:k2os];
    const NSInteger exp24[] = {2, 4};
    check("intersectOrderedSet keeps exact matches", check_vals(m, exp24, 2));
    [m intersectOrderedSet:m];
    check("intersectOrderedSet:self noop", check_vals(m, exp24, 2));
    [m release];
    m = [[NSMutableOrderedSet alloc] initWithObjects:big6Arr count:6];
    [m intersectSet:[NSSet setWithObjects:keep2 count:2]];
    check("intersectSet keeps exact matches", check_vals(m, exp24, 2));
    [m release];

    /* rollObjectsInRange pos, neg, NSIntegerMin, and RC balance. */
    m = [[NSMutableOrderedSet alloc] initWithObjects:big6Arr count:5];
    [m rollObjectsInRange:NSMakeRange(0, 5) by:1];
    const NSInteger expR1[] = {5, 1, 2, 3, 4};
    check("roll +1", check_vals(m, expR1, 5));
    [m rollObjectsInRange:NSMakeRange(0, 5) by:-1];
    const NSInteger expR0[] = {1, 2, 3, 4, 5};
    check("roll -1", check_vals(m, expR0, 5));
    [m rollObjectsInRange:NSMakeRange(0, 5) by:NSIntegerMin];
#if LONG_MIN == -9223372036854775807LL - 1
    const NSInteger expRMin[] = {4, 5, 1, 2, 3};
    check("roll NSIntegerMin exact order & dead_messages == 0", check_vals(m, expRMin, 5) && g_dead_messages == 0);
#else
    check("roll NSIntegerMin safe & dead_messages == 0", [m count] == 5 && g_dead_messages == 0);
#endif
    [m release];

    /* sortRange partial. */
    id uns[] = {f, c, a, b, e};
    m = [[NSMutableOrderedSet alloc] initWithObjects:uns count:5];
    [m sortRange:NSMakeRange(1, 3) options:0 usingComparator:^NSComparisonResult(id x, id y) {
        return [(MockObj *)x val] < [(MockObj *)y val] ? NSOrderedAscending : NSOrderedDescending;
    }];
    const NSInteger expPS[] = {6, 1, 2, 3, 5};
    check("sortRange partial", check_vals(m, expPS, 5));
    [m release];

    /* 13. Ranged replace / insert / remove. */
    id base4[] = {a, b, c, d};
    m = [[NSMutableOrderedSet alloc] initWithObjects:base4 count:4];
    id replSrc[] = {e, f, g};
    NSArray *replArr = [NSArray arrayWithObjects:replSrc count:3];
    [m replaceObjectsInRange:NSMakeRange(1, 2) withObjectsFromArray:replArr range:NSMakeRange(0, 2)];
    const NSInteger expRep[] = {1, 5, 6, 4};
    check("replaceObjectsInRange:withObjectsFromArray:range:", check_vals(m, expRep, 4));
    [m replaceObjectsInRange:NSMakeRange(1, 2) withObjectsFromArray:replArr range:NSMakeRange(0, 0)];
    const NSInteger expRep0[] = {1, 4};
    check("replaceObjectsInRange empty source removes range", check_vals(m, expRep0, 2));
    [m insertObjectsFromArray:replArr range:NSMakeRange(1, 1) atIndex:1];
    const NSInteger expIns[] = {1, 6, 4};
    check("insertObjectsFromArray:range:atIndex:", check_vals(m, expIns, 3));
    [m removeObjectsInArray:replArr range:NSMakeRange(1, 1)];
    check("removeObjectsInArray:range:", check_vals(m, expRep0, 2));
    [m removeObjectsInRange:NSMakeRange(0, 1) inArray:replArr];
    check("removeObjectsInRange:inArray: leaves untouched", check_vals(m, expRep0, 2));
    [m removeObjectsInRange:NSMakeRange(0, 1) inSet:[NSSet setWithObjects:base4 count:1]];
    const NSInteger expRmS[] = {4};
    check("removeObjectsInRange:inSet:", check_vals(m, expRmS, 1));
    [m release];

    /* 14. moveObjectsAtIndexes:toIndex: bounds/OOM safety, self-aliasing removeObjectsInOrderedSet*, and comparator throw. */
    m = [[NSMutableOrderedSet alloc] initWithObjects:base4 count:4];
    NSMutableIndexSet *mvIdxs = [NSMutableIndexSet new];
    [mvIdxs addIndex:0]; [mvIdxs addIndex:1];
    check("moveObjectsAtIndexes idx > count - idxCount throws without deleting", catch_name(^{
        [m moveObjectsAtIndexes:mvIdxs toIndex:3];
    }, NSInvalidArgumentException) && check_vals(m, (const NSInteger[]){1, 2, 3, 4}, 4));
    [m moveObjectsAtIndexes:mvIdxs toIndex:2];
    check("moveObjectsAtIndexes valid", check_vals(m, (const NSInteger[]){3, 4, 1, 2}, 4));
    [mvIdxs release];
    [m removeObjectsInRange:NSMakeRange(0, 2) inOrderedSet:m range:NSMakeRange(1, 2)];
    check("removeObjectsInRange:inOrderedSet:self range overlap", check_vals(m, (const NSInteger[]){3, 1, 2}, 3));
    [m removeObjectsInOrderedSet:m range:NSMakeRange(0, 1)];
    check("removeObjectsInOrderedSet:self range", check_vals(m, (const NSInteger[]){1, 2}, 2));
    [m removeObjectsInOrderedSet:m];
    check("removeObjectsInOrderedSet:self clears", [m count] == 0);
    [m release];

    /* moveObjectsAtIndexes OOM (> STACK_BUFFER_SIZE) preserves objects. */
    reset_counters();
    m = [[NSMutableOrderedSet alloc] initWithObjects:s300 count:300];
    NSMutableIndexSet *mvBig = [NSMutableIndexSet new];
    for (NSUInteger i = 0; i < 260; i++) [mvBig addIndex:i];
    g_fail_alloc = 1;
    check("moveObjectsAtIndexes OOM throws without deleting", catch_name(^{
        [m moveObjectsAtIndexes:mvBig toIndex:0];
    }, NSMallocException) && [m count] == 300);
    g_fail_alloc = 0;
    [mvBig release];
    [m release];

    /* sortedArrayFromRange comparator throw frees heap buffers. */
    reset_counters();
    int cmpCaught = 0;
    @try {
        [os300 sortedArrayFromRange:NSMakeRange(0, 300) options:0 usingComparator:^NSComparisonResult(id x, id y) {
            (void)x; (void)y; [NSException raise:@"CmpThrow" format:@"boom"]; return NSOrderedSame;
        }];
    } @catch (NSException *ex) { (void)ex; cmpCaught = 1; }
    check("sortedArrayFromRange comparator throw frees heap", cmpCaught && g_live_allocs == 0);

    /* __NSOrderedSetM removeObjectsInRange hash throw keeps _set and _array synced. */
    reset_counters();
    m = [[NSMutableOrderedSet alloc] initWithObjects:base4 count:4];
    g_hash_throw_after = 2; /* allow first remove's hashKey calls, fail second */
    int rmCaught = 0;
    @try { [m removeObjectsInRange:NSMakeRange(0, 3)]; }
    @catch (NSException *ex) { (void)ex; rmCaught = 1; }
    g_hash_throw_after = -1;
    check("mut removeObjectsInRange hash throw keeps sync", rmCaught && [m count] == 4 && [m containsObject:a] && [m containsObject:b]);
    [m release];

    /* replaceObjectsAtIndexes & insertObjects:atIndexes:. */
    m = [[NSMutableOrderedSet alloc] initWithObjects:base4 count:4];
    NSMutableIndexSet *ri = [NSMutableIndexSet new];
    [ri addIndex:1]; [ri addIndex:3];
    id rep2[] = {e, f};
    [m replaceObjectsAtIndexes:ri withObjects:[NSArray arrayWithObjects:rep2 count:2]];
    check("replaceObjectsAtIndexes", check_vals(m, (const NSInteger[]){1, 5, 3, 6}, 4));
    NSMutableIndexSet *ii = [NSMutableIndexSet new];
    [ii addIndex:0];
    [m insertObjects:[NSArray arrayWithObjects:(id[]){g} count:1] atIndexes:ii];
    [ii release];
    check("insertObjects:atIndexes:", check_vals(m, (const NSInteger[]){7, 1, 5, 3, 6}, 5));
    [ri release];
    [m release];
    check("all tests zero live allocs & zero dead messages", g_live_allocs == 0 && g_dead_messages == 0);
