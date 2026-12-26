// CFLAGS: -framework Foundation
/*
 * Copyright (C) 2026 Cristian Magherusan-Stanciu
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Verifies NSSet/NSDictionary enumeration and allKeys/allValues fast paths.
#import <Foundation/Foundation.h>
#include <stdio.h>

@interface PrimitiveDict : NSDictionary {
    NSArray *_keys;
    NSArray *_vals;
}
- (instancetype)initWithKeys:(NSArray *)ks values:(NSArray *)vs;
@end

@implementation PrimitiveDict
- (instancetype)initWithKeys:(NSArray *)ks values:(NSArray *)vs {
    if ((self = [super init])) { _keys = [ks retain]; _vals = [vs retain]; }
    return self;
}
- (void)dealloc { [_keys release]; [_vals release]; [super dealloc]; }
- (NSUInteger)count { return [_keys count]; }
- (id)objectForKey:(id)aKey {
    NSUInteger idx = [_keys indexOfObject:aKey];
    return idx == NSNotFound ? nil : [_vals objectAtIndex:idx];
}
- (NSEnumerator *)keyEnumerator { return [_keys objectEnumerator]; }
@end

static int failures;

static void check_result(const char *label, BOOL ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    failures += !ok;
}

int main(void)
{
    @autoreleasepool {
        NSMutableSet *s = [NSMutableSet set];
        NSMutableDictionary *d = [NSMutableDictionary dictionary];
        NSMutableArray *ks = [NSMutableArray array];
        NSMutableArray *vs = [NSMutableArray array];
        for (NSUInteger i = 0; i < 120; i++) {
            NSString *k = [NSString stringWithFormat:@"k%lu", (unsigned long)i];
            NSNumber *v = [NSNumber numberWithUnsignedInteger:i];
            [s addObject:k]; [d setObject:v forKey:k];
            [ks addObject:k]; [vs addObject:v];
        }

        __block NSUInteger seen = 0;
        [[NSSet set] enumerateObjectsWithOptions:0 usingBlock:^(id obj, BOOL *stop) {
            (void)obj; (void)stop; seen++;
        }];
        check_result("empty NSSet enum sees 0", seen == 0);

        seen = 0;
        [s enumerateObjectsWithOptions:0 usingBlock:^(id obj, BOOL *stop) {
            (void)obj; seen++; if (seen == 10) *stop = YES;
        }];
        check_result("NSSet enum stop early", seen == 10);

        seen = 0;
        [s enumerateObjectsWithOptions:0 usingBlock:^(id obj, BOOL *stop) {
            (void)obj; (void)stop; seen++;
        }];
        check_result("NSSet enum full forward sees all", seen == 120);

        NSSet *immSet = [s copy];
        seen = 0;
        [immSet enumerateObjectsWithOptions:NSEnumerationReverse usingBlock:^(id obj, BOOL *stop) {
            (void)obj; (void)stop; seen++;
        }];
        check_result("immutable NSSet enum reverse sees all", seen == 120);
        [immSet release];

        NSArray *keys = [d allKeys];
        NSArray *vals = [d allValues];
        BOOL contentsOk = ([keys count] == 120 && [vals count] == 120);
        for (id k in keys) {
            if (![vals containsObject:[d objectForKey:k]]) contentsOk = NO;
        }
        check_result("NSDictionary allKeys/allValues contents", contentsOk);
        check_result("empty NSDictionary allKeys/allValues", [[[NSDictionary dictionary] allKeys] count] == 0 && [[[NSDictionary dictionary] allValues] count] == 0);

        NSDictionary *immDict = [d copy];
        __block BOOL mismatch = NO;
        seen = 0;
        [immDict enumerateKeysAndObjectsWithOptions:0 usingBlock:^(id key, id obj, BOOL *stop) {
            if (![[immDict objectForKey:key] isEqual:obj]) mismatch = YES;
            seen++; if (seen == 15) *stop = YES;
        }];
        check_result("immutable NSDictionary enum stop early and match", seen == 15 && !mismatch);
        [immDict release];

        seen = 0;
        [d enumerateKeysAndObjectsWithOptions:NSEnumerationReverse usingBlock:^(id key, id obj, BOOL *stop) {
            (void)key; (void)obj; (void)stop; seen++;
        }];
        check_result("NSDictionary enum reverse sees all", seen == 120);

        // Primitive subclass (no recursion on for-in, allKeys, allValues, enum)
        PrimitiveDict *pd = [[[PrimitiveDict alloc] initWithKeys:ks values:vs] autorelease];
        NSUInteger fi = 0;
        for (id k in pd) { (void)k; fi++; }
        seen = 0;
        [pd enumerateKeysAndObjectsWithOptions:0 usingBlock:^(id k, id v, BOOL *stop) {
            (void)stop; if (![[pd objectForKey:k] isEqual:v]) mismatch = YES; seen++;
        }];
        check_result("PrimitiveDict for-in/allKeys/allValues/enum",
            fi == 120 && [[pd allKeys] count] == 120 && [[pd allValues] count] == 120 && seen == 120 && !mismatch);
        seen = 0;
        [pd enumerateKeysAndObjectsWithOptions:NSEnumerationReverse usingBlock:^(id k, id v, BOOL *stop) {
            (void)k; (void)v; (void)stop; seen++;
        }];
        check_result("PrimitiveDict enum reverse", seen == 120);

        // Mutation during enumerateKeysAndObjectsWithOptions:0 snapshots keys (no throw)
        NSMutableDictionary *m1 = [NSMutableDictionary dictionaryWithObjects:vs forKeys:ks];
        BOOL threw = NO;
        seen = 0;
        @try {
            [m1 enumerateKeysAndObjectsWithOptions:0 usingBlock:^(id k, id v, BOOL *stop) {
                (void)k; (void)v; (void)stop; seen++; [m1 removeAllObjects];
            }];
        } @catch (NSException *e) {
            threw = YES;
        }
        check_result("mutable dict enum snapshots and allows mutation", !threw && seen == 120);

        NSMutableDictionary *m2 = [NSMutableDictionary dictionaryWithObjects:vs forKeys:ks];
        threw = NO;
        seen = 0;
        @try {
            [m2 enumerateKeysAndObjectsWithOptions:0 usingBlock:^(id k, id v, BOOL *stop) {
                (void)k; (void)v; seen++; [m2 removeAllObjects]; *stop = YES;
            }];
        } @catch (NSException *e) {
            threw = YES;
        }
        check_result("mutation with stop=YES does not throw", !threw && seen == 1);
    }
    return failures ? 1 : 0;
}
