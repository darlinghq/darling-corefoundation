/* Host unit-test harness for NSOrderedSet.m. */
#include "mock.h"

#define malloc track_malloc
#define calloc track_calloc
#define free track_free

#include "hash_tables.inc"
#include "helpers.inc"

@interface NSOrderedSet : NSObject
+ (id)orderedSetWithObjects:(id)firstObj, ...;
- (id)initWithObjects:(const id *)objects count:(NSUInteger)count;
- (id)initWithObjects:(id)firstObj, ...;
- (id)initWithOrderedSet:(NSOrderedSet *)os range:(NSRange)r copyItems:(BOOL)c;
- (id)initWithArray:(NSArray *)a range:(NSRange)r copyItems:(BOOL)c;
- (id)initWithSet:(NSSet *)s copyItems:(BOOL)c;
- (NSUInteger)count;
- (id)objectAtIndex:(NSUInteger)idx;
- (NSUInteger)indexOfObject:(id)obj;
- (NSUInteger)indexOfObject:(id)obj inRange:(NSRange)r;
- (BOOL)containsObject:(id)obj;
- (void)getObjects:(id *)objs range:(NSRange)r;
- (NSArray *)allObjects;
- (NSArray *)objectsAtIndexes:(NSIndexSet *)idxs;
- (BOOL)isEqualToOrderedSet:(NSOrderedSet *)other;
- (BOOL)intersectsOrderedSet:(NSOrderedSet *)other;
- (BOOL)intersectsSet:(NSSet *)set;
- (BOOL)isSubsetOfOrderedSet:(NSOrderedSet *)other;
- (BOOL)isSubsetOfSet:(NSSet *)set;
- (void)enumerateObjectsWithOptions:(NSEnumerationOptions)opts usingBlock:(void (^)(id, NSUInteger, BOOL *))blk;
- (NSUInteger)indexOfObjectWithOptions:(NSEnumerationOptions)opts passingTest:(BOOL (^)(id, NSUInteger, BOOL *))pred;
- (NSIndexSet *)indexesOfObjectsWithOptions:(NSEnumerationOptions)opts passingTest:(BOOL (^)(id, NSUInteger, BOOL *))pred;
- (NSArray *)sortedArrayFromRange:(NSRange)r options:(NSSortOptions)opts usingComparator:(NSComparator)cmptr;
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)st objects:(id *)buf count:(NSUInteger)cnt;
@end

