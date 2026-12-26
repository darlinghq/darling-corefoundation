/* Extended edge-case, OOM, variadic growth, copy-throw, and UAF tests for harness.m. */
static int g_throw_copy_at = -1;
static int g_copy_count = 0;

@interface ThrowCopyItem : Item @end
@implementation ThrowCopyItem
- (id)copyWithZone:(NSZone *)z {
    (void)z;
    if (g_copy_count == g_throw_copy_at)
        [NSException raise:NSInvalidArgumentException format:@"copy throw"];
    g_copy_count++;
    return [ThrowCopyItem withTag:tag];
}
@end

@interface ThrowInitArray : NSArray @end
@implementation ThrowInitArray
- (id)initWithObjects:(const id *)objs count:(NSUInteger)cnt {
    (void)objs; (void)cnt;
    [self release];
    [NSException raise:NSInvalidArgumentException format:@"init throw"];
    return nil;
}
@end

@interface EarlyReleaseArray : NSMutableArray @end
@implementation EarlyReleaseArray
- (void)replaceObjectsInRange:(NSRange)r withObjects:(const id *)objs count:(NSUInteger)cnt {
    (void)r;
    /* Release old elements BEFORE retaining objs[], reproducing a naive replace implementation. */
    for (NSUInteger i = 0; i < _cnt; i++) [_items[i] release];
    _cnt = 0;
    if (cnt > _cap) { _cap = cnt; _items = raw_realloc(_items, _cap * sizeof(id)); }
    for (NSUInteger i = 0; i < cnt; i++) _items[i] = [objs[i] retain];
    _cnt = cnt;
}
@end

#define A8(x) x,x,x,x,x,x,x,x
#define A64(x) A8(x),A8(x),A8(x),A8(x),A8(x),A8(x),A8(x),A8(x)
#define A256(x) A64(x),A64(x),A64(x),A64(x)

