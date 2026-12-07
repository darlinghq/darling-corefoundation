// empty-singletons.m: guest test, behaviour of the shared empty collections of OUR CoreFoundation/Foundation.
// Black-box, public API only. For each way of obtaining an empty array/dictionary: its class, whether repeated requests return the same
// object, its retainCount, and for a shared one that 2000 extra releases leave it unchanged (same identity, same retainCount, still empty).
// An over-release that deallocates it shows as a crash of that probe's child process. MRC (-fno-objc-arc).
#import <Foundation/Foundation.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
#define printf(...) fprintf(stderr, __VA_ARGS__)
#include <objc/runtime.h>

extern id __NSArray0__, __NSDictionary0__;   // exported by CoreFoundation (CFInternal.h:577-578)
#if __OBJC2__
// the constant collection singletons exist in the 64-bit runtime only; there the exported empty dictionary is one of them
extern struct { void *isa; } __NSArray0__struct, __NSDictionary0__struct;
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d ", __func__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void probe_body(const char *name, id (*get)(void), Class kind) {
    id a = get(), b = get();
    if (!a) { printf("%s: not available (nil)\n", name); return; }
    unsigned long rc0 = (unsigned long)[a retainCount];
    printf("%s: class=%s shared=%d retainCount=%lu\n", name, object_getClassName(a), a == b, rc0);
    if (a != b) return;   // every request returns a new owned object: releasing it is the caller's own business
    // the shared empty collection is never deallocated: extra releases (through both -release and CFRelease) change nothing
    for (int i = 0; i < 1000; i++) { [a release]; CFRelease((CFTypeRef)a); }
    id c = get();
    unsigned long rc1 = (unsigned long)[a retainCount];
    CHECK(c == a, "%s identity changed after 2000 extra releases (%p -> %p)", name, a, c);
    CHECK(rc1 == rc0, "%s retainCount changed from %lu to %lu after 2000 extra releases", name, rc0, rc1);
    CHECK([c count] == 0, "%s not empty/usable after extra releases", name);
    CHECK([c isKindOfClass:kind], "%s not a %s", name, class_getName(kind));
}

static id g_arrayClassAlloc(void) { return [[NSArray alloc] init]; }
static id g_array(void) { return [NSArray array]; }
static id g_literal(void) { return @[]; }
static id g_new(void) { return [NSArray new]; }
static id g_cfarray(void) { return (id)CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks); }
static id g_marray_copy(void) { return [[NSMutableArray array] copy]; }
static id g_sym_array(void) { return __NSArray0__; }
#if __OBJC2__
static id g_struct_array(void) { return (id)&__NSArray0__struct; }
#endif
static id g_dict(void) { return [NSDictionary dictionary]; }
static id g_dliteral(void) { return @{}; }
static id g_cfdict(void) { return (id)CFDictionaryCreate(NULL, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks); }
#if __OBJC2__
static id g_sym_dict(void) { return __NSDictionary0__; }
static id g_struct_dict(void) { return (id)&__NSDictionary0__struct; }
#endif

// each probe runs in its own child: a deallocated shared object crashes the child, not the whole test
static void probe(const char *name, id (*get)(void), Class kind) {
    fflush(stdout); fflush(stderr);
    pid_t pid = fork();
    if (pid == 0) { @autoreleasepool { probe_body(name, get, kind); } _exit(fails ? 1 : 0); }
    int st = 0;
    waitpid(pid, &st, 0);
    if (WIFSIGNALED(st)) { fails++; printf("FAIL %s: child died with signal %d\n", name, WTERMSIG(st)); }
    else if (WEXITSTATUS(st)) fails++;
}

int main(void) {
    @autoreleasepool {
        probe("[[NSArray alloc] init]", g_arrayClassAlloc, [NSArray class]);
        probe("[NSArray array]", g_array, [NSArray class]);
        probe("@[]", g_literal, [NSArray class]);
        probe("[NSArray new]", g_new, [NSArray class]);
        probe("CFArrayCreate(0)", g_cfarray, [NSArray class]);
        probe("[[NSMutableArray array] copy]", g_marray_copy, [NSArray class]);
        probe("__NSArray0__", g_sym_array, [NSArray class]);
#if __OBJC2__
        probe("&__NSArray0__struct", g_struct_array, [NSArray class]);
#endif
        // [NSSet set] and [NSOrderedSet orderedSet] are not probed: macOS 10.14.4 and 26.7.3 share one empty set and
        // one empty ordered set, but with an ordinary retain count, and extra releases free them there too.
        probe("[NSDictionary dictionary]", g_dict, [NSDictionary class]);
        probe("@{}", g_dliteral, [NSDictionary class]);
        probe("CFDictionaryCreate(0)", g_cfdict, [NSDictionary class]);
#if __OBJC2__
        probe("__NSDictionary0__", g_sym_dict, [NSDictionary class]);
        probe("&__NSDictionary0__struct", g_struct_dict, [NSDictionary class]);
#endif
    }
    printf("%s fails=%d\n", fails ? "FAILED" : "PASSED", fails);
    return fails != 0;
}
