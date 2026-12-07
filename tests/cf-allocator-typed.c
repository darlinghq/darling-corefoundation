// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: CFAllocatorAllocateTyped and CFAllocatorReallocateTyped (argument order read from one run-time sample in a guest).
// They do what CFAllocatorAllocate and CFAllocatorReallocate do, for the default allocator and for an allocator
// made with callbacks (each callback is called, with the hint and never with the descriptor), and they follow the
// same rules for a NULL pointer (allocate) and a zero size (deallocate, NULL result).
#include <CoreFoundation/CoreFoundation.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void *CFAllocatorAllocateTyped(CFAllocatorRef allocator, CFIndex size, uint64_t descriptor, CFOptionFlags hint);
extern void *CFAllocatorReallocateTyped(CFAllocatorRef allocator, void *ptr, CFIndex newsize, uint64_t descriptor, CFOptionFlags hint);

static int failures;
static int allocs, reallocs, frees;
static CFOptionFlags lastAllocHint, lastReallocHint;

static void report(const char *name, int ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    failures += !ok;
}

static void *cb_alloc(CFIndex size, CFOptionFlags hint, void *info) { allocs++; lastAllocHint = hint; return malloc((size_t)size); }
static void *cb_realloc(void *ptr, CFIndex newsize, CFOptionFlags hint, void *info) { reallocs++; lastReallocHint = hint; return realloc(ptr, (size_t)newsize); }
static void cb_free(void *ptr, void *info) { frees++; free(ptr); }

int main(void)
{
    // default allocator
    unsigned char *p = CFAllocatorAllocateTyped(kCFAllocatorDefault, 64, 0x1122334455667788ULL, 0);
    report("allocate returns memory", p != NULL);
    if (!p)
        return 1;
    memset(p, 0xA5, 64);
    p = CFAllocatorReallocateTyped(kCFAllocatorDefault, p, 4096, 42, 0);
    int kept = p != NULL;
    for (int i = 0; kept && i < 64; i++)
        kept = p[i] == 0xA5;
    report("reallocate grows and keeps the contents", kept);
    report("reallocate to zero size frees and returns NULL", CFAllocatorReallocateTyped(kCFAllocatorDefault, p, 0, 42, 0) == NULL);
    unsigned char *q = CFAllocatorReallocateTyped(kCFAllocatorDefault, NULL, 16, 7, 0);
    report("reallocate of NULL allocates", q != NULL);
    CFAllocatorDeallocate(kCFAllocatorDefault, q);
    void *n = CFAllocatorAllocateTyped(NULL, 8, 1, 0);
    report("NULL allocator means the default one", n != NULL);
    CFAllocatorDeallocate(kCFAllocatorDefault, n);

    // an allocator with callbacks: they are called, whatever the descriptor and the hint are
    CFAllocatorContext ctx = { 0, NULL, NULL, NULL, NULL, cb_alloc, cb_realloc, cb_free, NULL };
    CFAllocatorRef a = CFAllocatorCreate(kCFAllocatorDefault, &ctx);
    void *m = CFAllocatorAllocateTyped(a, 100, 0xFFFFFFFFFFFFFFFFULL, 12345);
    report("the allocate callback is called with the hint, not the descriptor", m != NULL && allocs == 1 && lastAllocHint == 12345);
    m = CFAllocatorReallocateTyped(a, m, 200, 0xDEADBEEFULL, 777);
    report("the reallocate callback is called with the hint, not the descriptor", m != NULL && reallocs == 1 && lastReallocHint == 777);
    if (!m)
        return 1;
    CFAllocatorDeallocate(a, m);
    report("the deallocate callback is called", frees == 1);
    CFRelease(a);

    printf("%s\n", failures ? "FAILED" : "ALL PASS");
    return failures != 0;
}
