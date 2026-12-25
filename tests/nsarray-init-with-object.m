#import <Foundation/Foundation.h>
#include <stdio.h>

@interface NSArray (PrivateInitWithObject)
- (instancetype)initWithObject:(id)object;
@end

static int failures;
static int trackedDeallocs;
static int customDeallocs;
static int customInitCount;

static void check_result(const char *label, BOOL ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    failures += !ok;
}

@interface TrackedObject : NSObject
@end

@implementation TrackedObject
- (void)dealloc
{
    trackedDeallocs++;
    [super dealloc];
}
@end

@interface CustomArray : NSArray
{
    id _item;
}
@end

@implementation CustomArray

- (instancetype)initWithObjects:(const id [])objects count:(NSUInteger)cnt
{
    self = [super init];
    if (self != nil)
    {
        customInitCount++;
        if (cnt == 1)
            _item = [objects[0] retain];
    }
    return self;
}

- (NSUInteger)count
{
    return _item != nil ? 1 : 0;
}

- (id)objectAtIndex:(NSUInteger)index
{
    if (index != 0 || _item == nil)
        [NSException raise:NSRangeException format:@"index %lu out of bounds", (unsigned long)index];
    return _item;
}

- (void)dealloc
{
    [_item release];
    customDeallocs++;
    [super dealloc];
}

@end

static BOOL raisesInvalidArgument(id (^block)(void))
{
    id res = nil;
    @try
    {
        res = block();
    }
    @catch (NSException *e)
    {
        return [[e name] isEqualToString:NSInvalidArgumentException];
    }
    [res release];
    return NO;
}

int main(void)
{
    @autoreleasepool
    {
        trackedDeallocs = 0;
        TrackedObject *obj = [[TrackedObject alloc] init];
        NSUInteger baseRC = [obj retainCount];

        NSArray *imm = [[NSArray alloc] initWithObject:obj];
        check_result("immutable initWithObject: returns non-nil immutable NSArray",
                     imm != nil && [imm isKindOfClass:[NSArray class]] &&
                     ![imm isKindOfClass:[NSMutableArray class]] &&
                     ![imm respondsToSelector:@selector(addObject:)]);
        check_result("immutable initWithObject: count == 1", [imm count] == 1);
        check_result("immutable initWithObject: preserves object identity", [imm objectAtIndex:0] == obj);
        check_result("immutable initWithObject: retains object", [obj retainCount] == baseRC + 1);
        [imm release];
        check_result("immutable release releases object", [obj retainCount] == baseRC);

        NSMutableArray *mut = [[NSMutableArray alloc] initWithObject:obj];
        check_result("mutable initWithObject: returns non-nil NSMutableArray", mut != nil && [mut isKindOfClass:[NSMutableArray class]]);
        check_result("mutable initWithObject: count == 1", [mut count] == 1);
        check_result("mutable initWithObject: preserves object identity", [mut objectAtIndex:0] == obj);
        check_result("mutable initWithObject: retains object", [obj retainCount] == baseRC + 1);
        [mut addObject:@"second"];
        check_result("mutable initWithObject: supports addObject:", [mut count] == 2 && [[mut objectAtIndex:1] isEqual:@"second"]);
        [mut removeObjectAtIndex:0];
        check_result("mutable initWithObject: removeObjectAtIndex: releases removed object", [mut count] == 1 && [obj retainCount] == baseRC);
        [mut release];

        check_result("NSArray initWithObject:nil raises NSInvalidArgumentException", raisesInvalidArgument(^id {
            return [[NSArray alloc] initWithObject:nil];
        }));
        check_result("NSMutableArray initWithObject:nil raises NSInvalidArgumentException", raisesInvalidArgument(^id {
            return [[NSMutableArray alloc] initWithObject:nil];
        }));

        NSArray *immAfter = [[NSArray alloc] initWithObject:obj];
        NSMutableArray *mutAfter = [[NSMutableArray alloc] initWithObject:obj];
        check_result("placeholders remain usable after nil throws",
                     immAfter != nil && [immAfter count] == 1 && [immAfter objectAtIndex:0] == obj &&
                     mutAfter != nil && [mutAfter count] == 1 && [mutAfter objectAtIndex:0] == obj);
        [immAfter release];
        [mutAfter release];

        customInitCount = 0;
        customDeallocs = 0;
        CustomArray *custom = [[CustomArray alloc] initWithObject:obj];
        check_result("custom subclass delegates to initWithObjects:count:", customInitCount == 1 && custom != nil && [custom count] == 1 && [custom objectAtIndex:0] == obj);
        [custom release];
        check_result("custom subclass deallocates cleanly", customDeallocs == 1 && [obj retainCount] == baseRC);

        customInitCount = 0;
        customDeallocs = 0;
        check_result("custom subclass initWithObject:nil raises NSInvalidArgumentException", raisesInvalidArgument(^id {
            return [[CustomArray alloc] initWithObject:nil];
        }));
        check_result("custom subclass initWithObject:nil releases self without calling initWithObjects:count:", customInitCount == 0 && customDeallocs == 1);

        [obj release];
        check_result("tracked object deallocated exactly once", trackedDeallocs == 1);
    }
    printf("failures=%d\n", failures);
    return failures ? 1 : 0;
}
