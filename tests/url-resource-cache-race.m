// Guest test: several threads read the resource values of one NSURL while another clears its cache and sets a
// temporary value. A race: a passing run does not prove that there is none. The system values exercise the read
// of the recorded value; the temporary value only uses a path that was locked already.
// CFLAGS: -fno-objc-arc -framework Foundation
#import <Foundation/Foundation.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

enum { READERS = 8, SECONDS_TO_RUN = 5 };

static NSString *const temporaryKey = @"DarlingTestKey";
static NSString *const temporaryText = @"a temporary value that is long enough to live on the heap";
static NSURL *url;
static NSArray *keys;
static NSDictionary *expected;
static atomic_int stop, failures;
static atomic_long reads;

// A system value is always there. The temporary one is absent between a clear and the next set.
static void expectValue(NSString *key, id value)
{
    atomic_fetch_add(&reads, 1);
    if ([key isEqualToString:temporaryKey])
    {
        if (value == nil || [value isEqual:temporaryText])
            return;
    }
    else if ([value isEqual:[expected objectForKey:key]])
    {
        return;
    }
    if (atomic_fetch_add(&failures, 1) < 10)
        printf("FAIL wrong value of %s\n", [key UTF8String]);
}

static void *reader(void *unused)
{
    while (!atomic_load(&stop))
    {
        @autoreleasepool
        {
            for (NSString *key in keys)
            {
                id value = nil;
                if (![url getResourceValue:&value forKey:key error:NULL])
                    value = nil;
                expectValue(key, value);
            }
            NSDictionary *values = [url resourceValuesForKeys:keys error:NULL];
            for (NSString *key in keys)
                expectValue(key, [values objectForKey:key]);
        }
    }
    return NULL;
}

static void *writer(void *unused)
{
    while (!atomic_load(&stop))
    {
        @autoreleasepool
        {
            [url removeAllCachedResourceValues];
            // A new object each time, so that the cache holds the only lasting reference.
            [url setTemporaryResourceValue:[NSMutableString stringWithString:temporaryText] forKey:temporaryKey];
            usleep(20);
        }
    }
    return NULL;
}

int main(void)
{
    @autoreleasepool
    {
        char root[] = "/tmp/darling-url-race-XXXXXX";
        if (!mkdtemp(root))
            return 2;
        NSString *file = [[NSString stringWithUTF8String:root] stringByAppendingPathComponent:@"a file with a longer name.txt"];
        int fd = open([file fileSystemRepresentation], O_CREAT | O_EXCL | O_WRONLY, 0600);
        if (fd < 0 || write(fd, "hello, cache race", 17) != 17 || close(fd) != 0)
            return 2;
        url = [[NSURL fileURLWithPath:file] retain];
        NSArray *systemKeys = @[NSURLNameKey, NSURLPathKey, NSURLFileSizeKey, NSURLContentModificationDateKey];
        keys = [[systemKeys arrayByAddingObject:temporaryKey] retain];
        expected = [[url resourceValuesForKeys:systemKeys error:NULL] retain];
        if ([expected count] != [systemKeys count]
            || ![[expected objectForKey:NSURLNameKey] isEqual:[file lastPathComponent]]
            || [[expected objectForKey:NSURLFileSizeKey] intValue] != 17)
        {
            printf("FAIL the values before the threads start\n");
            return 1;
        }

        pthread_t threads[READERS + 1];
        for (int i = 0; i <= READERS; i++)
        {
            if (pthread_create(&threads[i], NULL, i < READERS ? reader : writer, NULL) != 0)
                return 2;
        }
        sleep(SECONDS_TO_RUN);
        atomic_store(&stop, 1);
        for (int i = 0; i <= READERS; i++)
            pthread_join(threads[i], NULL);

        unlink([file fileSystemRepresentation]);
        rmdir(root);
        printf("%s: %ld values read, %d wrong\n", atomic_load(&failures) ? "FAILED" : "PASS", atomic_load(&reads),
            atomic_load(&failures));
        return atomic_load(&failures) != 0;
    }
}
