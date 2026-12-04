/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// -[NSSet anyObject] and -[NSArray sortedArrayHint] with a collection whose fast enumeration hands out its own
// storage (itemsPtr) and leaves the caller's buffer alone, which the fast enumeration contract allows.
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;

static void check_result(const char *label, BOOL ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    failures += !ok;
}

@interface OwnStorageSet : NSSet {
    id *_items;
    NSUInteger _count;
}
- (instancetype)initWithItems:(NSArray *)items;
@end

@implementation OwnStorageSet
- (instancetype)initWithItems:(NSArray *)items
{
    self = [super init];
    _count = [items count];
    _items = calloc(_count ? _count : 1, sizeof(id));
    [items getObjects:_items range:NSMakeRange(0, _count)];
    return self;
}
- (void)dealloc
{
    free(_items);
    [super dealloc];
}
- (NSUInteger)count { return _count; }
- (id)member:(id)object
{
    for (NSUInteger i = 0; i < _count; i++)
        if ([_items[i] isEqual:object])
            return _items[i];
    return nil;
}
- (NSEnumerator *)objectEnumerator { return [[NSArray arrayWithObjects:_items count:_count] objectEnumerator]; }
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)buffer count:(NSUInteger)len
{
    if (state->state != 0)
        return 0;
    state->state = 1;
    state->itemsPtr = _items;
    state->mutationsPtr = (unsigned long *)&_count;
    return _count;
}
@end

static NSInteger compareNumbers(id a, id b, void *context) { return (NSInteger)[a compare:b]; }

int main(void)
{
    @autoreleasepool
    {
        OwnStorageSet *one = [[[OwnStorageSet alloc] initWithItems:@[@"x"]] autorelease];
        check_result("anyObject of a set with its own storage", [[one anyObject] isEqual:@"x"]);
        OwnStorageSet *many = [[[OwnStorageSet alloc] initWithItems:@[@"a", @"b", @"c"]] autorelease];
        check_result("anyObject is a member", [many containsObject:[many anyObject]]);
        OwnStorageSet *none = [[[OwnStorageSet alloc] initWithItems:@[]] autorelease];
        check_result("anyObject of an empty set is nil", [none anyObject] == nil);
        check_result("anyObject of a plain set", [[[NSSet setWithObject:@7] anyObject] isEqual:@7]);

        NSMutableArray *big = [NSMutableArray array];
        for (int i = 0; i < 300; i++)
            [big addObject:@(i)];
        NSData *hint = [big sortedArrayHint];
        NSArray *sorted = [big sortedArrayUsingFunction:compareNumbers context:NULL hint:hint];
        check_result("sortedArrayHint of 300 objects is made and usable", hint != nil && [hint length] > 0 && [sorted isEqualToArray:big]);
    }
    printf(failures ? "FAILED %d\n" : "ALL PASSED\n", failures);
    return failures != 0;
}