@interface NSMutableOrderedSet : NSOrderedSet
- (void)insertObject:(id)obj atIndex:(NSUInteger)idx;
- (void)insertObjects:(const id *)objs count:(NSUInteger)cnt atIndex:(NSUInteger)idx;
- (void)insertObjects:(NSArray *)arr atIndexes:(NSIndexSet *)idxs;
- (void)insertObjectsFromSet:(NSSet *)set atIndex:(NSUInteger)idx;
- (void)insertObjectsFromOrderedSet:(NSOrderedSet *)os atIndex:(NSUInteger)idx;
- (void)insertObjectsFromOrderedSet:(NSOrderedSet *)os range:(NSRange)r atIndex:(NSUInteger)idx;
- (void)insertObjectsFromArray:(NSArray *)arr atIndex:(NSUInteger)idx;
- (void)insertObjectsFromArray:(NSArray *)arr range:(NSRange)r atIndex:(NSUInteger)idx;
- (void)removeObjectAtIndex:(NSUInteger)idx;
- (void)removeObjectsInRange:(NSRange)r;
- (void)removeObjectsAtIndexes:(NSIndexSet *)idxs;
- (void)removeAllObjects;
- (void)removeObjectsInArray:(NSArray *)arr range:(NSRange)r;
- (void)removeObjectsInRange:(NSRange)r inArray:(NSArray *)arr;
- (void)removeObjectsInRange:(NSRange)r inArray:(NSArray *)arr range:(NSRange)ar;
- (void)removeObjectsInRange:(NSRange)r inSet:(NSSet *)set;
- (void)removeObjectsInOrderedSet:(NSOrderedSet *)os range:(NSRange)r;
- (void)removeObjectsInRange:(NSRange)r inOrderedSet:(NSOrderedSet *)os;
- (void)removeObjectsInRange:(NSRange)r inOrderedSet:(NSOrderedSet *)os range:(NSRange)or_;
- (void)replaceObjectAtIndex:(NSUInteger)idx withObject:(id)obj;
- (void)replaceObjectsInRange:(NSRange)r withObjects:(const id *)objs count:(NSUInteger)cnt;
- (void)replaceObjectsAtIndexes:(NSIndexSet *)idxs withObjects:(NSArray *)arr;
- (void)replaceObjectsInRange:(NSRange)r withObjectsFromSet:(NSSet *)set;
- (void)replaceObjectsInRange:(NSRange)r withObjectsFromOrderedSet:(NSOrderedSet *)os;
- (void)replaceObjectsInRange:(NSRange)r withObjectsFromOrderedSet:(NSOrderedSet *)os range:(NSRange)nr;
- (void)replaceObjectsInRange:(NSRange)r withObjectsFromArray:(NSArray *)arr;
- (void)replaceObjectsInRange:(NSRange)r withObjectsFromArray:(NSArray *)arr range:(NSRange)nr;
- (void)moveObjectsAtIndexes:(NSIndexSet *)idxs toIndex:(NSUInteger)idx;
- (void)setObject:(id)obj atIndex:(NSUInteger)idx;
- (void)setOrderedSet:(NSOrderedSet *)os;
- (void)intersectOrderedSet:(NSOrderedSet *)os;
- (void)intersectSet:(NSSet *)set;
- (void)sortRange:(NSRange)r options:(NSSortOptions)opts usingComparator:(NSComparator)cmptr;
- (void)rollObjectsInRange:(NSRange)r by:(NSInteger)amt;
- (void)_mutate;
@end

@interface __NSPlaceholderOrderedSet : NSMutableOrderedSet
+ (id)immutablePlaceholder; + (id)mutablePlaceholder;
@end
@interface __NSOrderedSetI : NSOrderedSet { unsigned int _used:26; unsigned int _szidx:6; }
+ (id)__new:(const id *)addr :(NSUInteger)count :(BOOL)tbd;
@end
@interface __NSOrderedSetM : NSMutableOrderedSet { NSUInteger _used; CFBasicHashRef _set; NSMutableArray *_array; }
+ (id)__new:(const id *)addr :(NSUInteger)count :(BOOL)cfRelease;
@end
@interface __NSOrderedSetReverseEnumerator : NSEnumerator { NSOrderedSet *_obj; NSUInteger _idx; }
- (id)initWithObject:(id)object;
@end

static __NSPlaceholderOrderedSet *immutablePlaceholder = nil;
static __NSPlaceholderOrderedSet *mutablePlaceholder = nil;

@implementation __NSPlaceholderOrderedSet
#include "ph.inc"
@end

@implementation __NSOrderedSetI
#include "imm.inc"
@end

@implementation __NSOrderedSetM
#include "mut.inc"
@end

@implementation __NSOrderedSetReverseEnumerator
#include "rev.inc"
@end

@implementation NSOrderedSet
+ (id)allocWithZone:(NSZone *)z {
    (void)z;
    if (self == [NSOrderedSet class]) return [__NSPlaceholderOrderedSet immutablePlaceholder];
    if (self == [NSMutableOrderedSet class]) return [__NSPlaceholderOrderedSet mutablePlaceholder];
    return [super allocWithZone:z];
}
- (id)initWithObjects:(const id *)objs count:(NSUInteger)cnt { (void)objs; (void)cnt; return nil; }
- (NSUInteger)count { return 0; }
- (id)objectAtIndex:(NSUInteger)i { (void)i; return nil; }
- (NSUInteger)indexOfObject:(id)o { (void)o; return NSNotFound; }
- (BOOL)isNSOrderedSet__ { return YES; }
- (BOOL)containsObject:(id)o { return [self indexOfObject:o] != NSNotFound; }
- (void)getObjects:(id *)buf range:(NSRange)r { for (NSUInteger i = 0; i < r.length; i++) buf[i] = [self objectAtIndex:r.location + i]; }
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)st objects:(id *)buf count:(NSUInteger)cnt {
    if (st->state == (unsigned long)-1) return 0;
    if (st->state == 0) { st->mutationsPtr = &st->extra[0]; st->extra[0] = [self count]; }
    st->itemsPtr = buf;
    NSUInteger n = st->extra[0] - st->state; if (n > cnt) n = cnt;
    if (n) [self getObjects:buf range:NSMakeRange(st->state, n)];
    st->state = (st->state + n >= st->extra[0]) ? -1 : st->state + n;
    return n;
}
#include "base.inc"
@end

