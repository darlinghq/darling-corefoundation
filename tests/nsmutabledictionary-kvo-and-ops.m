// CFLAGS: -framework Foundation
/*
 * Copyright (C) 2026 Cristian Magherusan-Stanciu
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Verifies KVO notifications, setDictionary:self, presized bulk ops, and
// removeObjectsForKeys: on NSMutableDictionary (__NSCFDictionary).
#import <Foundation/Foundation.h>
#include <stdio.h>

@interface KVOProbe : NSObject {
@public
    NSUInteger changes;
}
@end

@implementation KVOProbe
- (void)observeValueForKeyPath:(NSString *)kp ofObject:(id)obj change:(NSDictionary *)chg context:(void *)ctx {
    (void)kp; (void)obj; (void)chg; (void)ctx;
    changes++;
}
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
        NSMutableDictionary *d = [NSMutableDictionary dictionary];
        KVOProbe *obs = [[[KVOProbe alloc] init] autorelease];

        [d addObserver:obs forKeyPath:@"a" options:0 context:NULL];
        [d setObject:@"1" forKey:@"a"];
        [d addEntriesFromDictionary:[NSDictionary dictionaryWithObject:@"2" forKey:@"a"]];
        [d setDictionary:[NSDictionary dictionaryWithObject:@"3" forKey:@"a"]];
        check_result("observed KVO fires for set/addEntries/setDictionary", obs->changes == 3);

        [d removeObserver:obs forKeyPath:@"a"];
        obs->changes = 0;
        [d setObject:@"4" forKey:@"a"];
        check_result("unobserved after removeObserver", obs->changes == 0 && [[d objectForKey:@"a"] isEqual:@"4"]);

        [d setDictionary:d];
        check_result("setDictionary:self preserves", [d count] == 1 && [[d objectForKey:@"a"] isEqual:@"4"]);

        NSMutableDictionary *big = [NSMutableDictionary dictionary];
        NSMutableArray *keys = [NSMutableArray array];
        for (NSUInteger i = 0; i < 100; i++) {
            NSString *k = [NSString stringWithFormat:@"k%lu", (unsigned long)i];
            [keys addObject:k];
            [big setObject:[NSNumber numberWithUnsignedInteger:i] forKey:k];
        }
        NSMutableDictionary *dst = [NSMutableDictionary dictionary];
        [dst addEntriesFromDictionary:big];
        check_result("addEntriesFromDictionary >64", [dst count] == 100 && [[dst objectForKey:@"k99"] intValue] == 99);
        [dst removeObjectsForKeys:[keys subarrayWithRange:NSMakeRange(0, 40)]];
        check_result("removeObjectsForKeys removes 40 and keeps rest",
            [dst count] == 60 && [dst objectForKey:@"k0"] == nil && [[dst objectForKey:@"k99"] intValue] == 99);
        [dst setDictionary:big];
        check_result("setDictionary replaces >64", [dst count] == 100 && [[dst objectForKey:@"k0"] intValue] == 0);
        [dst setDictionary:[NSDictionary dictionaryWithObject:@"only" forKey:@"z"]];
        check_result("setDictionary removes stale keys", [dst count] == 1 && [dst objectForKey:@"k0"] == nil && [[dst objectForKey:@"z"] isEqual:@"only"]);
    }
    return failures ? 1 : 0;
}
