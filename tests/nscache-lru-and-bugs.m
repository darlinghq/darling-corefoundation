/*
 Copyright (C) 2026 Lubos Dolezel

 Licensed under the MIT license, the same as the rest of this project.
*/
// Guest test for NSCache O(1) LRU eviction order, removeAllObjects discard and delegate
// re-entrancy preservation, setDelegate:nil, NSUIntegerMax cost, and memory warning safety.
#import <CoreFoundation/CoreFoundation.h>
#import <Foundation/Foundation.h>
#include <stdint.h>
#include <stdio.h>

static int failures;
static void expect(BOOL cond, const char *label)
{
    printf("%s %s\n", cond ? "PASS" : "FAIL", label);
    failures += !cond;
}

@interface LruDiscard : NSObject <NSDiscardableContent> {
@public
    int discards;
    BOOL discarded;
}
@end

@implementation LruDiscard
- (BOOL)beginContentAccess { return !discarded; }
- (void)endContentAccess {}
- (void)discardContentIfPossible { discards++; discarded = YES; }
- (BOOL)isContentDiscarded { return discarded; }
@end

@interface LruDelegate : NSObject <NSCacheDelegate> {
@public
    int evictions;
    BOOL addProbe;
    BOOL probeAdded;
    NSCache *releaseVictim;
}
@end

@implementation LruDelegate
- (void)cache:(NSCache *)cache willEvictObject:(id)obj
{
    (void)obj;
    evictions++;
    if (addProbe && !probeAdded) {
        probeAdded = YES;
        [cache setObject:@"probe" forKey:@"probe"];
    }
    if (releaseVictim != nil) {
        NSCache *v = releaseVictim;
        releaseVictim = nil;
        [v release];
    }
}
@end

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

    NSCache *c = [[NSCache alloc] init];
    [c setCountLimit:3];
    [c setObject:@"v1" forKey:@"k1"];
    [c setObject:@"v2" forKey:@"k2"];
    [c setObject:@"v3" forKey:@"k3"];
    expect([[c objectForKey:@"k1"] isEqual:@"v1"], "LRU hit k1");
    [c setObject:@"v4" forKey:@"k4"];
    expect([c objectForKey:@"k2"] == nil, "LRU evicts oldest untouched k2");
    expect([c objectForKey:@"k1"] != nil && [c objectForKey:@"k3"] != nil && [c objectForKey:@"k4"] != nil,
           "LRU keeps k1, k3, k4");
    [c release];

    c = [[NSCache alloc] init];
    LruDiscard *d = [[LruDiscard alloc] init];
    [c setObject:d forKey:@"d"];
    [c removeAllObjects];
    expect(d->discards == 1 && d->discarded, "removeAllObjects discards content without delegate");
    [d release];
    [c release];

    c = [[NSCache alloc] init];
    LruDelegate *del = [[LruDelegate alloc] init];
    del->addProbe = YES;
    [c setDelegate:del];
    [c setObject:@"a" forKey:@"a"];
    [c setObject:@"b" forKey:@"b"];
    [c removeAllObjects];
    expect(del->evictions == 2 && [[c objectForKey:@"probe"] isEqual:@"probe"],
           "removeAllObjects preserves delegate-added entry");
    [c setDelegate:nil];
    [c setObject:@"z" forKey:@"z"];
    [c removeObjectForKey:@"z"];
    expect(del->evictions == 2, "setDelegate:nil suppresses callbacks");
    [c release];
    [del release];

    c = [[NSCache alloc] init];
    [c setObject:@"b1" forKey:@"b1" cost:NSUIntegerMax];
    [c setObject:@"b2" forKey:@"b2" cost:NSUIntegerMax];
    [c setTotalCostLimit:100];
    [c setObject:@"s" forKey:@"s" cost:10];
    expect([[c objectForKey:@"s"] isEqual:@"s"] && [c objectForKey:@"b1"] == nil,
           "NSUIntegerMax cost saturates and trims cleanly");
    [c release];

    NSCache *c1 = [[NSCache alloc] init];
    NSCache *c2 = [[NSCache alloc] init];
    del = [[LruDelegate alloc] init];
    del->releaseVictim = c2;
    [c1 setDelegate:del];
    [c1 setObject:@"v1" forKey:@"a"];
    [c2 setObject:@"v2" forKey:@"b"];
    CFNotificationCenterPostNotification(CFNotificationCenterGetLocalCenter(),
        CFSTR("UIApplicationDidReceiveMemoryWarningNotification"), NULL, NULL, true);
    expect([c1 objectForKey:@"a"] == nil, "memory warning handles re-entrant release safely");
    [c1 setDelegate:nil];
    [c1 release];
    [del release];

    [pool drain];
    return failures ? 1 : 0;
}
