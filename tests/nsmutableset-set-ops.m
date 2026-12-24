// CFLAGS: -framework Foundation
/*
 * Copyright (C) 2026 Cristian Magherusan-Stanciu
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Covers minusSet:, intersectSet:, unionSet:, setSet: on NSMutableSet and NSCountedSet
// (empty, disjoint, partial, self-aliasing, nil, >64 elements, immutable guard) and
// mutable binary plist dict/set round-trip.
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;

static void check_result(const char *label, BOOL ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    failures += !ok;
}

static NSMutableSet *make_range_set(int start, int count)
{
    NSMutableSet *s = [NSMutableSet setWithCapacity:(NSUInteger)count];
    for (int i = 0; i < count; i++) {
        [s addObject:[NSString stringWithFormat:@"k-%d", start + i]];
    }
    return s;
}

static BOOL set_has_range(NSSet *s, int start, int count)
{
    if ([s count] != (NSUInteger)count) {
        return NO;
    }
    for (int i = 0; i < count; i++) {
        if (![s containsObject:[NSString stringWithFormat:@"k-%d", start + i]]) {
            return NO;
        }
    }
    return YES;
}

static BOOL throws_on_block(void (^block)(void))
{
    @try {
        block();
        return NO;
    } @catch (NSException *e) {
        (void)e;
        return YES;
    }
}

int main(void)
{
    @autoreleasepool {
        // Basic NSMutableSet ops
        NSMutableSet *a = make_range_set(0, 5);
        [a minusSet:nil];
        check_result("minusSet:nil keeps elements", set_has_range(a, 0, 5));
        [a minusSet:make_range_set(3, 4)];
        check_result("minusSet: partial overlap", set_has_range(a, 0, 3));
        [a minusSet:a];
        check_result("minusSet:self clears set", [a count] == 0);

        NSMutableSet *b = make_range_set(0, 10);
        [b intersectSet:b];
        check_result("intersectSet:self keeps elements", set_has_range(b, 0, 10));
        [b intersectSet:make_range_set(4, 10)];
        check_result("intersectSet: partial overlap", set_has_range(b, 4, 6));
        [b intersectSet:nil];
        check_result("intersectSet:nil clears set", [b count] == 0);

        NSMutableSet *c = [NSMutableSet set];
        [c unionSet:nil];
        check_result("unionSet:nil keeps empty", [c count] == 0);
        [c unionSet:make_range_set(0, 80)];
        check_result("unionSet: into empty >64", set_has_range(c, 0, 80));
        [c unionSet:c];
        check_result("unionSet:self keeps elements", set_has_range(c, 0, 80));
        [c unionSet:make_range_set(50, 80)];
        check_result("unionSet: overlap >64", set_has_range(c, 0, 130));

        // >64 elements for intersectSet: and minusSet:
        [c intersectSet:make_range_set(40, 100)];
        check_result("intersectSet: >64", set_has_range(c, 40, 90));
        [c minusSet:make_range_set(100, 50)];
        check_result("minusSet: >64", set_has_range(c, 40, 60));

        // setSet:
        [c setSet:c];
        check_result("setSet:self does not wipe", set_has_range(c, 40, 60));
        [c setSet:make_range_set(1, 5)];
        check_result("setSet: replaces contents", set_has_range(c, 1, 5));
        [c setSet:nil];
        check_result("setSet:nil clears set", [c count] == 0);

        // initWithSet: / initWithArray: / allObjects stack & heap paths
        NSSet *small = [[NSSet alloc] initWithSet:make_range_set(0, 10) copyItems:NO];
        check_result("initWithSet: small", set_has_range(small, 0, 10));
        check_result("allObjects small count", [[small allObjects] count] == 10);
        [small release];

        NSSet *emptySet = [NSSet set];
        check_result("allObjects empty count", [[emptySet allObjects] count] == 0);

        NSMutableArray *smallArr = [NSMutableArray array];
        for (int i = 0; i < 10; i++) [smallArr addObject:[NSString stringWithFormat:@"k-%d", i]];
        NSSet *fromSmallArr = [[NSSet alloc] initWithArray:smallArr];
        check_result("initWithArray: small", set_has_range(fromSmallArr, 0, 10));
        [fromSmallArr release];

        NSMutableArray *bigArr = [NSMutableArray array];
        for (int i = 0; i < 100; i++) [bigArr addObject:[NSString stringWithFormat:@"k-%d", i]];
        NSSet *fromBigArr = [[NSSet alloc] initWithArray:bigArr];
        check_result("initWithArray: large", set_has_range(fromBigArr, 0, 100));
        [fromBigArr release];

        NSSet *large = [[NSSet alloc] initWithSet:make_range_set(0, 100) copyItems:YES];
        check_result("initWithSet:copyItems: large", set_has_range(large, 0, 100));
        check_result("allObjects large count", [[large allObjects] count] == 100);
        [large release];

        // Immutable NSSet guards (including other == nil)
        NSSet *imm = [NSSet setWithObject:@"x"];
        check_result("immutable minusSet raises", throws_on_block(^{ [(NSMutableSet *)imm minusSet:imm]; }));
        check_result("immutable intersectSet raises", throws_on_block(^{ [(NSMutableSet *)imm intersectSet:imm]; }));
        check_result("immutable unionSet raises", throws_on_block(^{ [(NSMutableSet *)imm unionSet:imm]; }));
        check_result("immutable setSet raises", throws_on_block(^{ [(NSMutableSet *)imm setSet:imm]; }));
        check_result("immutable minusSet:nil raises", throws_on_block(^{ [(NSMutableSet *)imm minusSet:nil]; }));
        check_result("immutable intersectSet:nil raises", throws_on_block(^{ [(NSMutableSet *)imm intersectSet:nil]; }));
        check_result("immutable unionSet:nil raises", throws_on_block(^{ [(NSMutableSet *)imm unionSet:nil]; }));
        check_result("immutable setSet:nil raises", throws_on_block(^{ [(NSMutableSet *)imm setSet:nil]; }));

        // NSCountedSet semantics (uses NSMutableSet category fallback)
        NSCountedSet *cs = [NSCountedSet set];
        [cs addObject:@"a"];
        [cs addObject:@"a"];
        [cs addObject:@"b"];
        [cs unionSet:[NSSet setWithObjects:@"a", @"c", nil]];
        check_result("counted unionSet does not bump existing", [cs countForObject:@"a"] == 2 && [cs countForObject:@"c"] == 1);
        [cs minusSet:cs];
        check_result("counted minusSet:self decrements by 1", [cs countForObject:@"a"] == 1 && [cs countForObject:@"b"] == 0 && [cs countForObject:@"c"] == 0);
        [cs setSet:cs];
        check_result("counted setSet:self preserves remaining", [cs countForObject:@"a"] == 1);

        // >128 absent elements in NSCountedSet intersectSet: (exercises malloc + realloc) and minusSet:self
        NSCountedSet *csBig = [NSCountedSet set];
        for (int i = 0; i < 160; i++) {
            NSString *k = [NSString stringWithFormat:@"k-%d", i];
            [csBig addObject:k];
            [csBig addObject:k];
        }
        [csBig intersectSet:make_range_set(10, 20)];
        check_result("counted intersectSet >128 decrements absent by 1", [csBig count] == 160 && [csBig countForObject:@"k-10"] == 2 && [csBig countForObject:@"k-9"] == 1);
        [csBig minusSet:csBig];
        check_result("counted minusSet:self >128", [csBig count] == 20 && [csBig countForObject:@"k-10"] == 1 && [csBig countForObject:@"k-9"] == 0);

        // Mutable binary plist dictionary round-trip (CFBinaryPList mutable dict presize)
        NSMutableDictionary *orig = [NSMutableDictionary dictionaryWithCapacity:120];
        for (int i = 0; i < 120; i++) {
            orig[[NSString stringWithFormat:@"p-%d", i]] = @(i);
        }
        NSError *err = nil;
        NSData *bplist = [NSPropertyListSerialization dataWithPropertyList:orig format:NSPropertyListBinaryFormat_v1_0 options:0 error:&err];
        check_result("bplist serialize ok", bplist != nil && err == nil);
        id decoded = [NSPropertyListSerialization propertyListWithData:bplist options:NSPropertyListMutableContainers format:NULL error:&err];
        check_result("bplist mutable dict round-trip", [decoded isKindOfClass:[NSMutableDictionary class]] && [decoded isEqualToDictionary:orig]);
    }
    return failures ? 1 : 0;
}
