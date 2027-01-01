// Build: clang -framework Foundation -fno-objc-arc -Wall -Wextra -Werror NSDictionaryInitWithDictionary.m
// Verifies that -[NSDictionary initWithDictionary:] delegates to -initWithDictionary:copyItems:NO,
// +[NSDictionary dictionaryWithDictionary:] goes straight to -initWithDictionary:copyItems:NO (both as measured on
// macOS 26.7.3), an argument that is not a dictionary raises (measured too), and
// -initWithDictionary:copyItems: cleans up copied values and self on exceptions.
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures = 0;
static int liveCopies = 0;
static int throwingInitDeallocs = 0;

static void expect(int cond, const char *desc)
{
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", desc);
        failures++;
    } else {
        printf("PASS: %s\n", desc);
    }
}

@interface CopyItemsOnlyDict : NSDictionary {
    NSDictionary *_backing;
    BOOL _sawCopyItems;
    BOOL _copyFlag;
    BOOL _sawInitWithDict;
}
@property (readonly) BOOL sawInitWithDict;
@property (readonly) BOOL sawCopyItems;
@property (readonly) BOOL copyFlag;
@end

@implementation CopyItemsOnlyDict

@synthesize sawCopyItems = _sawCopyItems;
@synthesize copyFlag = _copyFlag;
@synthesize sawInitWithDict = _sawInitWithDict;

- (instancetype)initWithDictionary:(NSDictionary *)otherDictionary
{
    _sawInitWithDict = YES;
    return [super initWithDictionary:otherDictionary];
}

// Intentionally does NOT override -initWithObjects:forKeys:count:.
- (instancetype)initWithDictionary:(NSDictionary *)otherDictionary copyItems:(BOOL)flag
{
    self = [self init];
    if (self) {
        _sawCopyItems = YES;
        _copyFlag = flag;
        _backing = [[NSDictionary alloc] initWithDictionary:otherDictionary copyItems:flag];
    }
    return self;
}

- (void)dealloc
{
    [_backing release];
    [super dealloc];
}

- (NSUInteger)count { return [_backing count]; }
- (id)objectForKey:(id)aKey { return [_backing objectForKey:aKey]; }
- (NSEnumerator *)keyEnumerator { return [_backing keyEnumerator]; }

@end

@interface EmptyGetObjectsGuardDict : NSDictionary {
    BOOL _getObjectsCalled;
}
@property (readonly) BOOL getObjectsCalled;
@end

@implementation EmptyGetObjectsGuardDict

@synthesize getObjectsCalled = _getObjectsCalled;

- (NSUInteger)count { return 0; }
- (id)objectForKey:(id)aKey { (void)aKey; return nil; }
- (NSEnumerator *)keyEnumerator { return [[NSArray array] objectEnumerator]; }
- (void)getObjects:(id *)objects andKeys:(id *)keys
{
    (void)objects;
    (void)keys;
    _getObjectsCalled = YES;
}
- (void)getObjects:(id *)objects andKeys:(id *)keys count:(NSUInteger)count
{
    (void)objects;
    (void)keys;
    (void)count;
    _getObjectsCalled = YES;
}

@end

@interface TrackedCopyItem : NSObject <NSCopying> {
    BOOL _isCopy;
}
@end

@implementation TrackedCopyItem
- (id)copyWithZone:(NSZone *)zone
{
    TrackedCopyItem *c = [[[self class] allocWithZone:zone] init];
    c->_isCopy = YES;
    liveCopies++;
    return c;
}
- (void)dealloc
{
    if (_isCopy) {
        liveCopies--;
    }
    [super dealloc];
}
@end

@interface ThrowingCopyItem : NSObject <NSCopying>
@end

@implementation ThrowingCopyItem
- (id)copyWithZone:(NSZone *)zone
{
    (void)zone;
    [NSException raise:@"TestCopyException" format:@"intentional copy failure"];
    return nil;
}
@end

@interface OrderedPairDict : NSDictionary {
    id _k0;
    id _k1;
    id _v0;
    id _v1;
}
- (instancetype)initWithKey0:(id)k0 val0:(id)v0 key1:(id)k1 val1:(id)v1;
@end

