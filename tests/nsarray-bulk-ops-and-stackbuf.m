/*
 * Guest test for NSArray stack buffers, O(N) removals, initWithArray:range:copyItems:,
 * concurrent enumeration return, and __NSCFArray bulk ops.
 */
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>

static int fails = 0;

static void check(int ok, const char *name)
{
    if (ok) {
        printf("PASS %s\n", name);
    } else {
        printf("FAIL %s\n", name);
        fails++;
    }
}

@interface CountingCopy : NSObject <NSCopying>
{
    int _tag;
}
@property (nonatomic, assign) int tag;
@end

static int g_live_copies = 0;

@implementation CountingCopy
@synthesize tag = _tag;
+ (instancetype)itemWithTag:(int)tag
{
    CountingCopy *c = [[self alloc] init];
    c.tag = tag;
    return [c autorelease];
}
- (instancetype)init
{
    self = [super init];
    if (self)
        g_live_copies++;
    return self;
}
- (id)copyWithZone:(NSZone *)zone
{
    CountingCopy *c = [[CountingCopy allocWithZone:zone] init];
    c.tag = _tag;
    return c;
}
- (void)dealloc
{
    g_live_copies--;
    [super dealloc];
}
@end

int main(void)
{
    @autoreleasepool {
        NSMutableArray *src = [NSMutableArray array];
        for (int i = 0; i < 6; i++)
            [src addObject:[CountingCopy itemWithTag:i]];

        NSArray *sub = [[NSArray alloc] initWithArray:src range:NSMakeRange(2, 3) copyItems:YES];
        check([sub count] == 3, "initWithArray:range:copyItems: respects range length");
        check(((CountingCopy *)[sub objectAtIndex:0]).tag == 2 &&
              ((CountingCopy *)[sub objectAtIndex:2]).tag == 4,
              "initWithArray:range:copyItems: copies exact slice");
        check(g_live_copies == 9, "initWithArray:range:copyItems: retains each copy once");
        [sub release];
        check(g_live_copies == 6, "releasing copied subarray frees all copies");

        BOOL threw = NO;
        @try {
            [[[NSArray alloc] initWithArray:src range:NSMakeRange(5, 3) copyItems:NO] autorelease];
        } @catch (NSException *e) {
            threw = [[e name] isEqualToString:NSRangeException];
        }
        check(threw, "initWithArray:range:copyItems: raises NSRangeException on bad range");

        NSMutableArray *m = [NSMutableArray arrayWithObjects:@"a", @"b", @"a", @"c", @"a", @"b", nil];
        [m removeObject:@"a" inRange:NSMakeRange(0, 4)];
        check([m isEqualToArray:[NSArray arrayWithObjects:@"b", @"c", @"a", @"b", nil]],
              "removeObject:inRange: removes all matching occurrences in range");

        id tok = @"x";
        NSMutableArray *idArr = [NSMutableArray arrayWithObjects:tok, @"y", tok, tok, @"z", nil];
        [idArr removeObjectIdenticalTo:tok inRange:NSMakeRange(0, 4)];
        check([idArr isEqualToArray:[NSArray arrayWithObjects:@"y", @"z", nil]],
              "removeObjectIdenticalTo:inRange: removes all identical without OOB");

        NSMutableArray *rem = [NSMutableArray arrayWithObjects:@"1", @"2", @"3", @"4", @"2", nil];
        [rem removeObjectsInArray:[NSArray arrayWithObjects:@"2", @"4", nil]];
        check([rem isEqualToArray:[NSArray arrayWithObjects:@"1", @"3", nil]],
              "removeObjectsInArray: removes all matching objects");

        NSMutableArray *selfSet = [NSMutableArray arrayWithObjects:@"p", @"q", nil];
        [selfSet setArray:selfSet];
        check([selfSet count] == 2, "setArray:self preserves elements");

        [selfSet addObjectsFromArray:selfSet];
        check([selfSet isEqualToArray:[NSArray arrayWithObjects:@"p", @"q", @"p", @"q", nil]],
              "addObjectsFromArray:self doubles array cleanly");

        __block int calls = 0;
        NSUInteger idx = [rem indexOfObjectWithOptions:NSEnumerationConcurrent
                                           passingTest:^BOOL(id o, NSUInteger i, BOOL *stop) {
            __sync_fetch_and_add(&calls, 1);
            return [o isEqual:@"3"];
        }];
        check(idx == 1 && calls >= 1 && calls <= 2, "indexOfObjectWithOptions:NSEnumerationConcurrent runs once");

        NSIndexSet *iset = [rem indexesOfObjectsWithOptions:NSEnumerationConcurrent
                                                passingTest:^BOOL(id o, NSUInteger i, BOOL *stop) {
            return i == 0;
        }];
        check([iset count] == 1 && [iset containsIndex:0],
              "indexesOfObjectsWithOptions:NSEnumerationConcurrent returns exact set");
    }
    return fails != 0;
}
