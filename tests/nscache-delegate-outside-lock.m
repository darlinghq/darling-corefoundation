// Run linked against the candidate Foundation/CoreFoundation runtime.
// An NSCache calls user code in four places: the delegate's -cache:willEvictObject: and the content's
// -discardContentIfPossible for an object dearer than the whole cost limit, the -discardContentIfPossible of
// discardable content that a new object replaces, and the -isContentDiscarded that -objectForKey: asks of discardable
// content. That code may use the cache, so it must run outside the cache's lock. A call made with the lock held and
// re-entering the cache never returns, so each case runs in a child process with an alarm: the hang is a FAIL of that
// case, and the other cases still run.
#import <Foundation/Foundation.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static int failures;

static void report(const char *name, int ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    fflush(stdout);
    if (!ok)
        failures++;
}

@interface Probe : NSObject <NSCacheDelegate> {
@public
    int evictions;
    id evicted;
    id seenInside;
}
@end

@implementation Probe
- (void)cache:(NSCache *)c willEvictObject:(id)obj
{
    evictions++;
    evicted = obj;
    // re-enter the cache from the delegate
    seenInside = [c objectForKey:@"dear"];
    [c setObject:@"added-by-delegate" forKey:@"added" cost:1];
}
@end

@interface Discardable : NSObject <NSDiscardableContent> {
@public
    NSCache *cache;
    int discards;
    BOOL discarded;
    BOOL reenterOnQuery;
    BOOL inside;
}
@end

@implementation Discardable
- (BOOL)beginContentAccess { return !discarded; }
- (void)endContentAccess {}
- (void)discardContentIfPossible
{
    discards++;
    discarded = YES;
    if (inside)
        return;
    // re-enter the cache from the discard (once: a trim in the cache discards its discardable content again)
    inside = YES;
    (void)[cache objectForKey:@"dear-content"];
    [cache setObject:@"added-by-discard" forKey:@"added" cost:1];
    inside = NO;
}
- (BOOL)isContentDiscarded
{
    if (reenterOnQuery && !inside)
    {
        // re-enter the cache from the query
        inside = YES;
        (void)[cache objectForKey:@"other"];
        [cache setObject:@"added-by-query" forKey:@"added" cost:0];
        inside = NO;
    }
    return discarded;
}
@end

// The cases start from an empty cache, so a too dear object reaches its branch without a trim of other entries first.
static void tooDearObject(void)
{
    NSCache *cache = [[[NSCache alloc] init] autorelease];
    Probe *probe = [[[Probe alloc] init] autorelease];
    [cache setDelegate:probe];
    [cache setTotalCostLimit:100];
    NSString *tooDear = @"too-dear";
    [cache setObject:tooDear forKey:@"dear" cost:1000];

    report("the delegate is told about the too dear object once", probe->evictions == 1 && probe->evicted == tooDear);
    report("the delegate sees the object is not stored", probe->seenInside == nil);
    report("the delegate can add to the cache", [[cache objectForKey:@"added"] isEqual:@"added-by-delegate"]);
    report("the too dear object is not stored", [cache objectForKey:@"dear"] == nil);
}

static void tooDearContent(void)
{
    NSCache *cache = [[[NSCache alloc] init] autorelease];
    [cache setTotalCostLimit:100];
    Discardable *content = [[[Discardable alloc] init] autorelease];
    content->cache = cache;
    [cache setObject:content forKey:@"dear-content" cost:1000];

    report("too dear discardable content is discarded once", content->discards == 1);
    report("the discard can add to the cache", [[cache objectForKey:@"added"] isEqual:@"added-by-discard"]);
    report("too dear discardable content is not stored", [cache objectForKey:@"dear-content"] == nil);
}

// No limits and no trim discarding, so the discard of the replaced content is the only one.
static void replacedContent(void)
{
    NSCache *cache = [[[NSCache alloc] init] autorelease];
    [cache setEvictsObjectsWithDiscardedContent:NO];
    Discardable *oldContent = [[[Discardable alloc] init] autorelease];
    Discardable *newContent = [[[Discardable alloc] init] autorelease];
    oldContent->cache = cache;
    [cache setObject:oldContent forKey:@"content" cost:0];
    [cache setObject:newContent forKey:@"content" cost:0];

    report("replaced discardable content is discarded once", oldContent->discards == 1);
    report("the discard can add to the cache", [[cache objectForKey:@"added"] isEqual:@"added-by-discard"]);
    report("the replacement is stored", [cache objectForKey:@"content"] == newContent);
}

static void queriedContent(void)
{
    NSCache *cache = [[[NSCache alloc] init] autorelease];
    Discardable *gone = [[[Discardable alloc] init] autorelease];
    gone->cache = cache;
    gone->discarded = YES;
    [cache setObject:gone forKey:@"gone" cost:0];
    gone->reenterOnQuery = YES;
    id found = [cache objectForKey:@"gone"];
    gone->reenterOnQuery = NO;

    report("discarded content is not returned", found == nil);
    report("the query can add to the cache", [[cache objectForKey:@"added"] isEqual:@"added-by-query"]);
    report("discarded content was dropped from the cache", [cache objectForKey:@"gone"] == nil);
}

static void runCase(const char *name, void (*body)(void))
{
    fflush(stdout);
    pid_t pid = fork();
    if (pid == 0)
    {
        NSAutoreleasePool *pool = [NSAutoreleasePool new];
        alarm(10);
        body();
        [pool drain];
        fflush(stdout);
        _exit(failures != 0);
    }

    int status = 0;
    waitpid(pid, &status, 0);
    if (WIFSIGNALED(status) && WTERMSIG(status) == SIGALRM)
        report(name, 0), printf("  (the cache is still locked while user code runs: the case hung)\n");
    else if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
    {
        printf("  (case %s ended with status 0x%x)\n", name, status);
        failures++;
    }
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    runCase("too dear object: delegate", tooDearObject);
    runCase("too dear content: discard", tooDearContent);
    runCase("replaced content: discard", replacedContent);
    runCase("queried content: isContentDiscarded", queriedContent);

    if (failures == 0)
        printf("PASS: nscache_delegate_outside_lock\n");
    return failures != 0;
}
