// Run linked against the candidate Foundation/CoreFoundation runtime.
// An NSCache that holds an object under a key and receives another object for the same key does not count it
// as one more object (and charges only the difference in cost), so it evicts nothing that still fits, and while it
// trims it does not leave the cost it is about to add in the running total where a delegate callback, which runs
// outside the cache's lock, sees it.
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

@interface Probe : NSObject <NSCacheDelegate> {
@public
    NSCache *cache;
    int evictions;
    BOOL probed;
}
@end

@implementation Probe
- (void)cache:(NSCache *)c willEvictObject:(id)obj
{
    evictions++;
    if (!probed)
    {
        probed = YES;
        // a free object added while the outer set is still trimming: nothing has to go
        [c setObject:@"probe" forKey:@"probe" cost:0];
    }
}
@end

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    NSAutoreleasePool *pool = [NSAutoreleasePool new];

    // count limit: replacing a key never evicts another one
    NSCache *counted = [[[NSCache alloc] init] autorelease];
    [counted setCountLimit:2];
    [counted setObject:@"a0" forKey:@"a"];
    [counted setObject:@"b0" forKey:@"b"];
    for (int i = 1; i <= 3; i++)
    {
        NSString *a = [NSString stringWithFormat:@"a%d", i], *b = [NSString stringWithFormat:@"b%d", i];
        [counted setObject:a forKey:@"a"];
        [counted setObject:b forKey:@"b"];
        report("replacing keys at the count limit keeps both entries with their new objects",
               [[counted objectForKey:@"a"] isEqual:a] && [[counted objectForKey:@"b"] isEqual:b]);
    }
    [counted setObject:@"c" forKey:@"c"];
    int kept = ([counted objectForKey:@"a"] != nil) + ([counted objectForKey:@"b"] != nil) + ([counted objectForKey:@"c"] != nil);
    report("a new key at the count limit still evicts down to the limit", kept == 2 && [counted objectForKey:@"c"] != nil);

    // cost limit: replacing with the same cost fits whatever the order the cache keeps its entries in
    NSCache *priced = [[[NSCache alloc] init] autorelease];
    [priced setTotalCostLimit:100];
    [priced setObject:@"a" forKey:@"a" cost:60];
    [priced setObject:@"b" forKey:@"b" cost:40];
    [priced setObject:@"a2" forKey:@"a" cost:60];
    [priced setObject:@"b2" forKey:@"b" cost:40];
    report("replacing objects by ones of the same cost at the cost limit evicts nothing",
           [[priced objectForKey:@"a"] isEqual:@"a2"] && [[priced objectForKey:@"b"] isEqual:@"b2"]);
    [priced setObject:@"a3" forKey:@"a" cost:10];
    [priced setObject:@"c" forKey:@"c" cost:50];
    report("the cost freed by a cheaper replacement is available to the next object",
           [priced objectForKey:@"a"] && [priced objectForKey:@"b"] && [priced objectForKey:@"c"]);

    // a dearer replacement evicts others until the total fits, for each of the three entries being the replaced one
    const char *names[] = { "a", "b", "c" };
    int costs[] = { 10, 40, 50 };
    for (int k = 0; k < 3; k++)
    {
        NSCache *over = [[[NSCache alloc] init] autorelease];
        [over setTotalCostLimit:100];
        for (int i = 0; i < 3; i++)
            [over setObject:@"x" forKey:[NSString stringWithUTF8String:names[i]] cost:costs[i]];
        [over setObject:@"new" forKey:[NSString stringWithUTF8String:names[k]] cost:95];
        int total = 0;
        for (int i = 0; i < 3; i++)
        {
            id o = [over objectForKey:[NSString stringWithUTF8String:names[i]]];
            if (i == k)
                report("the replacing object is stored", [o isEqual:@"new"]);
            else if (o)
                total += costs[i];
        }
        report("what remains beside a dearer replacement fits the cost limit", total + 95 <= 100);
    }

    // an object dearer than the whole limit replaces nothing and leaves nothing under its key
    NSCache *huge = [[[NSCache alloc] init] autorelease];
    [huge setTotalCostLimit:100];
    [huge setObject:@"old" forKey:@"a" cost:60];
    [huge setObject:@"too dear" forKey:@"a" cost:150];
    report("an object too dear to be stored removes the object it would have replaced", [huge objectForKey:@"a"] == nil);
    [huge setObject:@"x" forKey:@"x" cost:50];
    [huge setObject:@"y" forKey:@"y" cost:50];
    report("the cost of the removed object is no longer counted", [huge objectForKey:@"x"] && [huge objectForKey:@"y"]);
    [huge removeObjectForKey:@"a"];
    [huge setObject:@"z" forKey:@"z" cost:1];
    int held = ([huge objectForKey:@"x"] != nil) + ([huge objectForKey:@"y"] != nil);
    report("removing a key that is gone does not change the total: one more unit of cost evicts one of the two", held == 1 && [huge objectForKey:@"z"]);

    // the trim of one set does not change the cost another call sees
    Probe *probe = [[[Probe alloc] init] autorelease];
    NSCache *watched = [[[NSCache alloc] init] autorelease];
    probe->cache = watched;
    [watched setDelegate:probe];
    [watched setTotalCostLimit:100];
    [watched setObject:@"a" forKey:@"a" cost:30];
    [watched setObject:@"b" forKey:@"b" cost:30];
    [watched setObject:@"c" forKey:@"c" cost:30];
    [watched setObject:@"d" forKey:@"d" cost:30];
    report("an object over the cost limit evicts one entry, and a free object added during that eviction evicts nothing more", probe->evictions == 1);
    report("the free object added by the delegate is kept", [[watched objectForKey:@"probe"] isEqual:@"probe"]);

    [pool drain];
    printf("%s: nscache_replace_key_accounting\n", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}
