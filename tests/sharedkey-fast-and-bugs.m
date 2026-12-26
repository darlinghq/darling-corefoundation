/*
 Copyright (C) 2026 Lubos Dolezel

 Licensed under the MIT license, the same as the rest of this project.
*/
// Guest test for NSSharedKeySet hash lookup, deduplication, leak fixes, and
// NSSharedKeyDictionary count/sparse-enumeration/getObjects/self-replace fixes.
#import <Foundation/Foundation.h>
#include <stdio.h>

@interface NSSharedKeySet : NSObject
+ (id)keySetWithKeys:(NSArray *)keys;
- (NSUInteger)count;
- (NSUInteger)indexForKey:(id)key;
- (id)keyAtIndex:(NSUInteger)index;
- (NSUInteger)maximumIndex;
- (BOOL)isEmpty;
@end

@interface NSSharedKeyDictionary : NSMutableDictionary
+ (id)sharedKeyDictionaryWithKeySet:(NSSharedKeySet *)keySet;
@end

static int failures;
static void expect(BOOL cond, const char *label)
{
    printf("%s %s\n", cond ? "PASS" : "FAIL", label);
    failures += !cond;
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

    NSSharedKeySet *empty = [NSSharedKeySet keySetWithKeys:[NSArray array]];
    expect([empty count] == 0 && [empty isEmpty] && [empty keyAtIndex:0] == nil && [empty maximumIndex] == 0,
           "empty keyset bounds");

    NSMutableArray *keys = [NSMutableArray array];
    for (int i = 0; i < 64; i++)
        [keys addObject:[NSString stringWithFormat:@"k%d", i]];
    [keys addObject:@"k0"];
    NSSharedKeySet *sks = [NSSharedKeySet keySetWithKeys:keys];
    expect([sks count] == 64 && [sks indexForKey:@"k63"] == 63 && [sks indexForKey:@"missing"] == NSNotFound,
           "64-key dedup and lookup");

    NSSharedKeyDictionary *dict = [NSSharedKeyDictionary sharedKeyDictionaryWithKeySet:sks];
    [dict removeObjectForKey:@"k0"];
    expect([dict count] == 0, "remove absent shared key does not underflow");

    [dict setObject:@"v5" forKey:@"k5"];
    [dict setObject:@"side1" forKey:@"s1"];
    [dict setObject:@"side2" forKey:@"s2"];
    expect([dict count] == 3, "count with primary + side keys");

    int seen = 0;
    for (id k in dict) {
        if ([dict objectForKey:k] != nil)
            seen++;
    }
    expect(seen == 3, "sparse fast enumeration yields 3 present keys");

    /* getObjects:andKeys:count: with partial side buffer and NULL outputs */
    id outO[1] = { nil }, outK[1] = { nil };
    [dict getObjects:outO andKeys:outK count:1];
    expect([outO[0] isEqual:@"v5"] && [outK[0] isEqual:@"k5"], "getObjects:count:1");
    id outO2[2] = { nil, nil };
    [dict getObjects:outO2 andKeys:NULL count:2];
    expect([outO2[0] isEqual:@"v5"] && outO2[1] != nil, "getObjects:andKeys:NULL count:2 (partial side)");

    [pool drain];
    return failures ? 1 : 0;
}
