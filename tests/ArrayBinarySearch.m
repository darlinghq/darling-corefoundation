/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// -indexOfObject:inSortedRange:options:usingComparator: of NSArray and NSOrderedSet, compared with a linear scan.
// The results match macOS 26.7.3 and 10.14.4 (where the options leave a choice, e.g. an insertion index among equal
// objects without a First or Last option, only the cases the contract defines are compared).
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;
static NSComparator cmp;

static void check_result(const char *label, BOOL ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    failures += !ok;
}

// What the options must produce for the sorted objects in r, found by scanning.
static NSUInteger reference(NSArray *a, NSNumber *value, NSRange r, NSBinarySearchingOptions opts)
{
    NSUInteger firstEq = NSNotFound, lastEq = NSNotFound, firstGE = NSMaxRange(r), firstGT = NSMaxRange(r);
    BOOL haveGE = NO, haveGT = NO;
    for (NSUInteger i = r.location; i < NSMaxRange(r); i++)
    {
        NSComparisonResult c = cmp(a[i], value);
        if (c == NSOrderedSame)
        {
            if (firstEq == NSNotFound)
                firstEq = i;
            lastEq = i;
        }
        if (c != NSOrderedAscending && !haveGE)
        {
            firstGE = i;
            haveGE = YES;
        }
        if (c == NSOrderedDescending && !haveGT)
        {
            firstGT = i;
            haveGT = YES;
        }
    }
    if (opts & NSBinarySearchingInsertionIndex)
        return (opts & NSBinarySearchingLastEqual) ? firstGT : firstGE;
    return (opts & NSBinarySearchingLastEqual) ? lastEq : firstEq;
}

static int compareAll(NSArray *a, NSOrderedSet *os, NSRange r, const char *label)
{
    NSBinarySearchingOptions list[] = {
        NSBinarySearchingFirstEqual, NSBinarySearchingLastEqual,
        NSBinarySearchingInsertionIndex | NSBinarySearchingFirstEqual,
        NSBinarySearchingInsertionIndex | NSBinarySearchingLastEqual,
    };
    int bad = 0;
    for (int o = 0; o < 4; o++)
    {
        for (int v = -1; v <= 10; v++)
        {
            NSNumber *n = @(v);
            NSUInteger want = reference(a, n, r, list[o]);
            NSUInteger gotArray = [a indexOfObject:n inSortedRange:r options:list[o] usingComparator:cmp];
            if (gotArray != want)
            {
                printf("  %s: array options %lu value %d: got %lu, want %lu\n", label, (unsigned long)list[o], v, (unsigned long)gotArray, (unsigned long)want);
                bad++;
            }
            if (os)
            {
                NSUInteger gotSet = [os indexOfObject:n inSortedRange:r options:list[o] usingComparator:cmp];
                if (gotSet != want)
                {
                    printf("  %s: ordered set options %lu value %d: got %lu, want %lu\n", label, (unsigned long)list[o], v, (unsigned long)gotSet, (unsigned long)want);
                    bad++;
                }
            }
        }
    }
    return bad;
}

int main(void)
{
    @autoreleasepool
    {
        cmp = ^NSComparisonResult(id x, id y) { return [x compare:y]; };
        NSArray *unique = @[@1, @2, @3, @5, @8];
        NSOrderedSet *set = [NSOrderedSet orderedSetWithArray:unique];
        NSArray *dups = @[@1, @2, @2, @2, @3, @5, @5, @8];

        check_result("distinct objects, whole range", compareAll(unique, set, NSMakeRange(0, 5), "distinct") == 0);
        check_result("distinct objects, sub-range", compareAll(unique, set, NSMakeRange(1, 3), "sub") == 0);
        check_result("distinct objects, empty range", compareAll(unique, set, NSMakeRange(2, 0), "empty") == 0);
        check_result("equal objects, whole range", compareAll(dups, nil, NSMakeRange(0, 8), "dups") == 0);
        check_result("equal objects, sub-range", compareAll(dups, nil, NSMakeRange(2, 4), "dups-sub") == 0);

        // Without First/Last, any equal object may be returned; it has to be an equal one, or not found.
        BOOL anyOk = YES;
        for (int v = -1; v <= 10; v++)
        {
            NSUInteger i = [dups indexOfObject:@(v) inSortedRange:NSMakeRange(0, 8) options:0 usingComparator:cmp];
            NSUInteger j = [set indexOfObject:@(v) inSortedRange:NSMakeRange(0, 5) options:0 usingComparator:cmp];
            BOOL present = reference(dups, @(v), NSMakeRange(0, 8), NSBinarySearchingFirstEqual) != NSNotFound;
            if (present ? (i == NSNotFound || ![dups[i] isEqual:@(v)]) : (i != NSNotFound))
                anyOk = NO;
            if ((j == NSNotFound) != (reference(unique, @(v), NSMakeRange(0, 5), NSBinarySearchingFirstEqual) == NSNotFound))
                anyOk = NO;
        }
        check_result("no option: an equal object or not found", anyOk);

        NSArray *empty = @[];
        check_result("empty array: not found", [empty indexOfObject:@1 inSortedRange:NSMakeRange(0, 0) options:0 usingComparator:cmp] == NSNotFound);
        check_result("empty array: insertion index 0", [empty indexOfObject:@1 inSortedRange:NSMakeRange(0, 0) options:NSBinarySearchingInsertionIndex usingComparator:cmp] == 0);

        BOOL rangeRaised = NO;
        @try { [dups indexOfObject:@1 inSortedRange:NSMakeRange(5, 10) options:0 usingComparator:cmp]; }
        @catch (NSException *e) { rangeRaised = [[e name] isEqualToString:NSRangeException]; }
        check_result("array: range beyond the end raises NSRangeException", rangeRaised);

        rangeRaised = NO;
        @try { [set indexOfObject:@1 inSortedRange:NSMakeRange(3, 5) options:0 usingComparator:cmp]; }
        @catch (NSException *e) { rangeRaised = [[e name] isEqualToString:NSRangeException]; }
        check_result("ordered set: range beyond the end raises NSRangeException", rangeRaised);

        BOOL bothRaised = NO;
        @try { [dups indexOfObject:@1 inSortedRange:NSMakeRange(0, 1) options:NSBinarySearchingFirstEqual | NSBinarySearchingLastEqual usingComparator:cmp]; }
        @catch (NSException *e) { bothRaised = [[e name] isEqualToString:NSInvalidArgumentException]; }
        check_result("First and Last together raise NSInvalidArgumentException", bothRaised);
    }
    printf(failures ? "FAILED %d\n" : "ALL PASSED\n", failures);
    return failures != 0;
}
