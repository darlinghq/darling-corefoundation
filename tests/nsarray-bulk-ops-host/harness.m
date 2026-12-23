/* Host test harness for NSArray.m stack buffers, O(N) removals, bug fixes, and __NSCFArray bulk ops. */
#include "mock.h"

/* Copy valid NSObject class header into block stubs before blocks run. */
static int g_blocks_inited = 0;
static void init_blocks(void) {
    if (g_blocks_inited) return;
    g_blocks_inited = 1;
    memcpy(_NSConcreteStackBlock, [NSObject class], sizeof(void *) * 10);
    memcpy(_NSConcreteGlobalBlock, [NSObject class], sizeof(void *) * 10);
}

#define malloc track_malloc
#define calloc track_calloc
#define realloc track_realloc
#define free track_free
#include "helpers.inc"

@implementation NSArray
+ (id)array { return [[[self alloc] initWithObjects:NULL count:0] autorelease]; }
- (id)initWithObjects:(const id *)objs count:(NSUInteger)cnt {
    self = [super init];
    _cnt = cnt;
    _cap = cnt ? cnt : 4;
    _items = raw_calloc(_cap, sizeof(id));
    for (NSUInteger i = 0; i < cnt; i++) _items[i] = [objs[i] retain];
    return self;
}
- (void)dealloc {
    for (NSUInteger i = 0; i < _cnt; i++) [_items[i] release];
    raw_free(_items);
    [super dealloc];
}
- (NSUInteger)count { check_alive(self); return _cnt; }
- (id)objectAtIndex:(NSUInteger)idx {
    check_alive(self);
    g_obj_at_index_calls++;
    if (idx >= _cnt) [NSException raise:NSRangeException format:@"oob"];
    return _items[idx];
}
- (void)getObjects:(id __unsafe_unretained [])objs range:(NSRange)r {
    for (NSUInteger i = 0; i < r.length; i++) objs[i] = _items[r.location + i];
}
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)s objects:(id __unsafe_unretained [])buf count:(NSUInteger)len {
    (void)buf; (void)len;
    if (s->state != 0) return 0;
    s->state = 1; s->itemsPtr = _items; s->mutationsPtr = &s->extra[0];
    return _cnt;
}
- (NSUInteger)indexOfObject:(id)obj inRange:(NSRange)r {
    for (NSUInteger i = r.location; i < NSMaxRange(r); i++) {
        id o = [self objectAtIndex:i];
        if (o == obj || [o isEqual:obj]) return i;
    }
    return NSNotFound;
}
- (NSUInteger)indexOfObjectIdenticalTo:(id)obj inRange:(NSRange)r {
    for (NSUInteger i = r.location; i < NSMaxRange(r); i++)
        if ([self objectAtIndex:i] == obj) return i;
    return NSNotFound;
}
- (NSUInteger)indexOfObject:(id)obj { return [self indexOfObject:obj inRange:NSMakeRange(0, [self count])]; }
- (NSUInteger)indexOfObjectIdenticalTo:(id)obj { return [self indexOfObjectIdenticalTo:obj inRange:NSMakeRange(0, [self count])]; }
#include "ext.inc"
#include "create.inc"
@end

@implementation NSMutableArray
- (id)init { return [self initWithObjects:NULL count:0]; }
- (void)_mutate {}
- (void)addObject:(id)obj { [self insertObject:obj atIndex:_cnt]; }
- (void)insertObject:(id)obj atIndex:(NSUInteger)idx {
    if (_cnt == _cap) { _cap = _cap ? _cap * 2 : 16; _items = raw_realloc(_items, _cap * sizeof(id)); }
    memmove(_items + idx + 1, _items + idx, (_cnt - idx) * sizeof(id));
    _items[idx] = [obj retain]; _cnt++;
}
- (void)removeObjectAtIndex:(NSUInteger)idx {
    g_remove_at_calls++;
    if (idx >= _cnt) [NSException raise:NSRangeException format:@"oob"];
    id old = _items[idx];
    memmove(_items + idx, _items + idx + 1, (_cnt - idx - 1) * sizeof(id));
    _cnt--;
    [old release];
}
- (void)replaceObjectAtIndex:(NSUInteger)idx withObject:(id)obj {
    id old = _items[idx];
    _items[idx] = [obj retain];
    [old release];
}
- (void)replaceObjectsInRange:(NSRange)r withObjects:(const id *)objs count:(NSUInteger)cnt {
    if (cnt > (NSUInteger)LONG_MAX || (objs == NULL && cnt > 0)) [NSException raise:NSInvalidArgumentException format:@"bad"];
    if (r.location > _cnt || r.length > _cnt - r.location) [NSException raise:NSRangeException format:@"oob"];
    for (NSUInteger i = 0; i < cnt; i++) if (objs[i] == nil) [NSException raise:NSInvalidArgumentException format:@"nil"];
    id *tmp = cnt ? raw_malloc(cnt * sizeof(id)) : NULL;
    for (NSUInteger i = 0; i < cnt; i++) tmp[i] = [objs[i] retain];
    NSUInteger i = 0;
    while (i < r.length && i < cnt) { [self replaceObjectAtIndex:r.location + i withObject:tmp[i]]; i++; }
    while (i < cnt) { [self insertObject:tmp[i] atIndex:r.location + i]; i++; }
    while (i < r.length) { [self removeObjectAtIndex:r.location + cnt]; i++; }
    for (NSUInteger j = 0; j < cnt; j++) [tmp[j] release];
    raw_free(tmp);
}
#include "mut.inc"
#include "mutcat.inc"
@end