@implementation NSMutableOrderedSet
- (void)_mutate {}
- (void)insertObject:(id)o atIndex:(NSUInteger)i { (void)o; (void)i; }
- (void)removeObjectAtIndex:(NSUInteger)i { (void)i; }
- (void)replaceObjectAtIndex:(NSUInteger)i withObject:(id)o { (void)i; (void)o; }
- (void)removeAllObjects { while ([self count]) [self removeObjectAtIndex:[self count] - 1]; }
- (void)insertObjects:(const id *)objs count:(NSUInteger)cnt atIndex:(NSUInteger)idx {
    NSUInteger before = [self count];
    for (NSUInteger i = 0; i < cnt; i++) [self insertObject:objs[i] atIndex:idx + [self count] - before];
}
- (void)removeObjectsAtIndexes:(NSIndexSet *)idxs {
    [idxs enumerateRangesWithOptions:NSEnumerationReverse usingBlock:^(NSRange r, BOOL *s) { (void)s; [self removeObjectsInRange:r]; }];
}
#include "mbase.inc"
@end

#undef malloc
#undef calloc
#undef free

static int g_pass = 0, g_fail = 0;
static void check(const char *name, int ok) {
    if (ok) g_pass++;
    else { g_fail++; printf("FAIL: %s\n", name); }
}
static int check_vals(NSOrderedSet *os, const NSInteger *exp, NSUInteger n) {
    if ([os count] != n) return 0;
    for (NSUInteger i = 0; i < n; i++) if ([(MockObj *)[os objectAtIndex:i] val] != exp[i]) return 0;
    return 1;
}
static int catch_name(void (^blk)(void), id expected) {
    @try { blk(); return 0; }
    @catch (NSException *e) { return [e name] == expected; }
}
static void reset_counters(void) {
    g_mallocs = g_frees = g_live_allocs = 0;
    g_fail_alloc = 0; g_fail_alloc_after = -1; g_fail_cf_alloc = 0;
    g_hash_calls = g_eq_calls = g_copy_calls = g_live_copies = 0;
    g_copy_throw_after = -1; g_hash_throw_after = -1;
    g_set_capacity_calls = g_last_set_capacity = g_find_calls = g_add_calls = g_remove_calls = g_remove_all_calls = 0;
    g_array_remove_at_calls = g_array_remove_range_calls = g_array_remove_all_calls = g_array_idx_ident_calls = 0;
}

