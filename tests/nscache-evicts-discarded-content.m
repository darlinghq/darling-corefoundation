// Run linked against the candidate Foundation/CoreFoundation runtime.
// With evictsObjectsWithDiscardedContent set (the default) an NSCache evicts the discardable-content objects whose
// content has been discarded when they are looked up. Storing a new object must not discard the content of the
// others, nor evict any of them while the cache is under its limits; a store discards content only for the entries it
// evicts to stay under its limits. Mac OS X 10.14.4 and macOS 26.7.3 behave this way.
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;

static void report(const char *name, int ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    fflush(stdout);
    if (!ok)
        failures++;
}

@interface Content : NSObject <NSDiscardableContent> {
@public
    int discards;
    BOOL discarded;
    BOOL pinned; // content in use: -discardContentIfPossible refuses
}
@end

@implementation Content
- (BOOL)beginContentAccess { return !discarded; }
- (void)endContentAccess {}
- (void)discardContentIfPossible
{
    discards++;
    if (!pinned)
        discarded = YES;
}
- (BOOL)isContentDiscarded { return discarded; }
@end

@interface Probe : NSObject <NSCacheDelegate> {
@public
    int evictions;
    NSMutableArray *evicted;
}
@end

@implementation Probe
- (id)init
{
    self = [super init];
    evicted = [NSMutableArray new];
    return self;
}
- (void)dealloc
{
    [evicted release];
    [super dealloc];
}
- (void)cache:(NSCache *)c willEvictObject:(id)obj
{
    evictions++;
    [evicted addObject:obj];
}
@end

static NSCache *newCache(Probe *probe)
{
    NSCache *c = [[NSCache alloc] init];
    [c setDelegate:probe];
    return [c autorelease];
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    NSAutoreleasePool *pool = [NSAutoreleasePool new];

    // no limit reached: nothing is discarded or evicted by storing another object
    {
        Probe *probe = [[[Probe alloc] init] autorelease];
        NSCache *cache = newCache(probe);
        Content *live = [[[Content alloc] init] autorelease];
        Content *busy = [[[Content alloc] init] autorelease];
        busy->pinned = YES;
        [cache setObject:live forKey:@"live"];
        [cache setObject:busy forKey:@"busy"];
        [cache setObject:@"plain" forKey:@"plain"];
        [cache setObject:@"more" forKey:@"more"];
        report("storing under the limits does not discard available content", live->discards == 0 && busy->discards == 0);
        report("storing under the limits evicts nothing", probe->evictions == 0);
        report("the entries are all still there",
               [cache objectForKey:@"live"] == live && [cache objectForKey:@"busy"] == busy
               && [[cache objectForKey:@"plain"] isEqual:@"plain"] && [[cache objectForKey:@"more"] isEqual:@"more"]);
    }

    // content discarded behind the cache's back: the next store leaves the entry, a lookup does not return it
    {
        Probe *probe = [[[Probe alloc] init] autorelease];
        NSCache *cache = newCache(probe);
        Content *gone = [[[Content alloc] init] autorelease];
        Content *live = [[[Content alloc] init] autorelease];
        [cache setObject:gone forKey:@"gone"];
        [cache setObject:live forKey:@"live"];
        [cache setObject:@"plain" forKey:@"plain"];
        gone->discarded = YES;
        [cache setObject:@"next" forKey:@"next"];
        report("a store under the limits evicts nothing, not even an object whose content was discarded",
               probe->evictions == 0);
        report("a lookup does not return an object whose content was discarded", [cache objectForKey:@"gone"] == nil);
        report("the other entries stay",
               [cache objectForKey:@"live"] == live && [[cache objectForKey:@"plain"] isEqual:@"plain"]
               && [[cache objectForKey:@"next"] isEqual:@"next"] && live->discards == 0);
    }

    // evictsObjectsWithDiscardedContent NO keeps the entry whose content was discarded
    {
        Probe *probe = [[[Probe alloc] init] autorelease];
        NSCache *cache = newCache(probe);
        [cache setEvictsObjectsWithDiscardedContent:NO];
        Content *gone = [[[Content alloc] init] autorelease];
        [cache setObject:gone forKey:@"gone"];
        gone->discarded = YES;
        [cache setObject:@"next" forKey:@"next"];
        report("with evictsObjectsWithDiscardedContent NO the discarded entry is not evicted", probe->evictions == 0);
        report("and it is still returned", [cache objectForKey:@"gone"] == gone);
    }

    // over the count limit: exactly one entry goes, its content is discarded, the others are left alone
    {
        Probe *probe = [[[Probe alloc] init] autorelease];
        NSCache *cache = newCache(probe);
        [cache setCountLimit:2];
        Content *a = [[[Content alloc] init] autorelease];
        Content *b = [[[Content alloc] init] autorelease];
        [cache setObject:a forKey:@"a"];
        [cache setObject:b forKey:@"b"];
        [cache setObject:@"c" forKey:@"c"];
        report("over the count limit exactly one entry is evicted", probe->evictions == 1);
        id victim = probe->evictions == 1 ? [probe->evicted objectAtIndex:0] : nil;
        int expectA = victim == a, expectB = victim == b;
        report("only the evicted entry's content is discarded",
               (victim == a || victim == b) && a->discards == expectA && b->discards == expectB
               && (expectA ? a->discarded : !a->discarded) && (expectB ? b->discarded : !b->discarded));
    }

    [pool drain];
    if (failures)
    {
        printf("FAIL: %d failure(s)\n", failures);
        return 1;
    }
    printf("PASS: nscache_evicts_discarded_content\n");
    return 0;
}
