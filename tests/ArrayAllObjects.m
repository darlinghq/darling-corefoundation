/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// CFLAGS: -framework Foundation -framework CoreFoundation
// -allObjects of an array, which macOS answers although no public header declares it: an immutable array equal to the
// receiver, a snapshot of a mutable one. The expected values are those of macOS 26.7.3.
#import <Foundation/Foundation.h>
#include <stdio.h>

@interface NSArray (AllObjects)
- (NSArray *)allObjects;
@end

static int failures;

static void check_result(const char *label, const char *what, BOOL ok)
{
    printf("%s %s: %s\n", ok ? "PASS" : "FAIL", label, what);
    failures += !ok;
}

@interface TwoObjectArray : NSArray
@end
@implementation TwoObjectArray
- (NSUInteger)count { return 2; }
- (id)objectAtIndex:(NSUInteger)i { return i ? @"y" : @"x"; }
@end

@interface BackedMutableArray : NSMutableArray {
    NSMutableArray *_storage;
}
@end
@implementation BackedMutableArray
- (instancetype)init
{
    self = [super init];
    _storage = [NSMutableArray new];
    return self;
}
- (void)dealloc
{
    [_storage release];
    [super dealloc];
}
- (NSUInteger)count { return [_storage count]; }
- (id)objectAtIndex:(NSUInteger)i { return [_storage objectAtIndex:i]; }
- (void)insertObject:(id)object atIndex:(NSUInteger)i { [_storage insertObject:object atIndex:i]; }
- (void)removeObjectAtIndex:(NSUInteger)i { [_storage removeObjectAtIndex:i]; }
@end

static void check_array(const char *label, NSArray *array, BOOL mutable)
{
    if (![array respondsToSelector:@selector(allObjects)])
    {
        check_result(label, "responds to allObjects", NO);
        return;
    }
    NSArray *result = [array allObjects];
    check_result(label, "not nil", result != nil);
    if (mutable)
        check_result(label, "is not the receiver", result != array);
    check_result(label, "equal to the receiver", [result isEqual:array]);
    BOOL refused = NO;
    @try
    {
        [(NSMutableArray *)result addObject:@"z"];
    }
    @catch (NSException *e)
    {
        refused = YES;
    }
    check_result(label, "result is immutable", refused);
    if (mutable)
    {
        NSUInteger count = [result count];
        [(NSMutableArray *)array addObject:@"added"];
        check_result(label, "result does not follow later changes", [result count] == count);
    }
}

int main(void)
{
    @autoreleasepool
    {
        check_array("empty literal", @[], NO);
        check_array("empty array", [NSArray array], NO);
        check_array("literal", @[@1, @2], NO);
        check_array("arrayWithObjects", [NSArray arrayWithObjects:@1, @2, @3, nil], NO);
        check_array("empty mutable array", [NSMutableArray array], YES);
        check_array("mutable array", [NSMutableArray arrayWithObjects:@"a", @"b", nil], YES);

        const void *two[] = { @"a", @"b" };
        CFArrayRef cfArray = CFArrayCreate(NULL, two, 2, &kCFTypeArrayCallBacks);
        check_array("CFArray", (NSArray *)cfArray, NO);
        CFRelease(cfArray);
        CFArrayRef bare = CFArrayCreate(NULL, two, 2, NULL);
        check_array("CFArray without callbacks", (NSArray *)bare, NO);
        CFRelease(bare);
        CFMutableArrayRef cfMutable = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
        CFArrayAppendValue(cfMutable, @"a");
        check_array("CFMutableArray", (NSArray *)cfMutable, YES);
        CFRelease(cfMutable);

        check_array("subclass", [[TwoObjectArray new] autorelease], NO);
        BackedMutableArray *backed = [[BackedMutableArray new] autorelease];
        [backed addObject:@"a"];
        check_array("mutable subclass", backed, YES);
        check_array("result of arrayByAddingObject", [@[@1] arrayByAddingObject:@2], NO);
    }
    printf(failures ? "FAILED %d\n" : "ALL PASSED\n", failures);
    return failures != 0;
}
