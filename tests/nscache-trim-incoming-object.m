// Run linked against the candidate Foundation/CoreFoundation runtime.
// Adding an object whose cost alone exceeds the total cost limit makes the cache evict what it holds; the trim
// loop must only look at entries that exist. It used to also read one more, never filled, slot of a malloc'd
// array. The child process runs with MallocScribble so that slot is 0xaa bytes (a crash when read); the
// parent reports a crash as FAIL.
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>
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

static int scenario(void)
{
    NSAutoreleasePool *pool = [NSAutoreleasePool new];
    NSCache *cache = [[[NSCache alloc] init] autorelease];
    [cache setTotalCostLimit:100];
    [cache setObject:@"a" forKey:@"a" cost:10];
    [cache setObject:@"b" forKey:@"b" cost:10];
    [cache setObject:@"c" forKey:@"c" cost:10];
    report("small objects within the limit are kept", [cache objectForKey:@"a"] && [cache objectForKey:@"b"] && [cache objectForKey:@"c"]);
    [cache setObject:@"huge" forKey:@"huge" cost:1000];
    report("an object costing more than the limit is not kept", [cache objectForKey:@"huge"] == nil);
    [cache setObject:@"d" forKey:@"d" cost:10];
    report("the cache still works afterwards", [[cache objectForKey:@"d"] isEqual:@"d"]);

    NSCache *counted = [[[NSCache alloc] init] autorelease];
    // a regression guard: this path never reaches the extra slot, the cost limit case above does
    [counted setCountLimit:2];
    [counted setObject:@"a" forKey:@"a"];
    [counted setObject:@"b" forKey:@"b"];
    [counted setObject:@"c" forKey:@"c"];
    int kept = ([counted objectForKey:@"a"] != nil) + ([counted objectForKey:@"b"] != nil) + ([counted objectForKey:@"c"] != nil);
    report("a count limit of 2 keeps at most 2 of 3 objects", kept <= 2 && kept >= 1);
    [pool drain];
    return failures ? 1 : 0;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (getenv("NSCACHE_TEST_CHILD"))
        return scenario();
    pid_t pid = fork();
    if (pid == 0) {
        setenv("NSCACHE_TEST_CHILD", "1", 1);
        setenv("MallocScribble", "1", 1);
        execv(argv[0], argv);
        _exit(127);
    }
    int status = 0;
    waitpid(pid, &status, 0);
    int ok = WIFEXITED(status) && WEXITSTATUS(status) == 0;
    if (!ok)
        printf("child did not finish cleanly (status 0x%x)\n", status);
    printf("%s: nscache_trim_incoming_object\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
