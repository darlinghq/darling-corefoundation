#import <CoreFoundation/CoreFoundation.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

@interface NSCache (EvictsOnBackground)
- (BOOL)evictsObjectsWhenApplicationEntersBackground;
- (void)setEvictsObjectsWhenApplicationEntersBackground:(BOOL)evicts;
@end

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n"); } } while (0)

// Explicit ivar and accessors: the 32-bit (fragile) Objective-C ABI does not synthesize properties.
@interface EvictVictimDelegate : NSObject <NSCacheDelegate> {
    NSCache *_cacheToRelease;
}
- (NSCache *)cacheToRelease;
- (void)setCacheToRelease:(NSCache *)cache;
@end

@implementation EvictVictimDelegate
- (NSCache *)cacheToRelease { return _cacheToRelease; }
- (void)setCacheToRelease:(NSCache *)cache { _cacheToRelease = cache; }
- (void)cache:(NSCache *)cache willEvictObject:(id)obj {
    (void)cache;
    (void)obj;
    if ([self cacheToRelease] != nil) {
        NSCache *victim = [self cacheToRelease];
        [self setCacheToRelease:nil];
        [victim release];
    }
}
@end

int main(void) {
    @autoreleasepool {
        NSCache *cache = [[NSCache alloc] init];
        CHECK([cache respondsToSelector:@selector(evictsObjectsWhenApplicationEntersBackground)],
              "missing evictsObjectsWhenApplicationEntersBackground");
        CHECK([cache respondsToSelector:@selector(setEvictsObjectsWhenApplicationEntersBackground:)],
              "missing setEvictsObjectsWhenApplicationEntersBackground:");
        // macOS 10.14.4 and 26.7.3: the property defaults to NO and nothing is evicted.
        CHECK([cache evictsObjectsWhenApplicationEntersBackground] == NO,
              "default evictsObjectsWhenApplicationEntersBackground should be NO");
        [cache setObject:@"val0" forKey:@"k0"];
        CFNotificationCenterPostNotification(CFNotificationCenterGetLocalCenter(),
            CFSTR("UIApplicationDidEnterBackgroundNotification"), NULL, NULL, true);
        [[NSNotificationCenter defaultCenter]
            postNotificationName:@"UIApplicationDidEnterBackgroundNotification"
                          object:nil];
        CHECK([[cache objectForKey:@"k0"] isEqualToString:@"val0"],
              "background notifications should not evict by default");
        [cache removeAllObjects];

        // 1. YES evicts on a CFNotificationCenter background notification
        [cache setEvictsObjectsWhenApplicationEntersBackground:YES];
        [cache setObject:@"val1" forKey:@"k1"];
        CHECK([[cache objectForKey:@"k1"] isEqualToString:@"val1"], "value should be cached");
        CFNotificationCenterPostNotification(CFNotificationCenterGetLocalCenter(),
            CFSTR("UIApplicationDidEnterBackgroundNotification"), NULL, NULL, true);
        CHECK([cache objectForKey:@"k1"] == nil,
              "CF background notification should evict when property is YES");

        // 2. Setting NO retains across both CFNotificationCenter and NSNotificationCenter
        [cache setEvictsObjectsWhenApplicationEntersBackground:NO];
        CHECK([cache evictsObjectsWhenApplicationEntersBackground] == NO,
              "property should read back NO");
        [cache setObject:@"val2" forKey:@"k2"];
        CFNotificationCenterPostNotification(CFNotificationCenterGetLocalCenter(),
            CFSTR("UIApplicationDidEnterBackgroundNotification"), NULL, NULL, true);
        [[NSNotificationCenter defaultCenter]
            postNotificationName:@"UIApplicationDidEnterBackgroundNotification"
                          object:nil];
        CHECK([[cache objectForKey:@"k2"] isEqualToString:@"val2"],
              "background notifications should not evict when property is NO");

        // 3. Toggling NO -> YES actually evicts on subsequent NSNotificationCenter & CF notifications
        [cache setEvictsObjectsWhenApplicationEntersBackground:YES];
        CHECK([cache evictsObjectsWhenApplicationEntersBackground] == YES,
              "property should read back YES");
        [[NSNotificationCenter defaultCenter]
            postNotificationName:@"UIApplicationDidEnterBackgroundNotification"
                          object:nil];
        CHECK([cache objectForKey:@"k2"] == nil,
              "NSNotificationCenter background notification should evict after toggling NO -> YES");

        [cache setObject:@"val3" forKey:@"k3"];
        CFNotificationCenterPostNotification(CFNotificationCenterGetLocalCenter(),
            CFSTR("UIApplicationDidEnterBackgroundNotification"), NULL, NULL, true);
        CHECK([cache objectForKey:@"k3"] == nil,
              "CF background notification should evict after toggling NO -> YES");

        [cache release];

        // 4. Re-entrant release: cache1's delegate releases cache2 during notification delivery
        NSCache *cache1 = [[NSCache alloc] init];
        NSCache *cache2 = [[NSCache alloc] init];
        EvictVictimDelegate *del = [[EvictVictimDelegate alloc] init];
        [del setCacheToRelease:cache2];
        [cache1 setEvictsObjectsWhenApplicationEntersBackground:YES];
        [cache2 setEvictsObjectsWhenApplicationEntersBackground:YES];
        [cache1 setDelegate:del];
        [cache1 setObject:@"v1" forKey:@"a"];
        [cache2 setObject:@"v2" forKey:@"b"];

        CFNotificationCenterPostNotification(CFNotificationCenterGetLocalCenter(),
            CFSTR("UIApplicationDidEnterBackgroundNotification"), NULL, NULL, true);
        CHECK([cache1 objectForKey:@"a"] == nil, "cache1 should be evicted");

        if ([del cacheToRelease] != nil) {
            [[del cacheToRelease] release];
            [del setCacheToRelease:nil];
        }
        [cache1 setDelegate:nil];
        [del release];
        [cache1 release];

        // 5. Posting after all caches are deallocated must not crash
        CFNotificationCenterPostNotification(CFNotificationCenterGetLocalCenter(),
            CFSTR("UIApplicationDidEnterBackgroundNotification"), NULL, NULL, true);
        [[NSNotificationCenter defaultCenter]
            postNotificationName:@"UIApplicationDidEnterBackgroundNotification"
                          object:nil];
    }

    if (fails == 0) {
        fprintf(stderr, "PASS: nscache_evicts_background\n");
    } else {
        fprintf(stderr, "FAIL: nscache_evicts_background (%d failures)\n", fails);
    }
    return fails != 0;
}
