// CFLAGS: -fno-objc-arc -framework Foundation
// Copyright (C) 2026 Lubos Dolezel
//
// An NSError frees its user info when it goes away, and a copy has the class of the original.
// Passes on macOS 26.7.3.
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures, freed;
#define CHECK(...) do { int ok = !!(__VA_ARGS__); printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)

@interface Watched : NSObject
@end
@implementation Watched
- (void)dealloc
{
    freed++;
    [super dealloc];
}
@end

@interface SubError : NSError
{
@public
    int extra;
}
@end
@implementation SubError
@end

static NSDictionary *info(void)
{
    return [NSDictionary dictionaryWithObject:[[Watched new] autorelease] forKey:@"watched"];
}

int main(void)
{
    @autoreleasepool
    {
        [NSError errorWithDomain:@"d" code:1 userInfo:info()];
    }
    CHECK(freed == 1);

    @autoreleasepool
    {
        SubError *error = [SubError errorWithDomain:@"d" code:2 userInfo:info()];
        error->extra = 5;
        SubError *copy = [[error copy] autorelease];
        CHECK(copy != error && [copy isMemberOfClass:[SubError class]] && [copy isEqual:error] && copy->extra == 0);
    }
    CHECK(freed == 2);

    freed = 0;
    NSError *copy;
    @autoreleasepool
    {
        copy = [[NSError errorWithDomain:[NSString stringWithFormat:@"domain %d", 7] code:3 userInfo:info()] copy];
    }
    @autoreleasepool
    {
        // the original is gone, and the copy still has everything
        CHECK(freed == 0 && [copy.domain isEqual:@"domain 7"] && [copy.userInfo objectForKey:@"watched"] != nil);
    }
    [copy release];
    CHECK(freed == 1);

    freed = 0;
    @autoreleasepool
    {
        NSError *error;
        @autoreleasepool
        {
            error = [[NSError alloc] initWithDomain:[NSString stringWithFormat:@"domain %d", 8] code:4 userInfo:info()];
        }
        NSDictionary *userInfo = [error userInfo];
        NSString *domain = [error domain];
        [error release];
        // what an error hands out outlives it
        CHECK(freed == 0 && [userInfo count] == 1 && [domain isEqual:@"domain 8"]);
    }
    CHECK(freed == 1);
    // the Swift runtime keeps this one without retaining it, for errors without a user info
#if __OBJC2__
    CHECK([NSDictionary dictionary] == [NSDictionary dictionary] && [[NSDictionary dictionary] retainCount] == NSUIntegerMax);
#endif
    CHECK([NSMutableDictionary dictionary] != [NSMutableDictionary dictionary]);
    printf("%d failures\n", failures);
    return failures != 0;
}
