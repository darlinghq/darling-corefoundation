// CFLAGS: -framework Foundation
/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// -[NSMutableDictionary initWithObjects:forKeys:count:] with 1000 keys: contents, duplicate keys (the last value wins,
// as CFDictionarySetValue replaces), the empty input, growth past the presized capacity, and the time of 1000 builds.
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
        id keys[N], vals[N];
        for (int i = 0; i < N; i++) {
            keys[i] = [NSString stringWithFormat:@"key-%d", i];
            vals[i] = [NSNumber numberWithInt:i];
        }

        NSMutableDictionary *d = [[[NSMutableDictionary alloc] initWithObjects:vals forKeys:keys count:N] autorelease];
        BOOL ok = [d count] == N;
        for (int i = 0; i < N && ok; i++)
            ok = [d[keys[i]] isEqual:vals[i]];
        check_result("1000 keys with their values", ok);

        id dk[3] = { @"k", [NSString stringWithFormat:@"k"], @"j" };
        id dv[3] = { @1, @2, @3 };
        NSMutableDictionary *dup = [[[NSMutableDictionary alloc] initWithObjects:dv forKeys:dk count:3] autorelease];
        check_result("duplicate keys collapse, last value wins", [dup count] == 2 && [dup[@"k"] isEqual:@2] && [dup[@"j"] isEqual:@3]);
        for (id k in [dup allKeys])
            [dup removeObjectForKey:k];
        check_result("removed down to empty", [dup count] == 0);
        dup[@"again"] = @1;
        check_result("refilled after empty", [dup count] == 1);

        NSMutableDictionary *empty = [[[NSMutableDictionary alloc] initWithObjects:vals forKeys:keys count:0] autorelease];
        check_result("empty input gives empty dictionary", [empty count] == 0);
        empty[@"x"] = @1;
        check_result("empty dictionary accepts objects", [empty count] == 1);

        for (int i = 0; i < 5000; i++)
            d[[NSString stringWithFormat:@"grow-%d", i]] = @(i);
        BOOL grown = [d count] == N + 5000;
        for (int i = 0; i < 5000 && grown; i += 7)
            grown = [d[[NSString stringWithFormat:@"grow-%d", i]] isEqual:@(i)];
        check_result("grows past presized capacity", grown && [d[@"key-500"] isEqual:@500]);

        struct timespec t0, t1;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        NSUInteger total = 0;
        for (int r = 0; r < ROUNDS; r++) {
            @autoreleasepool {
                total += [[[NSMutableDictionary alloc] initWithObjects:vals forKeys:keys count:N] autorelease].count;
            }
        }
        clock_gettime(CLOCK_MONOTONIC, &t1);
        double ms = (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
        check_result("all rounds had 1000 entries", total == (NSUInteger)N * ROUNDS);
        printf("TIME %d x initWithObjects:forKeys:count:(%d) = %.1f ms\n", ROUNDS, N, ms);
    }
    return failures ? 1 : 0;
}