@implementation OrderedPairDict
- (instancetype)initWithKey0:(id)k0 val0:(id)v0 key1:(id)k1 val1:(id)v1
{
    self = [self init];
    if (self) {
        _k0 = [k0 retain];
        _v0 = [v0 retain];
        _k1 = [k1 retain];
        _v1 = [v1 retain];
    }
    return self;
}
- (void)dealloc
{
    [_k0 release];
    [_v0 release];
    [_k1 release];
    [_v1 release];
    [super dealloc];
}
- (NSUInteger)count { return 2; }
- (id)objectForKey:(id)aKey
{
    if ([aKey isEqual:_k0]) return _v0;
    if ([aKey isEqual:_k1]) return _v1;
    return nil;
}
- (NSEnumerator *)keyEnumerator
{
    return [[NSArray arrayWithObjects:_k0, _k1, nil] objectEnumerator];
}
- (void)getObjects:(id *)objects andKeys:(id *)keys count:(NSUInteger)count
{
    if (count > 0) {
        if (objects) objects[0] = _v0;
        if (keys) keys[0] = _k0;
    }
    if (count > 1) {
        if (objects) objects[1] = _v1;
        if (keys) keys[1] = _k1;
    }
}
@end

@interface ThrowingInitDict : NSDictionary
@end

@implementation ThrowingInitDict
- (instancetype)initWithObjects:(const id [])objects forKeys:(const id<NSCopying> [])keys count:(NSUInteger)cnt
{
    (void)objects;
    (void)keys;
    (void)cnt;
    self = [super init];
    [self release];
    [NSException raise:@"TestInitException" format:@"intentional init failure"];
    return nil;
}
- (void)dealloc
{
    throwingInitDeallocs++;
    [super dealloc];
}
- (NSUInteger)count { return 0; }
- (id)objectForKey:(id)aKey { (void)aKey; return nil; }
- (NSEnumerator *)keyEnumerator { return [[NSArray array] objectEnumerator]; }
@end