static void run_extra_tests(void) {
    /* E1. Variadic arrayWithObjects:/initWithObjects: at 256, 257, 513 + OOM on malloc & realloc. */
    Item *v = [Item withTag:42];
    reset();
    NSArray *v256 = [NSArray arrayWithObjects:A256(v), nil];
    ck([v256 count] == 256 && [v256 objectAtIndex:0] == v && [v256 objectAtIndex:255] == v &&
       g_mallocs == 0 && g_live_allocs == 0,
       "variadic arrayWithObjects: 256 fits on stack (0 malloc)");
    reset();
    NSArray *v257 = [NSArray arrayWithObjects:A256(v), v, nil];
    ck([v257 count] == 257 && [v257 objectAtIndex:0] == v && [v257 objectAtIndex:255] == v &&
       [v257 objectAtIndex:256] == v && g_mallocs == 1 && g_reallocs == 0 && g_live_allocs == 0,
       "variadic arrayWithObjects: 257 grows to heap, copies stack, and frees");
    reset();
    NSArray *v513 = [[NSArray alloc] initWithObjects:A256(v), A256(v), v, nil];
    ck([v513 count] == 513 && [v513 objectAtIndex:0] == v && [v513 objectAtIndex:255] == v &&
       [v513 objectAtIndex:256] == v && [v513 objectAtIndex:512] == v &&
       g_mallocs == 1 && g_reallocs == 1 && g_live_allocs == 0,
       "variadic initWithObjects: 513 reallocs, preserves values, and frees");
    [v513 release];
    reset();
    g_fail_malloc = 1;
    NSArray *oom257 = [NSArray arrayWithObjects:A256(v), v, nil];
    ck(oom257 == nil && g_live_allocs == 0, "variadic arrayWithObjects: OOM at 257 returns nil cleanly");
    reset();
    g_fail_malloc_after = 1;
    NSArray *oom513 = [[NSArray alloc] initWithObjects:A256(v), A256(v), v, nil];
    ck(oom513 == nil && g_live_allocs == 0, "variadic initWithObjects: OOM at realloc 513 frees cleanly");
    [v release];

    /* E2. Mutable __NSCFArray replaceObjectsInRange: valid/no-op/bounds/overflow/NULL/nil. */
    __NSCFArray *cf = (__NSCFArray *)make_arr([__NSCFArray class], 0, 1);
    reset();
    [cf replaceObjectsInRange:NSMakeRange(0, 0) withObjects:NULL count:0];
    ck(g_cf_replace_calls == 0 && [cf count] == 0, "__NSCFArray empty replace is no-op");
    Item *p = [Item withTag:10], *q = [Item withTag:20], *r = [Item withTag:30];
    const id pq[2] = {p, q};
    reset();
    [cf replaceObjectsInRange:NSMakeRange(0, 0) withObjects:pq count:2];
    ck([cf count] == 2 && g_cf_replace_calls == 1, "__NSCFArray replace insert works in bulk");
    const id rr[1] = {r};
    reset();
    [cf replaceObjectsInRange:NSMakeRange(0, 1) withObjects:rr count:1];
    ck([cf count] == 2 && ((Item *)[cf objectAtIndex:0])->tag == 30 && g_cf_replace_calls == 1,
       "__NSCFArray replace updates in place");
    reset();
    [cf replaceObjectsInRange:NSMakeRange(1, 1) withObjects:NULL count:0];
    ck([cf count] == 1 && g_cf_replace_calls == 1, "__NSCFArray replace delete works");
    int bad = 0;
    @try { [cf replaceObjectsInRange:NSMakeRange(NSUIntegerMax, 1) withObjects:NULL count:0]; }
    @catch (NSException *e) { bad += ([e name] == NSRangeException); }
    @try { [cf replaceObjectsInRange:NSMakeRange(0, 0) withObjects:NULL count:1]; }
    @catch (NSException *e) { bad += ([e name] == NSInvalidArgumentException); }
    @try { [cf replaceObjectsInRange:NSMakeRange(0, 0) withObjects:pq count:(NSUInteger)LONG_MAX + 1]; }
    @catch (NSException *e) { bad += ([e name] == NSInvalidArgumentException); }
    const id bn[2] = {p, nil};
    @try { [cf replaceObjectsInRange:NSMakeRange(0, 0) withObjects:bn count:2]; }
    @catch (NSException *e) { bad += ([e name] == NSInvalidArgumentException); }
    ck(bad == 4 && [cf count] == 1, "__NSCFArray replace validates overflow/NULL/LONG_MAX/nil");
    reset();
    [cf setArray:nil];
    ck([cf count] == 0 && g_cf_remove_all_calls == 1, "__NSCFArray setArray:nil calls CFArrayRemoveAllValues");
    [cf release]; [p release]; [q release]; [r release];

    /* E3. initWithArray:range:copyItems: partial -copy throw, init throw, overflow range. */
    id cbuf[4];
    for (int i = 0; i < 4; i++) cbuf[i] = [[ThrowCopyItem alloc] init];
    NSArray *csrc = [[NSArray alloc] initWithObjects:cbuf count:4];
    for (int i = 0; i < 4; i++) [cbuf[i] release];
    NSUInteger live0 = g_live_copy_items;
    g_copy_count = 0; g_throw_copy_at = 2;
    int cthrew = 0;
    @try { (void)[[NSArray alloc] initWithArray:csrc range:NSMakeRange(0, 4) copyItems:YES]; }
    @catch (NSException *e) { cthrew = 1; }
    ck(cthrew && g_live_copy_items == live0, "initWithArray:copyItems: releases partial copies on -copy throw");
    g_throw_copy_at = -1;
    int ithrew = 0;
    @try { (void)[[ThrowInitArray alloc] initWithArray:csrc range:NSMakeRange(0, 4) copyItems:YES]; }
    @catch (NSException *e) { ithrew = 1; }
    ck(ithrew && g_live_copy_items == live0, "initWithArray:copyItems: releases copies on init throw");
    int othrew = 0;
    @try { (void)[[NSArray alloc] initWithArray:csrc range:NSMakeRange(NSUIntegerMax, 1) copyItems:NO]; }
    @catch (NSException *e) { othrew = ([e name] == NSRangeException); }
    ck(othrew, "initWithArray:range: rejects NSUIntegerMax overflow");
    [csrc release];

    /* E4. sortRange: subrange (2nd-alloc OOM runs last since orig derefs NULL). */
    NSMutableArray *sr = (NSMutableArray *)make_arr([NSMutableArray class], 6, 1);
    for (NSUInteger i = 0; i < 6; i++) ((Item *)sr->_items[i])->tag = (int)(5 - i);
    [sr sortRange:NSMakeRange(2, 3) options:0 usingComparator:^NSComparisonResult(id x, id y) {
        return ((Item *)x)->tag < ((Item *)y)->tag ? NSOrderedAscending :
               (((Item *)x)->tag > ((Item *)y)->tag ? NSOrderedDescending : NSOrderedSame);
    }];
    ck(((Item *)sr->_items[0])->tag == 5 && ((Item *)sr->_items[2])->tag == 1 &&
       ((Item *)sr->_items[4])->tag == 3 && ((Item *)sr->_items[5])->tag == 0,
       "sortRange: sorts subrange in place");
    [sr release];

    /* E5. EarlyReleaseArray setArray:other proves [array retain] prevents UAF. */
    EarlyReleaseArray *ea = (EarlyReleaseArray *)make_arr([EarlyReleaseArray class], 2, 1);
    NSMutableArray *sole = (NSMutableArray *)make_arr([NSMutableArray class], 3, 1);
    [ea replaceObjectAtIndex:0 withObject:sole];
    [sole release];
    reset();
    [ea setArray:sole];
    ck([ea count] == 3 && g_dead_messages == 0, "EarlyReleaseArray setArray:sole-ref prevents UAF");
    [ea release];

    /* E6. Reverse / concurrent+reverse / empty / stop=YES across all 3 enumeration methods. */
    NSArray *e0 = [NSArray array];
    __block NSUInteger e0_calls = 0;
    [e0 enumerateObjectsWithOptions:NSEnumerationReverse usingBlock:^(id o, NSUInteger i, BOOL *stop) {
        (void)o; (void)i; (void)stop; e0_calls++;
    }];
    NSUInteger e0_idx = [e0 indexOfObjectWithOptions:NSEnumerationReverse passingTest:^BOOL(id o, NSUInteger i, BOOL *stop) {
        (void)o; (void)i; (void)stop; e0_calls++; return YES;
    }];
    NSIndexSet *e0_set = [e0 indexesOfObjectsWithOptions:NSEnumerationReverse passingTest:^BOOL(id o, NSUInteger i, BOOL *stop) {
        (void)o; (void)i; (void)stop; e0_calls++; return YES;
    }];
    ck(e0_calls == 0 && e0_idx == NSNotFound && [e0_set count] == 0, "empty reverse enumeration runs zero times");
    NSArray *e5 = make_arr([NSArray class], 5, 0);
    __block NSUInteger last_seen = 99, rev_cnt = 0;
    [e5 enumerateObjectsWithOptions:NSEnumerationReverse usingBlock:^(id o, NSUInteger i, BOOL *stop) {
        (void)o; last_seen = i; rev_cnt++; if (i == 2) *stop = YES;
    }];
    __block NSUInteger ir_calls = 0;
    NSUInteger ir_idx = [e5 indexOfObjectWithOptions:NSEnumerationReverse passingTest:^BOOL(id o, NSUInteger i, BOOL *stop) {
        (void)o; ir_calls++; if (i == 3) { *stop = YES; return NO; } return NO;
    }];
    __block NSUInteger isr_calls = 0;
    NSIndexSet *isr = [e5 indexesOfObjectsWithOptions:NSEnumerationReverse passingTest:^BOOL(id o, NSUInteger i, BOOL *stop) {
        (void)o; isr_calls++; if (i == 2) { *stop = YES; return YES; } return i == 4;
    }];
    __block NSUInteger cr_calls = 0;
    NSUInteger cr_idx = [e5 indexOfObjectWithOptions:(NSEnumerationConcurrent | NSEnumerationReverse)
                                         passingTest:^BOOL(id o, NSUInteger i, BOOL *stop) {
        (void)o; (void)stop; cr_calls++; return i == 0;
    }];
    ck(last_seen == 2 && rev_cnt == 3 && ir_idx == NSNotFound && ir_calls == 2 &&
       [isr count] == 2 && [isr containsIndex:4] && [isr containsIndex:2] && isr_calls == 3 &&
       cr_idx == 0 && cr_calls <= 5,
       "reverse and concurrent+reverse enumeration honor bounds and stop");
    [e5 release];

    /* E7. removeObject:inRange: obj==nil with OOB range still raises NSRangeException. */
    NSMutableArray *ro = (NSMutableArray *)make_arr([NSMutableArray class], 3, 1);
    int ro_oob = 0;
    @try { [ro removeObject:nil inRange:NSMakeRange(NSUIntegerMax, 1)]; }
    @catch (NSException *e) { ro_oob = ([e name] == NSRangeException); }
    ck(ro_oob, "removeObject:nil inRange:overflow raises NSRangeException");
    [ro release];

    /* E8. sortRange: >256 2nd-alloc OOM (orig crashes dereferencing NULL). */
    NSMutableArray *sr300 = (NSMutableArray *)make_arr([NSMutableArray class], 300, 1);
    reset();
    g_fail_malloc_after = 1;
    int soom = 0;
    @try { [sr300 sortRange:NSMakeRange(0, 300) options:0 usingComparator:^NSComparisonResult(id x, id y) { (void)x; (void)y; return NSOrderedSame; }]; }
    @catch (NSException *e) { soom = ([e name] == NSMallocException); }
    ck(soom && g_live_allocs == 0, "sortRange: >256 2nd-alloc OOM frees 1st buffer");
    [sr300 release];
}