int main(void) {
    /* 1. __NSOrderedSetI open-addressing, dedup, retain balance, stack fast-path. */
    reset_counters();
    MockObj *a = [MockObj val:1 hash:7], *b = [MockObj val:2 hash:7], *c = [MockObj val:3 hash:7], *aDup = [MockObj val:1 hash:7], *miss = [MockObj val:99 hash:7];
    id arr1[] = {a, aDup, b, c, b};
    NSOrderedSet *imm = [[NSOrderedSet alloc] initWithObjects:arr1 count:5];
    check("imm stack path zero temp mallocs", g_mallocs == 0);
    check("imm dedup count == 3", [imm count] == 3);
    check("imm collision lookup b == 1", [imm indexOfObject:b] == 1);
    check("imm collision lookup c == 2", [imm indexOfObject:c] == 2);
    check("imm equal non-identical lookup aDup == 0", [imm indexOfObject:aDup] == 0);
    check("imm collision miss == NSNotFound", [imm indexOfObject:miss] == NSNotFound);
    check("imm retain count a == 2 (no placeholder leak)", [a retainCount] == 2);
    check("imm retain count aDup == 1 (dup not leaked)", [aDup retainCount] == 1);
    check("imm retain count b == 2 (dup not leaked)", [b retainCount] == 2);
    [imm release];
    check("imm release restores a/b/c rc == 1", [a retainCount] == 1 && [b retainCount] == 1 && [c retainCount] == 1);

    /* 2. __NSOrderedSetI nil in initWithObjects:count: does not leak earlier items. */
    id arrNil[] = {a, b, nil};
    id *arrNilPtr = arrNil;
    check("imm nil throws", catch_name(^{ [[NSOrderedSet alloc] initWithObjects:arrNilPtr count:3]; }, NSInvalidArgumentException));
    check("imm nil does not leak a/b", [a retainCount] == 1 && [b retainCount] == 1);

    /* 3. __NSOrderedSetI > STACK_BUFFER_SIZE heap path + hash throw cleanup. */
    reset_counters();
    MockObj *big[200];
    for (int i = 0; i < 200; i++) big[i] = [MockObj val:i hash:(NSUInteger)(i % 5)];
    NSOrderedSet *bigImm = [[NSOrderedSet alloc] initWithObjects:big count:200];
    check("imm big count == 200 & live_allocs == 0", [bigImm count] == 200 && g_live_allocs == 0);
    check("imm big collision hit 199", [bigImm indexOfObject:[MockObj val:199 hash:4]] == 199);
    g_hash_throw_after = 5;
    int caught = 0;
    @try { [[NSOrderedSet alloc] initWithObjects:big count:200]; } @catch (NSException *e) { (void)e; caught = 1; }
    check("imm hash throw caught & frees temp heap", caught && g_live_allocs == 0);
    [bigImm release];

    /* 4. __NSOrderedSetM retain balance, presize, equal-non-identical, bulk ops. */
    reset_counters();
    NSMutableOrderedSet *mut = [[NSMutableOrderedSet alloc] initWithObjects:arr1 count:5];
    check("mut presized once with count 5", g_set_capacity_calls == 1 && g_last_set_capacity == 5);
    check("mut used single add path (no extra find)", g_add_calls == 5 && g_find_calls == 5);
    check("mut count == 3", [mut count] == 3);
    check("mut retain count a == 2 (no placeholder leak)", [a retainCount] == 2);
    check("mut contains equal non-identical aDup", [mut containsObject:aDup]);
    check("mut indexOf equal non-identical aDup == 0", [mut indexOfObject:aDup] == 0);
    g_array_remove_at_calls = 0; g_array_remove_range_calls = 0;
    [mut removeObjectsInRange:NSMakeRange(1, 2)];
    check("mut removeObjectsInRange uses bulk array op", g_array_remove_range_calls == 1 && g_array_remove_at_calls == 0 && [mut count] == 1);
    check("mut removed b absent", ![mut containsObject:b]);
    g_array_remove_all_calls = 0; g_remove_all_calls = 0;
    [mut removeAllObjects];
    check("mut removeAllObjects uses bulk ops", g_remove_all_calls == 1 && g_array_remove_all_calls == 1 && [mut count] == 0);
    check("mut empty does not leak a/b/c", [a retainCount] == 1 && [b retainCount] == 1 && [c retainCount] == 1);
    [mut release];

    /* 5. __NSOrderedSetM __new:NULL:hint does NOT call CFBasicHashSetCapacity. */
    reset_counters();
    NSMutableOrderedSet *hinted = [__NSOrderedSetM __new:NULL :100000 :NO];
    check("mut initWithCapacity skips CFBasicHashSetCapacity", g_set_capacity_calls == 0 && [hinted count] == 0);
    [hinted release];

    #include "harness-extra.inc"

    printf("RESULT: %d passed, %d failed (dead_msgs=%lu, live_allocs=%zu, live_copies=%lu)\n",
           g_pass, g_fail, (unsigned long)g_dead_messages, g_live_allocs, (unsigned long)g_live_copies);
    return g_fail ? 1 : 0;
}