int main(void)
{
    @autoreleasepool {
        NSMutableString *val = [NSMutableString stringWithString:@"hello"];
        NSDictionary *src = [NSDictionary dictionaryWithObject:val forKey:@"k"];
        NSDictionary *nilDict = nil;

        // 1. Subclass overriding only -initWithDictionary:copyItems:
        CopyItemsOnlyDict *d1 = [[CopyItemsOnlyDict alloc] initWithDictionary:src];
        expect(d1 != nil, "CopyItemsOnlyDict -initWithDictionary: succeeds without overriding primitive init");
        expect(d1.sawCopyItems && d1.copyFlag == NO, "-[NSDictionary initWithDictionary:] delegates to -initWithDictionary:copyItems:NO");
        expect([d1 count] == 1 && [d1 objectForKey:@"k"] == val, "CopyItemsOnlyDict preserves entry without copying value");
        expect(d1.sawInitWithDict, "the override of -initWithDictionary: is reached by an instance init");
        [d1 release];

        // 2. +dictionaryWithDictionary: on subclass overriding only -initWithDictionary:copyItems:
        CopyItemsOnlyDict *d2 = [CopyItemsOnlyDict dictionaryWithDictionary:src];
        expect([d2 isKindOfClass:[CopyItemsOnlyDict class]], "+dictionaryWithDictionary: returns subclass instance");
        expect(d2.sawCopyItems && d2.copyFlag == NO, "+dictionaryWithDictionary: reaches -initWithDictionary:copyItems:NO");
        expect([[d2 objectForKey:@"k"] isEqualToString:@"hello"], "+dictionaryWithDictionary: populates subclass entries");

        // 3. +dictionaryWithDictionary: does not pass through -initWithDictionary:
        expect(!d2.sawInitWithDict, "+dictionaryWithDictionary: does not call -initWithDictionary:");

        // An argument that is not a dictionary raises, in both forms.
        id others[] = { [NSArray array], [NSArray arrayWithObject:@"a"], [NSNumber numberWithInt:1] };
        const char *otherNames[] = { "an empty array", "an array", "a number" };
        for (int i = 0; i < 3; i++) {
            for (int factory = 0; factory < 2; factory++) {
                BOOL raised = NO;
                @try {
                    if (factory) {
                        (void)[NSDictionary dictionaryWithDictionary:others[i]];
                    } else {
                        [[[NSDictionary alloc] initWithDictionary:others[i]] release];
                    }
                } @catch (NSException *ex) {
                    raised = [[ex name] isEqualToString:NSInvalidArgumentException];
                }
                char desc[96];
                snprintf(desc, sizeof(desc), "%s raises invalid argument for %s",
                         factory ? "+dictionaryWithDictionary:" : "-initWithDictionary:", otherNames[i]);
                expect(raised, desc);
            }
        }

        // 4. nil and empty dictionary inputs
        CopyItemsOnlyDict *dNil = [[CopyItemsOnlyDict alloc] initWithDictionary:nilDict];
        expect(dNil != nil && dNil.sawCopyItems && [dNil count] == 0, "-initWithDictionary:nil delegates cleanly and produces empty dictionary");
        [dNil release];

        NSDictionary *immNil = [NSDictionary dictionaryWithDictionary:nilDict];
        expect(immNil != nil && [immNil count] == 0, "+[NSDictionary dictionaryWithDictionary:nil] returns empty dictionary");
        NSMutableDictionary *mutNil = [NSMutableDictionary dictionaryWithDictionary:nilDict];
        expect([mutNil isKindOfClass:[NSMutableDictionary class]] && [mutNil count] == 0, "+[NSMutableDictionary dictionaryWithDictionary:nil] returns empty mutable dictionary");

        EmptyGetObjectsGuardDict *emptySrc = [[EmptyGetObjectsGuardDict alloc] init];
        NSDictionary *fromEmpty = [[NSDictionary alloc] initWithDictionary:emptySrc];
        expect(fromEmpty != nil && [fromEmpty count] == 0, "initWithDictionary: on empty custom dictionary returns empty dictionary");
        expect(!emptySrc.getObjectsCalled, "initWithDictionary: skips getObjects when source count is 0");
        [fromEmpty release];
        [emptySrc release];

        // 5. Standard NSDictionary / NSMutableDictionary copyItems:YES and NO behavior
        NSDictionary *copied = [[NSDictionary alloc] initWithDictionary:src copyItems:YES];
        id copiedVal = [copied objectForKey:@"k"];
        expect(copiedVal != val && [copiedVal isEqualToString:@"hello"], "initWithDictionary:copyItems:YES copies values");
        [copied release];

        NSMutableDictionary *mut = [NSMutableDictionary dictionaryWithDictionary:src];
        expect([mut isKindOfClass:[NSMutableDictionary class]] && [mut count] == 1, "NSMutableDictionary +dictionaryWithDictionary: works");
        [mut setObject:@"world" forKey:@"k2"];
        expect([mut count] == 2 && [[mut objectForKey:@"k2"] isEqualToString:@"world"], "NSMutableDictionary from +dictionaryWithDictionary: is mutable");

        // 6. copyItems:YES raises on non-NSCopying value
        NSObject *nonCopying = [[NSObject alloc] init];
        NSDictionary *nonCopyDict = [NSDictionary dictionaryWithObject:nonCopying forKey:@"k"];
        BOOL caughtNonCopy = NO;
        @try {
            NSDictionary *bad = [[NSDictionary alloc] initWithDictionary:nonCopyDict copyItems:YES];
            [bad release];
        } @catch (NSException *ex) {
            (void)ex;
            caughtNonCopy = YES;
        }
        expect(caughtNonCopy, "initWithDictionary:copyItems:YES throws on non-NSCopying value");
        [nonCopying release];

        // 7. Exception during copy loop cleans up earlier copies and releases self
        TrackedCopyItem *good1 = [[TrackedCopyItem alloc] init];
        TrackedCopyItem *good2 = [[TrackedCopyItem alloc] init];
        ThrowingCopyItem *badCopy = [[ThrowingCopyItem alloc] init];
        OrderedPairDict *pairBad = [[OrderedPairDict alloc] initWithKey0:@"a" val0:good1 key1:@"b" val1:badCopy];
        throwingInitDeallocs = 0;
        BOOL caughtCopyEx = NO;
        @try {
            ThrowingInitDict *sub = [[ThrowingInitDict alloc] initWithDictionary:pairBad copyItems:YES];
            [sub release];
        } @catch (NSException *ex) {
            caughtCopyEx = [[ex name] isEqualToString:@"TestCopyException"];
        }
        expect(caughtCopyEx, "copyItems:YES propagates exception from value -copyWithZone:");
        expect(liveCopies == 0, "copyItems:YES releases already-copied values when a later copy throws");
        expect(throwingInitDeallocs == 1, "copyItems:YES releases self when -copyWithZone: throws before primitive init");
        [pairBad release];

        // 8. Exception from primitive -initWithObjects:forKeys:count: cleans up all copies without double-releasing self
        OrderedPairDict *pairGood = [[OrderedPairDict alloc] initWithKey0:@"a" val0:good1 key1:@"b" val1:good2];
        throwingInitDeallocs = 0;
        BOOL caughtInitEx = NO;
        @try {
            ThrowingInitDict *sub = [[ThrowingInitDict alloc] initWithDictionary:pairGood copyItems:YES];
            [sub release];
        } @catch (NSException *ex) {
            caughtInitEx = [[ex name] isEqualToString:@"TestInitException"];
        }
        expect(caughtInitEx, "copyItems:YES propagates exception from -initWithObjects:forKeys:count:");
        expect(liveCopies == 0, "copyItems:YES releases all copied values when primitive init throws");
        expect(throwingInitDeallocs == 1, "copyItems:YES does not double-release self when primitive init throws");
        [pairGood release];
        [badCopy release];
        [good2 release];
        [good1 release];
    }

    if (failures == 0) {
        puts("ALL PASSED");
    }
    return failures != 0;
}
