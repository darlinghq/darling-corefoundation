// Copyright (C) 2026 Darling Team
//
// Guest test: NSTimer placeholder singleton safety, block timer direct fire,
// scheduledTimer NULL block safety, post-invalidate userInfo/fire safety,
// NaN interval clamping, and isEqual:/hash.
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <math.h>

static int failures;

static void report(const char *name, BOOL ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok)
        failures++;
}

int main(void)
{
    @autoreleasepool {
        NSTimer *ph = [NSTimer alloc];
        [ph retain];
        [ph release];
        [ph release];
        (void)[ph hash];
        report("placeholder retain/release/hash safe", [ph isEqual:ph]);

        report("scheduledTimer NULL block returns nil without SIGSEGV",
               [NSTimer scheduledTimerWithTimeInterval:1.0 repeats:NO block:NULL] == nil);

        NSDate *when = [NSDate dateWithTimeIntervalSinceNow:3600];
        NSTimer *t = [[NSTimer alloc] initWithFireDate:when interval:NAN repeats:YES block:^(NSTimer *tm) {
            (void)tm;
        }];
        report("repeating NaN interval does not halt", t != nil && [t timeInterval] > 0.0);
        report("timer isEqual: placeholder safe", ![t isEqual:ph] && ![ph isEqual:t]);
        [t invalidate];
        [t fire];
        report("fire after invalidate safe", YES);
        [t release];

        NSTimer *tu = [NSTimer timerWithTimeInterval:60.0 target:[NSObject class] selector:@selector(class) userInfo:@"u" repeats:NO];
        report("userInfo non-nil before invalidate", [[tu userInfo] isEqual:@"u"]);
        [tu invalidate];
        report("userInfo nil after invalidate", [tu userInfo] == nil);

        __block int fired = 0;
        NSTimer *tb = [[NSTimer alloc] initWithFireDate:when interval:1.0 repeats:NO block:^(NSTimer *tm) {
            (void)tm;
            fired++;
        }];
        [tb fire];
        report("direct fire runs block timer and invalidates one-shot", fired == 1 && ![tb isValid]);
        [tb release];
    }
    printf("%s\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
