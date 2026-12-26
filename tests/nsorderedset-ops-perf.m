// Tests for NSOrderedSet / NSMutableOrderedSet hashing, stack buffers, bulk ops, and bug fixes.
#import <Foundation/Foundation.h>
#include <limits.h>
#include <stdio.h>

static int g_failures;

static void check(const char *label, int ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    g_failures += !ok;
}

/* Not in the public header: without the declaration a negative amount is passed as an int. */
@interface NSMutableOrderedSet (RollObjects)
- (void)rollObjectsInRange:(NSRange)range by:(NSInteger)amount;
@end

@interface CollisionKey : NSObject <NSCopying>
{
    NSInteger _value;
    NSUInteger _customHash;
}
@property (nonatomic, readonly) NSInteger value;
@property (nonatomic, readonly) NSUInteger customHash;
+ (instancetype)keyWithValue:(NSInteger)v hash:(NSUInteger)h;
@end

@implementation CollisionKey
- (instancetype)initWithValue:(NSInteger)v hash:(NSUInteger)h
{
    self = [super init];
    if (self)
    {
        _value = v;
        _customHash = h;
    }
    return self;
}
+ (instancetype)keyWithValue:(NSInteger)v hash:(NSUInteger)h
{
    return [[[self alloc] initWithValue:v hash:h] autorelease];
}
- (NSUInteger)hash { return _customHash; }
- (BOOL)isEqual:(id)other
{
    return [other isKindOfClass:[CollisionKey class]] && ((CollisionKey *)other)->_value == _value;
}
- (id)copyWithZone:(NSZone *)zone
{
    return [[CollisionKey allocWithZone:zone] initWithValue:_value hash:_customHash];
}
@end

static int orderedSetEqualsArray(NSOrderedSet *os, NSArray *expected)
{
    return [os count] == [expected count] && [[os array] isEqualToArray:expected];
}