@implementation __NSCFArray
#include "cf.inc"
@end
#undef malloc
#undef calloc
#undef realloc
#undef free

@interface Item : NSObject { @public int tag; }
+ (id)withTag:(int)t;
- (void)bump:(id)arg;
@end
static int g_bumps = 0;
@implementation Item
+ (id)withTag:(int)t { Item *x = [[self alloc] init]; x->tag = t; return x; }
- (id)init { self = [super init]; g_live_copy_items++; return self; }
- (id)copyWithZone:(NSZone *)z { (void)z; return [Item withTag:tag]; }
- (BOOL)isEqual:(id)other {
    return (*(Class *)(void *)other == [Item class]) && ((Item *)other)->tag == tag;
}
- (void)bump:(id)arg { (void)arg; g_bumps++; }
- (void)dealloc { g_live_copy_items--; [super dealloc]; }
@end

@interface NilArray : NSArray @end
@implementation NilArray
- (void)getObjects:(id __unsafe_unretained [])objs range:(NSRange)r {
    for (NSUInteger i = 0; i < r.length; i++) objs[i] = (i == 1) ? nil : _items[r.location + i];
}
@end

static int g_fails = 0;
static void ck(int ok, const char *msg) {
    printf("%s %s\n", ok ? "PASS" : "FAIL", msg);
    if (!ok) g_fails++;
}
static void reset(void) {
    g_mallocs = g_frees = g_reallocs = g_live_allocs = 0;
    g_fail_malloc = 0; g_fail_malloc_after = -1;
    g_obj_at_index_calls = g_remove_at_calls = 0;
    g_cf_replace_calls = g_cf_remove_all_calls = g_cf_append_calls = 0;
    g_nsset_inits = g_invalid_mutation_calls = g_bumps = 0;
}

static NSArray *make_arr(Class cls, NSUInteger n, int mut) {
    id *buf = raw_malloc((n ? n : 1) * sizeof(id));
    for (NSUInteger i = 0; i < n; i++) buf[i] = [Item withTag:(int)(i % 10)];
    NSArray *a = [[cls alloc] initWithObjects:buf count:n];
    for (NSUInteger i = 0; i < n; i++) [buf[i] release];
    raw_free(buf);
    if (mut) ((NSMutableArray *)a)->_mutable = YES;
    return a;
}

#include "harness-extra.inc"

