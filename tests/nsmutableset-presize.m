// CFLAGS: -framework Foundation
/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// +[NSMutableSet setWithArray:] with 1000 distinct strings: count, membership, and the time of 1000 builds.
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <time.h>

static int failures;

static void check_result(const char *label, BOOL ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    failures += !ok;
}

int main(void)
{
    @autoreleasepool {
        enum { N = 1000, ROUNDS = 1000 };
        NSMutableArray *items = [NSMutableArray array];
        for (int i = 0; i < N; i++)
            [items addObject:[NSString stringWithFormat:@"item-%d", i]];

        NSMutableSet *set = [NSMutableSet setWithArray:items];
        check_result("count is 1000", [set count] == N);

        BOOL all = YES;
        for (NSString *s in items)
            all = all && [set containsObject:s];
        check_result("every item is a member", all);
        check_result("absent item is not a member", ![set containsObject:@"item-1000"]);

        [set addObject:@"extra"];
        [set removeObject:@"item-0"];
        check_result("set stays mutable", [set count] == N && [set containsObject:@"extra"] && ![set containsObject:@"item-0"]);

        // Duplicates: repeated and equal-but-distinct objects collapse, then shrink to empty and refill.
        NSMutableArray *dups = [NSMutableArray array];
        for (int i = 0; i < 300; i++) {
            [dups addObject:[NSString stringWithFormat:@"dup-%d", i % 100]];
            [dups addObject:items[i % 10]];
        }
        NSMutableSet *dset = [NSMutableSet setWithArray:dups];
        check_result("duplicates dedupe to 110", [dset count] == 110);
        for (NSString *s in [dset allObjects])
            [dset removeObject:s];
        check_result("removed down to empty", [dset count] == 0);
        for (NSString *s in items)
            [dset addObject:s];
        check_result("refilled after empty", [dset count] == N && [dset containsObject:@"item-999"]);

        NSMutableSet *empty = [NSMutableSet setWithArray:@[]];
        check_result("empty input gives empty set", [empty count] == 0);
        [empty addObject:@"x"];
        check_result("empty set accepts objects", [empty count] == 1 && [empty containsObject:@"x"]);

        // Growth well past the presized capacity.
        NSMutableSet *grow = [NSMutableSet setWithArray:items];
        for (int i = 0; i < 5000; i++)
            [grow addObject:[NSString stringWithFormat:@"grow-%d", i]];
        BOOL grown = [grow count] == N + 5000;
        for (int i = 0; i < 5000 && grown; i += 7)
            grown = [grow containsObject:[NSString stringWithFormat:@"grow-%d", i]];
        check_result("grows past presized capacity", grown && [grow containsObject:@"item-500"]);

        struct timespec a, b;
        clock_gettime(CLOCK_MONOTONIC, &a);
        NSUInteger total = 0;
        for (int r = 0; r < ROUNDS; r++) {
            @autoreleasepool {
                total += [[NSMutableSet setWithArray:items] count];
            }
        }
        clock_gettime(CLOCK_MONOTONIC, &b);
        double ms = (b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6;
        check_result("all rounds had 1000 members", total == (NSUInteger)N * ROUNDS);
        printf("TIME %d x setWithArray:(%d) = %.1f ms\n", ROUNDS, N, ms);
    }
    return failures ? 1 : 0;
}