int main(void)
{
    @autoreleasepool {
        // 1. __NSOrderedSetI duplicates, collisions, and lookup.
        CollisionKey *k1 = [CollisionKey keyWithValue:1 hash:42];
        CollisionKey *k2 = [CollisionKey keyWithValue:2 hash:42];
        CollisionKey *k3 = [CollisionKey keyWithValue:3 hash:42];
        CollisionKey *k1dup = [CollisionKey keyWithValue:1 hash:42];
        CollisionKey *kMiss = [CollisionKey keyWithValue:99 hash:42];
        NSOrderedSet *imm = [NSOrderedSet orderedSetWithObjects:k1, k1dup, k2, k3, k2, nil];
        check("immutable dedup count", [imm count] == 3);
        check("immutable collision lookup k2", [imm indexOfObject:k2] == 1);
        check("immutable collision lookup k3", [imm indexOfObject:k3] == 2);
        check("immutable equal non-identical lookup", [imm indexOfObject:k1dup] == 0);
        check("immutable collision miss", [imm indexOfObject:kMiss] == NSNotFound);
        check("immutable indexOfObject:inRange: hit", [imm indexOfObject:k2 inRange:NSMakeRange(1, 2)] == 1);
        check("immutable indexOfObject:inRange: miss", [imm indexOfObject:k1 inRange:NSMakeRange(1, 2)] == NSNotFound);

        // Large immutable (> STACK_BUFFER_SIZE)
        NSMutableArray *bigArr = [NSMutableArray array];
        for (NSInteger i = 0; i < 400; i++)
            [bigArr addObject:[CollisionKey keyWithValue:i hash:(NSUInteger)(i % 7)]];
        NSOrderedSet *bigImm = [NSOrderedSet orderedSetWithArray:bigArr];
        check("large immutable count", [bigImm count] == 400);
        check("large immutable lookup 399", [bigImm indexOfObject:[CollisionKey keyWithValue:399 hash:(399 % 7)]] == 399);
        check("large immutable lookup miss", [bigImm indexOfObject:[CollisionKey keyWithValue:999 hash:0]] == NSNotFound);

        // 2. __NSOrderedSetM equal non-identical lookup/contains, bulk clear & range remove.
        NSMutableOrderedSet *mut = [NSMutableOrderedSet orderedSetWithObjects:k1, k2, k3, nil];
        check("mutable contains equal non-identical", [mut containsObject:k1dup]);
        check("mutable indexOf equal non-identical", [mut indexOfObject:k1dup] == 0);
        check("mutable setObject:atIndex:count appends", ({ [mut setObject:@4 atIndex:3]; [mut count] == 4; }));
        [mut setOrderedSet:mut];
        check("mutable setOrderedSet:self keeps elements", [mut count] == 4);
        [mut removeObjectsInRange:NSMakeRange(1, 2)];
        check("mutable removeObjectsInRange", orderedSetEqualsArray(mut, @[k1, @4]));
        check("mutable removed key absent", ![mut containsObject:k2]);
        [mut removeAllObjects];
        check("mutable removeAllObjects", [mut count] == 0 && ![mut containsObject:k1]);

        // 3. nil equality, intersects, isSubset.
        NSOrderedSet *empty = [NSOrderedSet orderedSet];
        check("empty isEqualToOrderedSet:nil is NO", ![empty isEqualToOrderedSet:nil]);
        check("empty isSubsetOfOrderedSet:nil is YES", [empty isSubsetOfOrderedSet:nil]);
        NSOrderedSet *small = [NSOrderedSet orderedSetWithObjects:@2, @4, nil];
        NSOrderedSet *large = [NSOrderedSet orderedSetWithObjects:@1, @2, @3, @4, @5, nil];
        check("large intersectsOrderedSet:small", [large intersectsOrderedSet:small]);
        check("small isSubsetOfOrderedSet:large", [small isSubsetOfOrderedSet:large]);
        check("large not subset of small", ![large isSubsetOfOrderedSet:small]);
        check("large intersectsSet:small", [large intersectsSet:[NSSet setWithObject:@4]]);

        // 4. Enumeration/search off-by-one & concurrent return.
        NSOrderedSet *nums = [NSOrderedSet orderedSetWithObjects:@10, @20, @30, @40, nil];
        NSUInteger idxFound = [nums indexOfObjectWithOptions:0 passingTest:^BOOL(id o, NSUInteger i, BOOL *stop) {
            return [o integerValue] == 30;
        }];
        check("indexOfObjectWithOptions forward", idxFound == 2);
        NSIndexSet *idxs = [nums indexesOfObjectsWithOptions:0 passingTest:^BOOL(id o, NSUInteger i, BOOL *stop) {
            return [o integerValue] >= 30;
        }];
        check("indexesOfObjectsWithOptions forward", [idxs count] == 2 && [idxs containsIndex:2] && [idxs containsIndex:3]);
        NSUInteger concFound = [nums indexOfObjectWithOptions:NSEnumerationConcurrent passingTest:^BOOL(id o, NSUInteger i, BOOL *stop) {
            return [o integerValue] == 20;
        }];
        check("indexOfObjectWithOptions concurrent", concFound == 1);

        // 5. sortedArrayFromRange and reverseObjectEnumerator.
        NSOrderedSet *unsorted = [NSOrderedSet orderedSetWithObjects:@5, @3, @4, @1, @2, nil];
        NSArray *subSorted = [unsorted sortedArrayFromRange:NSMakeRange(1, 3) options:0 usingComparator:^NSComparisonResult(id a, id b) {
            return [a compare:b];
        }];
        check("sortedArrayFromRange partial", [subSorted isEqualToArray:@[@1, @3, @4]]);
        NSEnumerator *rev = [nums reverseObjectEnumerator];
        check("reverseObjectEnumerator non-nil", rev != nil);
        NSMutableArray *revOut = [NSMutableArray array];
        id obj;
        while ((obj = [rev nextObject]) != nil)
            [revOut addObject:obj];
        check("reverseObjectEnumerator order", [revOut isEqualToArray:@[@40, @30, @20, @10]]);

        // 6. intersectOrderedSet / intersectSet (wrong-index bug).
        NSMutableOrderedSet *im1 = [NSMutableOrderedSet orderedSetWithObjects:@1, @2, @3, @4, @5, nil];
        [im1 intersectOrderedSet:[NSOrderedSet orderedSetWithObjects:@2, @4, nil]];
        check("intersectOrderedSet keeps matches", orderedSetEqualsArray(im1, @[@2, @4]));
        NSMutableOrderedSet *im2 = [NSMutableOrderedSet orderedSetWithObjects:@1, @2, @3, @4, @5, nil];
        [im2 intersectSet:[NSSet setWithObjects:@1, @5, nil]];
        check("intersectSet keeps matches", orderedSetEqualsArray(im2, @[@1, @5]));
        [im2 intersectOrderedSet:im2];
        check("intersectOrderedSet:self noop", orderedSetEqualsArray(im2, @[@1, @5]));

        // 7. sortRange partial, rollObjectsInRange pos/neg/NSIntegerMin.
        NSMutableOrderedSet *sm = [NSMutableOrderedSet orderedSetWithObjects:@9, @4, @2, @3, @8, nil];
        [sm sortRange:NSMakeRange(1, 3) options:0 usingComparator:^NSComparisonResult(id a, id b) {
            return [a compare:b];
        }];
        check("sortRange partial", orderedSetEqualsArray(sm, @[@9, @2, @3, @4, @8]));

        NSMutableOrderedSet *rm = [NSMutableOrderedSet orderedSetWithObjects:@0, @1, @2, @3, @4, nil];
        [rm rollObjectsInRange:NSMakeRange(0, 5) by:1];
        check("rollObjectsInRange +1", orderedSetEqualsArray(rm, @[@4, @0, @1, @2, @3]));
        [rm rollObjectsInRange:NSMakeRange(0, 5) by:-1];
        check("rollObjectsInRange -1", orderedSetEqualsArray(rm, @[@0, @1, @2, @3, @4]));
        [rm rollObjectsInRange:NSMakeRange(0, 5) by:NSIntegerMin];
#if LONG_MIN == -9223372036854775807LL - 1
        check("rollObjectsInRange NSIntegerMin exact order", orderedSetEqualsArray(rm, @[@3, @4, @0, @1, @2]));
#else
        check("rollObjectsInRange NSIntegerMin no crash", [rm count] == 5);
#endif

        // 8. Ranged replaceObjects / insertObjects / removeObjects.
        NSMutableOrderedSet *rr = [NSMutableOrderedSet orderedSetWithObjects:@1, @2, @3, @4, nil];
        [rr replaceObjectsInRange:NSMakeRange(1, 2) withObjectsFromArray:@[@10, @20, @30, @40] range:NSMakeRange(1, 2)];
        check("replaceObjectsInRange:withObjectsFromArray:range:", orderedSetEqualsArray(rr, @[@1, @20, @30, @4]));
        [rr replaceObjectsInRange:NSMakeRange(1, 2) withObjectsFromOrderedSet:[NSOrderedSet orderedSetWithObjects:@7, @8, @9, nil] range:NSMakeRange(0, 2)];
        check("replaceObjectsInRange:withObjectsFromOrderedSet:range:", orderedSetEqualsArray(rr, @[@1, @7, @8, @4]));
        [rr insertObjectsFromArray:@[@100, @200, @300] range:NSMakeRange(1, 1) atIndex:2];
        check("insertObjectsFromArray:range:atIndex:", orderedSetEqualsArray(rr, @[@1, @7, @200, @8, @4]));
        [rr removeObjectsInArray:@[@7, @8, @4] range:NSMakeRange(0, 2)];
        check("removeObjectsInArray:range:", orderedSetEqualsArray(rr, @[@1, @200, @4]));
        [rr removeObjectsInRange:NSMakeRange(0, 2) inArray:@[@1, @200, @4]];
        check("removeObjectsInRange:inArray:", orderedSetEqualsArray(rr, @[@4]));

        // 9. moveObjectsAtIndexes:toIndex: and self-aliasing removeObjectsInOrderedSet*.
        NSMutableOrderedSet *mv = [NSMutableOrderedSet orderedSetWithObjects:@1, @2, @3, @4, nil];
        NSMutableIndexSet *mvIdxs = [NSMutableIndexSet indexSet];
        [mvIdxs addIndex:0];
        [mvIdxs addIndex:1];
        [mv moveObjectsAtIndexes:mvIdxs toIndex:2];
        check("moveObjectsAtIndexes:toIndex: valid", orderedSetEqualsArray(mv, @[@3, @4, @1, @2]));
        [mv removeObjectsInRange:NSMakeRange(0, 2) inOrderedSet:mv range:NSMakeRange(1, 2)];
        check("removeObjectsInRange:inOrderedSet:self overlap", orderedSetEqualsArray(mv, @[@3, @1, @2]));
        [mv removeObjectsInOrderedSet:mv];
        check("removeObjectsInOrderedSet:self clears", [mv count] == 0);
    }
    printf("%s (%d failures)\n", g_failures ? "FAILED" : "ALL PASSED", g_failures);
    return g_failures ? 1 : 0;
}
