// Copyright (C) 2026 Lubos Dolezel
// Pins the QUIRK at +[NSMethodSignature signatureWithObjCTypes:]: equal type strings give one object, also to several
// threads at once, and it outlives the autorelease pool it was obtained in. Different strings give different objects,
// even when they describe the same types. MRC. The test runs unchanged on macOS (passes on 26.7.3).
// Build against Foundation and run it.
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

#define THREADS 8
#define STRINGS 500

static int failures, deallocated;
static void expect(int ok, const char *what)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}

// Tells when the object it is associated with is deallocated.
@interface Tracker : NSObject
@end
@implementation Tracker
- (void)dealloc
{
    deallocated++;
    [super dealloc];
}
@end

static NSMethodSignature *seen[THREADS][STRINGS];
static volatile int ready;

static void *racer(void *arg)
{
    NSAutoreleasePool *pool = [NSAutoreleasePool new];
    __sync_fetch_and_add(&ready, 1);
    while (ready < THREADS)
        ;
    for (int i = 0; i < STRINGS; i++)
    {
        char types[64];
        snprintf(types, sizeof types, "v@:{Race%d=ii}", i);
        seen[(long)arg][i] = [[NSMethodSignature signatureWithObjCTypes:types] retain];
    }
    [pool release];
    return NULL;
}

int main(void)
{
    static char key;
    char types[] = "v@:{Unique=id}@\"NSString\"";
    NSAutoreleasePool *pool = [NSAutoreleasePool new];
    NSMethodSignature *kept = [NSMethodSignature signatureWithObjCTypes:types];
    expect(kept == [NSMethodSignature signatureWithObjCTypes:"v@:{Unique=id}@\"NSString\""], "equal type strings give one object");
    expect(kept != [NSMethodSignature signatureWithObjCTypes:"v@:{Unique=id}@"], "a string without the class name gives another object");
    expect([NSMethodSignature signatureWithObjCTypes:"v@:"] != [NSMethodSignature signatureWithObjCTypes:"v16@0:8"], "a string with offsets gives another object");
    expect([NSObject instanceMethodSignatureForSelector:@selector(description)]
          == [NSMethodSignature signatureWithObjCTypes:method_getTypeEncoding(class_getInstanceMethod([NSObject class], @selector(description)))],
          "instanceMethodSignatureForSelector: gives the object of its type string");
    Tracker *tracker = [Tracker new];
    objc_setAssociatedObject(kept, &key, tracker, OBJC_ASSOCIATION_RETAIN);
    [tracker release];
    memset(types, 'i', sizeof types - 1);
    [pool release];

    expect(deallocated == 0, "the object outlives the autorelease pool");
    if (deallocated == 0)
    {
        pool = [NSAutoreleasePool new];
        expect(kept == [NSMethodSignature signatureWithObjCTypes:"v@:{Unique=id}@\"NSString\""], "a later call gives the same object");
        expect([kept numberOfArguments] == 4 && strncmp([kept getArgumentTypeAtIndex:2], "{Unique=id}", 11) == 0, "the object still describes its types");
        [pool release];
    }

    pthread_t threads[THREADS];
    for (long t = 0; t < THREADS; t++)
        pthread_create(&threads[t], NULL, racer, (void *)t);
    for (int t = 0; t < THREADS; t++)
        pthread_join(threads[t], NULL);
    int shared = 0;
    for (int i = 0; i < STRINGS; i++)
    {
        int same = 1;
        for (int t = 1; t < THREADS; t++)
            same &= seen[t][i] == seen[0][i];
        shared += same;
    }
    expect(shared == STRINGS, "threads that ask for a new string at the same time get one object");

    printf("%s\n", failures ? "FAILED" : "PASSED");
    return failures != 0;
}
