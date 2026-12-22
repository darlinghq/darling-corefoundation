// CFLAGS: -framework Foundation
/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// +[NSMutableArray arrayWithArray:] and -initWithObjects:count: on the mutable placeholder with 1000 objects:
// contents and order, the empty input, growth past the presized capacity, and the time of 1000 builds.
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
        id objs[N];
        NSMutableArray *items = [NSMutableArray array];
        for (int i = 0; i < N; i++) {
            objs[i] = [NSString stringWithFormat:@"item-%d", i];
            [items addObject:objs[i]];
        }

        NSMutableArray *a = [[[NSMutableArray alloc] initWithObjects:objs count:N] autorelease];
        BOOL same = [a count] == N;
        for (int i = 0; i < N && same; i++)
            same = [a objectAtIndex:i] == objs[i];
        check_result("1000 objects kept in order", same);

        NSMutableArray *dup = [[[NSMutableArray alloc] initWithObjects:(id[]){@"a", @"a", [NSString stringWithFormat:@"a"]} count:3] autorelease];
        check_result("duplicates are all kept", [dup count] == 3);
        while ([dup count])
            [dup removeLastObject];
        [dup addObject:@"b"];
        check_result("removed to empty then refilled", [dup count] == 1 && [dup[0] isEqual:@"b"]);

        NSMutableArray *empty = [[[NSMutableArray alloc] initWithObjects:objs count:0] autorelease];
        check_result("empty input gives empty array", [empty count] == 0);
        [empty addObject:@"x"];
        check_result("empty array accepts objects", [empty count] == 1);

        for (int i = 0; i < 5000; i++)
            [a addObject:[NSString stringWithFormat:@"grow-%d", i]];
        check_result("grows past presized capacity", [a count] == N + 5000 && [a[N + 4999] isEqual:@"grow-4999"] && [a[500] isEqual:@"item-500"]);

        [a insertObject:@"front" atIndex:0];
        check_result("insert at index 0", [a count] == N + 5001 && [a[0] isEqual:@"front"] && a[1] == objs[0] && a[N] == objs[N - 1]);
        [a removeObjectAtIndex:0];
        check_result("remove at index 0", [a count] == N + 5000 && a[0] == objs[0] && a[1] == objs[1]);

        NSMutableArray *c = [NSMutableArray arrayWithArray:items];
        check_result("arrayWithArray: matches", [c isEqualToArray:items]);

        struct timespec t0, t1;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        NSUInteger total = 0;
        for (int r = 0; r < ROUNDS; r++) {
            @autoreleasepool {
                total += [[[NSMutableArray alloc] initWithObjects:objs count:N] autorelease].count;
            }
        }
        clock_gettime(CLOCK_MONOTONIC, &t1);
        double ms = (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
        check_result("all rounds had 1000 members", total == (NSUInteger)N * ROUNDS);
        printf("TIME %d x initWithObjects:count:(%d) = %.1f ms\n", ROUNDS, N, ms);
    }
    return failures ? 1 : 0;
}