int main(void) {
    init_blocks();
    g_mutable_index_set_cls = [NSIndexSet class];

    /* 1. Zero malloc on small (<=256) NSArray ops. */
    NSArray *a8 = make_arr([NSArray class], 8, 0);
    Item *extra = [Item withTag:99];
    NSIndexSet *iset = [NSIndexSet indexSet];
    [iset addIndex:1]; [iset addIndex:4];
    reset();
    NSArray *r1 = [a8 arrayByAddingObject:extra];
    NSArray *r2 = [a8 arrayByAddingObjectsFromArray:a8];
    NSArray *r3 = [a8 subarrayWithRange:NSMakeRange(2, 4)];
    [a8 makeObjectsPerformSelector:@selector(bump:) withObject:nil];
    NSArray *r4 = [a8 objectsAtIndexes:iset];
    NSArray *r5 = [NSArray arrayWithArray:a8];
    NSArray *r6 = [[NSArray alloc] initWithArray:a8];
    NSArray *r7 = [NSArray arrayWithObjects:extra, extra, nil];
    NSArray *r8 = [[NSArray alloc] initWithObjects:extra, extra, nil];
    NSMutableArray *ms = (NSMutableArray *)make_arr([NSMutableArray class], 8, 1);
    for (NSUInteger i = 0; i < 8; i++) ((Item *)ms->_items[i])->tag = (int)(7 - i);
    [ms sortRange:NSMakeRange(0, 8) options:0 usingComparator:^NSComparisonResult(id x, id y) {
        return ((Item *)x)->tag < ((Item *)y)->tag ? NSOrderedAscending :
               (((Item *)x)->tag > ((Item *)y)->tag ? NSOrderedDescending : NSOrderedSame);
    }];
    int sort_ok = 1;
    for (NSUInteger i = 0; i < 8; i++) if (((Item *)ms->_items[i])->tag != (int)i) sort_ok = 0;
    ck(g_mallocs == 0 && g_live_allocs == 0 && g_bumps == 8 && sort_ok &&
       [r1 count] == 9 && ((Item *)[r1 objectAtIndex:8])->tag == 99 &&
       [r2 count] == 16 && ((Item *)[r2 objectAtIndex:8])->tag == 0 &&
       [r3 count] == 4 && ((Item *)[r3 objectAtIndex:0])->tag == 2 &&
       [r4 count] == 2 && ((Item *)[r4 objectAtIndex:0])->tag == 1 && ((Item *)[r4 objectAtIndex:1])->tag == 4 &&
       [r5 count] == 8 && [r6 count] == 8 && [r7 count] == 2 && [r8 count] == 2,
       "small NSArray ops use stack buffers (0 malloc) and preserve values");
    [r6 release]; [r8 release]; [ms release]; [extra release]; [iset release];

    /* 2. Large (>256) heap fallback frees cleanly, including objectsAtIndexes: exception. */
    NSArray *a300 = make_arr([NSArray class], 300, 0);
    NSIndexSet *bigSet = [NSIndexSet indexSet];
    for (NSUInteger i = 0; i < 270; i++) [bigSet addIndex:i];
    [bigSet addIndex:999];
    reset();
    NSArray *big = [a300 arrayByAddingObjectsFromArray:a300];
    int threw = 0;
    @try { (void)[a300 objectsAtIndexes:bigSet]; } @catch (NSException *e) { threw = ([e name] == NSRangeException); }
    ck(g_mallocs >= 2 && g_live_allocs == 0 && [big count] == 600 && threw,
       "large (>256) heap fallback and exception path free cleanly");
    [bigSet release]; [a300 release];

    /* 3. initWithArray:range:copyItems:YES respects range, raises on OOB, frees copies. */
    NSUInteger before_items = g_live_copy_items;
    NSArray *sub = [[NSArray alloc] initWithArray:a8 range:NSMakeRange(2, 3) copyItems:YES];
    NSUInteger sub_count = [sub count];
    NSUInteger during_items = g_live_copy_items;
    [sub release];
    int bad_rng = 0;
    @try { (void)[[NSArray alloc] initWithArray:a8 range:NSMakeRange(6, 5) copyItems:NO]; }
    @catch (NSException *e) { bad_rng = ([e name] == NSRangeException); }
    ck(sub_count == 3 && during_items == before_items + 3, "initWithArray:range:copyItems: copies slice");
    ck(g_live_copy_items == before_items && bad_rng, "initWithArray:range:copyItems: frees copies and checks range");
    [a8 release];

    /* 4. O(N) backward removals + removeObjectsInArray: (0/1/many) + inRange fixes. */
    NSMutableArray *rem = (NSMutableArray *)make_arr([NSMutableArray class], 40, 1);
    Item *t0 = [Item withTag:0];
    reset();
    [rem removeObject:t0 inRange:NSMakeRange(0, 40)];
    ck([rem count] == 36 && g_remove_at_calls == 4 && g_obj_at_index_calls == 40,
       "removeObject:inRange: removes all 4 matches in single O(N) pass");

    Item *idTok = [Item withTag:77];
    [rem insertObject:idTok atIndex:1];
    [rem insertObject:idTok atIndex:5];
    [rem insertObject:idTok atIndex:10];
    reset();
    int id_threw = 0;
    @try { [rem removeObjectIdenticalTo:idTok inRange:NSMakeRange(0, [rem count])]; }
    @catch (NSException *e) { id_threw = 1; }
    ck(!id_threw && [rem count] == 36 && g_remove_at_calls == 3 && g_obj_at_index_calls == 39,
       "removeObjectIdenticalTo:inRange: removes all identical in single pass");
    [idTok release];

    Item *t5 = [Item withTag:5];
    reset();
    NSArray *one = [[NSArray alloc] initWithObjects:(const id *)&t5 count:1];
    [rem removeObjectsInArray:one];
    ck(g_nsset_inits == 0 && [rem count] == 32, "removeObjectsInArray: 1-element removes matches without NSSet");
    [one release]; [t5 release];

    Item *k1 = [Item withTag:1], *k2 = [Item withTag:2];
    const id twoBuf[2] = {k1, k2};
    NSArray *two = [[NSArray alloc] initWithObjects:twoBuf count:2];
    reset();
    [rem removeObjectsInArray:two];
    ck([rem count] == 24 && g_nsset_inits == 1 && g_obj_at_index_calls == 34,
       "removeObjectsInArray: many elements runs in single backward pass");
    [two release]; [k1 release]; [k2 release]; [rem release]; [t0 release];

    /* 5. setArray:self no-op and sole-ref other inside self (no UAF). */
    NSMutableArray *owner = (NSMutableArray *)make_arr([NSMutableArray class], 2, 1);
    NSMutableArray *inner = (NSMutableArray *)make_arr([NSMutableArray class], 3, 1);
    [owner replaceObjectAtIndex:0 withObject:inner];
    [inner release];
    reset();
    [owner setArray:owner];
    ck([owner count] == 2, "setArray:self preserves elements");
    [owner setArray:inner];
    ck([owner count] == 3 && g_dead_messages == 0, "setArray:other with sole ref in self has no UAF");
    [owner release];

    /* 6. __NSCFArray bulk CFArrayReplaceValues + immutability + nil safety. */
    __NSCFArray *cf = (__NSCFArray *)make_arr([__NSCFArray class], 4, 1);
    __NSCFArray *cf2 = (__NSCFArray *)make_arr([__NSCFArray class], 5, 1);
    reset();
    [cf addObjectsFromArray:cf2];
    ck([cf count] == 9 && g_cf_replace_calls == 1 && g_cf_append_calls == 0,
       "__NSCFArray addObjectsFromArray: uses single CFArrayReplaceValues");
    reset();
    [cf addObjectsFromArray:cf];
    ck([cf count] == 18 && g_cf_replace_calls == 1,
       "__NSCFArray addObjectsFromArray:self doubles cleanly");
    reset();
    [cf setArray:cf2];
    ck([cf count] == 5 && g_cf_replace_calls == 1,
       "__NSCFArray setArray: uses single CFArrayReplaceValues");
    reset();
    [cf setArray:cf];
    ck([cf count] == 5 && g_cf_replace_calls == 0, "__NSCFArray setArray:self is no-op");

    __NSCFArray *imm = (__NSCFArray *)make_arr([__NSCFArray class], 2, 0);
    int imm_ok = 0;
    reset();
    @try { [imm setArray:imm]; } @catch (NSException *e) { imm_ok++; }
    @try { [imm addObjectsFromArray:nil]; } @catch (NSException *e) { imm_ok++; }
    @try { [imm replaceObjectsInRange:NSMakeRange(0, 0) withObjects:NULL count:0]; } @catch (NSException *e) { imm_ok++; }
    ck(imm_ok == 3 && g_invalid_mutation_calls == 3,
       "__NSCFArray rejects immutable mutation even on self/empty");
    [imm release];

    id badBuf[2] = { [Item withTag:1], [Item withTag:2] };
    NilArray *nilArr = [[NilArray alloc] initWithObjects:badBuf count:2];
    [badBuf[0] release]; [badBuf[1] release];
    int nil_threw = 0;
    @try { [cf addObjectsFromArray:nilArr]; } @catch (NSException *e) { nil_threw = ([e name] == NSInvalidArgumentException); }
    ck(nil_threw && [cf count] == 5, "__NSCFArray addObjectsFromArray: rejects nil without mutating");
    [nilArr release]; [cf release]; [cf2 release];

    /* 7. Concurrent enumeration does not double-run serial loop. */
    NSArray *conc = make_arr([NSArray class], 5, 0);
    __block int pred_calls = 0;
    NSUInteger found = [conc indexOfObjectWithOptions:NSEnumerationConcurrent
                                          passingTest:^BOOL(id o, NSUInteger idx, BOOL *stop) {
        (void)o; (void)stop; pred_calls++; return idx == 3;
    }];
    int idx_calls = 0;
    __block int *pcalls = &idx_calls;
    NSIndexSet *cset = [conc indexesOfObjectsWithOptions:NSEnumerationConcurrent
                                             passingTest:^BOOL(id o, NSUInteger idx, BOOL *stop) {
        (void)o; (void)stop; (*pcalls)++; return idx == 1 || idx == 4;
    }];
    ck(found == 3 && pred_calls == 4, "indexOfObjectWithOptions:NSEnumerationConcurrent runs once");
    ck([cset count] == 2 && idx_calls == 5, "indexesOfObjectsWithOptions:NSEnumerationConcurrent runs once");
    [conc release];

    run_extra_tests();

    ck(!g_table_overflow, "mock object table did not overflow");
    ck(g_dead_messages == 0, "zero dead messages");
    return g_fails != 0;
}
