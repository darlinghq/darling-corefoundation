// Regression tests for CFBinaryHeap equality, custom allocator safety,
// OOM handling, compareContext info left alone, NULL callbacks, and
// CFBinaryHeapApplyFunction value lifetime.
// Build: clang -framework CoreFoundation tests/cfbinaryheap-equal-alloc-and-context.c -o test

#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int gFailures = 0;

#define EXPECT(cond, msg)                                                      \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "FAIL line %d: %s\n", __LINE__, (msg));            \
            gFailures++;                                                       \
        }                                                                      \
    } while (0)

#define EXPECTF(cond, fmt, ...)                                                \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "FAIL line %d: " fmt "\n", __LINE__, __VA_ARGS__); \
            gFailures++;                                                       \
        }                                                                      \
    } while (0)

// Custom CFAllocator with 16-byte aligned header so freeing a foreign pointer
// (e.g. one allocated by kCFAllocatorSystemDefault) fails loudly, plus an
// optional failAllocs switch for OOM testing.
#define TAG_MAGIC 0x5441474248454150ULL

typedef struct {
    uint64_t magic;
    uint64_t pad;
} TagHeader;

typedef struct {
    int allocCount;
    int freeCount;
    int foreignFreeCount;
    int failAllocs;
} TaggedAllocStats;

static void *taggedAlloc(CFIndex allocSize, CFOptionFlags hint, void *info) {
    (void)hint;
    TaggedAllocStats *st = (TaggedAllocStats *)info;
    if (st->failAllocs) return NULL;
    size_t total = sizeof(TagHeader) + (size_t)(allocSize > 0 ? allocSize : 1);
    TagHeader *raw = (TagHeader *)malloc(total);
    if (!raw) return NULL;
    raw->magic = TAG_MAGIC;
    raw->pad = 0;
    st->allocCount++;
    return (void *)(raw + 1);
}

static void *taggedRealloc(void *ptr, CFIndex newsize, CFOptionFlags hint, void *info) {
    (void)hint;
    TaggedAllocStats *st = (TaggedAllocStats *)info;
    if (!ptr) return taggedAlloc(newsize, hint, info);
    if (st->failAllocs) return NULL;
    TagHeader *raw = ((TagHeader *)ptr) - 1;
    if (raw->magic != TAG_MAGIC) {
        st->foreignFreeCount++;
        return NULL;
    }
    size_t total = sizeof(TagHeader) + (size_t)(newsize > 0 ? newsize : 1);
    TagHeader *nraw = (TagHeader *)realloc(raw, total);
    if (!nraw) return NULL;
    return (void *)(nraw + 1);
}

static void taggedDealloc(void *ptr, void *info) {
    if (!ptr) return;
    TaggedAllocStats *st = (TaggedAllocStats *)info;
    TagHeader *raw = ((TagHeader *)ptr) - 1;
    if (raw->magic != TAG_MAGIC) {
        st->foreignFreeCount++;
        return;
    }
    raw->magic = 0;
    st->freeCount++;
    free(raw);
}

typedef struct {
    int refcount;
    int reverse;
} CtxBox;

static const void *ctxRetain(const void *info) {
    CtxBox *box = (CtxBox *)info;
    box->refcount++;
    return info;
}

static void ctxRelease(const void *info) {
    CtxBox *box = (CtxBox *)info;
    box->refcount--;
}

static CFComparisonResult intPtrCompare(const void *a, const void *b, void *info) {
    const int *ia = (const int *)a;
    const int *ib = (const int *)b;
    CtxBox *box = (CtxBox *)info;
    int va = *ia;
    int vb = *ib;
    if (box && box->reverse) {
        int tmp = va; va = vb; vb = tmp;
    }
    if (va < vb) return kCFCompareLessThan;
    if (va > vb) return kCFCompareGreaterThan;
    return kCFCompareEqualTo;
}

typedef struct {
    int value;
    uint32_t alive;
} BoxedInt;

#define BOX_ALIVE 0xA11FE001U
#define BOX_DEAD  0xDEAD0001U

static const void *boxRetain(CFAllocatorRef alloc, const void *ptr) {
    (void)alloc;
    const BoxedInt *src = (const BoxedInt *)ptr;
    BoxedInt *copy = (BoxedInt *)malloc(sizeof(BoxedInt));
    copy->value = src->value;
    copy->alive = BOX_ALIVE;
    return copy;
}

static void boxRelease(CFAllocatorRef alloc, const void *ptr) {
    (void)alloc;
    BoxedInt *b = (BoxedInt *)ptr;
    b->alive = BOX_DEAD;
    free(b);
}

static CFComparisonResult boxCompare(const void *a, const void *b, void *info) {
    (void)info;
    const BoxedInt *ba = (const BoxedInt *)a;
    const BoxedInt *bb = (const BoxedInt *)b;
    if (ba->value < bb->value) return kCFCompareLessThan;
    if (ba->value > bb->value) return kCFCompareGreaterThan;
    return kCFCompareEqualTo;
}

typedef struct {
    CFBinaryHeapRef origHeap;
    int seen;
    int lastVal;
    int sawDead;
    int outOfOrder;
} ApplyState;

static void checkAliveApplier(const void *val, void *ctx) {
    ApplyState *st = (ApplyState *)ctx;
    const BoxedInt *b = (const BoxedInt *)val;
    if (b->alive != BOX_ALIVE) {
        st->sawDead++;
    }
    if (st->seen > 0 && b->value < st->lastVal) {
        st->outOfOrder++;
    }
    st->lastVal = b->value;
    st->seen++;
    if (st->origHeap && CFBinaryHeapGetCount(st->origHeap) > 0) {
        CFBinaryHeapRemoveAllValues(st->origHeap);
    }
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);

    // 1. CFEqual on heaps with distinct equal CFStrings, unequal CFStrings, and empty heaps.
    {
        CFBinaryHeapRef h1 = CFBinaryHeapCreate(kCFAllocatorDefault, 0, &kCFStringBinaryHeapCallBacks, NULL);
        CFBinaryHeapRef h2 = CFBinaryHeapCreate(kCFAllocatorDefault, 0, &kCFStringBinaryHeapCallBacks, NULL);
        CFBinaryHeapRef h3 = CFBinaryHeapCreate(kCFAllocatorDefault, 0, &kCFStringBinaryHeapCallBacks, NULL);
        CFBinaryHeapRef hNullCb = CFBinaryHeapCreate(kCFAllocatorDefault, 0, NULL, NULL);

        EXPECT(CFEqual(h1, h2), "empty heaps with same comparator must be CFEqual");
        EXPECT(!CFEqual(h1, hNullCb), "empty heaps with different comparators must not be CFEqual");
        CFStringRef emptyDesc = CFCopyDescription(h1);
        EXPECT(emptyDesc != NULL && CFStringGetLength(emptyDesc) > 0, "CFCopyDescription on empty heap must succeed");
        if (emptyDesc) CFRelease(emptyDesc);

        const char *words1[] = { "cherry", "apple", "banana" };
        const char *words2[] = { "banana", "cherry", "apple" };
        const char *words3[] = { "apple", "banana", "date" };

        for (int i = 0; i < 3; i++) {
            CFStringRef s1 = CFStringCreateWithCString(kCFAllocatorDefault, words1[i], kCFStringEncodingUTF8);
            CFStringRef s2 = CFStringCreateWithCString(kCFAllocatorDefault, words2[i], kCFStringEncodingUTF8);
            CFStringRef s3 = CFStringCreateWithCString(kCFAllocatorDefault, words3[i], kCFStringEncodingUTF8);
            CFBinaryHeapAddValue(h1, s1);
            CFBinaryHeapAddValue(h2, s2);
            CFBinaryHeapAddValue(h3, s3);
            CFRelease(s1);
            CFRelease(s2);
            CFRelease(s3);
        }

        EXPECT(CFEqual(h1, h2), "equal CFBinaryHeaps with distinct equal strings must be CFEqual");
        EXPECT(!CFEqual(h1, h3), "different CFBinaryHeaps must not be CFEqual");
        EXPECT(!CFEqual(h2, h3), "different CFBinaryHeaps (h2 vs h3) must not be CFEqual");

        CFRelease(h1);
        CFRelease(h2);
        CFRelease(h3);
        CFRelease(hNullCb);
    }

    // 2. Large (>256 items) CFEqual + CFCopyDescription with tagged custom CFAllocator, plus OOM safety.
    {
        TaggedAllocStats stats = { 0, 0, 0, 0 };
        CFAllocatorContext actx = { 0, &stats, NULL, NULL, NULL, taggedAlloc, taggedRealloc, taggedDealloc, NULL };
        CFAllocatorRef customAlloc = CFAllocatorCreate(kCFAllocatorDefault, &actx);

        CFBinaryHeapCallBacks cb = { 0, NULL, NULL, NULL, intPtrCompare };
        CFBinaryHeapRef h1 = CFBinaryHeapCreate(customAlloc, 0, &cb, NULL);
        CFBinaryHeapRef h2 = CFBinaryHeapCreate(customAlloc, 0, &cb, NULL);
        CFBinaryHeapRef hDiff = CFBinaryHeapCreate(customAlloc, 0, &cb, NULL);

        enum { kLarge = 300 };
        int vals1[kLarge], vals2[kLarge], valsDiff[kLarge];
        for (int i = 0; i < kLarge; i++) {
            vals1[i] = i;
            vals2[i] = kLarge - 1 - i;
            valsDiff[i] = (i == 50) ? 9999 : i;
            CFBinaryHeapAddValue(h1, &vals1[i]);
            CFBinaryHeapAddValue(h2, &vals2[i]);
            CFBinaryHeapAddValue(hDiff, &valsDiff[i]);
        }

        EXPECT(CFEqual(h1, h2), "large (>256) equal heaps must be CFEqual");
        EXPECT(!CFEqual(h1, hDiff), "large (>256) unequal heaps must not be CFEqual");
        EXPECTF(stats.foreignFreeCount == 0,
                "CFEqual must not deallocate temp buffer with heap allocator (foreign=%d)",
                stats.foreignFreeCount);

        CFStringRef desc = CFCopyDescription(h1);
        EXPECT(desc != NULL && CFStringGetLength(desc) > 0, "CFCopyDescription on large (>256) heap must succeed");
        if (desc) CFRelease(desc);
        EXPECTF(stats.foreignFreeCount == 0,
                "CFCopyDescription must not deallocate temp buffer with heap allocator (foreign=%d)",
                stats.foreignFreeCount);

        // Simulated OOM during CFEqual/CFCopyDescription must not read uninitialized buffers or crash.
        stats.failAllocs = 1;
        EXPECT(!CFEqual(h1, h2), "CFEqual must return false cleanly when heap copy OOMs");
        CFStringRef oomDesc = CFCopyDescription(h1);
        if (oomDesc) CFRelease(oomDesc);
        stats.failAllocs = 0;
        EXPECTF(stats.foreignFreeCount == 0,
                "OOM paths must not cause foreign frees (foreign=%d)",
                stats.foreignFreeCount);

        CFRelease(h1);
        CFRelease(h2);
        CFRelease(hDiff);
        EXPECTF(stats.allocCount > 0 && stats.allocCount == stats.freeCount,
                "custom allocator alloc/free mismatch (alloc=%d free=%d)",
                stats.allocCount, stats.freeCount);
        CFRelease(customAlloc);
    }

    // 3. The compareContext info is neither retained nor released, as on macOS 26.7.3.
    {
        CtxBox box = { 1, 1 };
        CFBinaryHeapCompareContext cctx = { 0, &box, ctxRetain, ctxRelease, NULL };
        CFBinaryHeapCallBacks cb = { 0, NULL, NULL, NULL, intPtrCompare };

        CFBinaryHeapRef h = CFBinaryHeapCreate(kCFAllocatorDefault, 0, &cb, &cctx);
        EXPECTF(box.refcount == 1, "CFBinaryHeapCreate must not retain compareContext.info (got %d)", box.refcount);

        int a = 10, b = 30, c = 20;
        CFBinaryHeapAddValue(h, &a);
        CFBinaryHeapAddValue(h, &b);
        CFBinaryHeapAddValue(h, &c);
        EXPECT(*(const int *)CFBinaryHeapGetMinimum(h) == 30, "reverse context must put 30 first");

        CFBinaryHeapRef copy = CFBinaryHeapCreateCopy(kCFAllocatorDefault, 0, h);
        EXPECTF(box.refcount == 1, "CFBinaryHeapCreateCopy must not retain compareContext.info (got %d)", box.refcount);

        CFRelease(copy);
        EXPECTF(box.refcount == 1, "releasing the copy must not release compareContext.info (got %d)", box.refcount);

        CFRelease(h);
        EXPECTF(box.refcount == 1, "releasing the heap must not release compareContext.info (got %d)", box.refcount);

        CFBinaryHeapCompareContext nullInfoCtx = { 0, NULL, CFRetain, CFRelease, NULL };
        CFBinaryHeapRef hNull = CFBinaryHeapCreate(kCFAllocatorDefault, 0, &kCFStringBinaryHeapCallBacks, &nullInfoCtx);
        EXPECT(hNull != NULL, "heap with NULL context info and CFRetain/CFRelease must succeed");
        if (hNull) CFRelease(hNull);

        // No retain callback: nothing was retained, so nothing is released.
        void *info = malloc(16);
        CFBinaryHeapCompareContext freeCtx = { 0, info, NULL, (void (*)(const void *))free, NULL };
        CFBinaryHeapRef hFree = CFBinaryHeapCreate(kCFAllocatorDefault, 0, &cb, &freeCtx);
        CFBinaryHeapRef hFreeCopy = CFBinaryHeapCreateCopy(kCFAllocatorDefault, 0, hFree);
        CFRelease(hFreeCopy);
        CFRelease(hFree);
        free(info);

        CtxBox unretained = { 1, 1 };
        CFBinaryHeapCompareContext releaseOnlyCtx = { 0, &unretained, NULL, ctxRelease, NULL };
        CFRelease(CFBinaryHeapCreate(kCFAllocatorDefault, 0, &cb, &releaseOnlyCtx));
        EXPECTF(unretained.refcount == 1, "a context without retain must not be released (got %d)", unretained.refcount);
    }

    // 4. NULL callbacks (pointer ordering & equality, count, contains, getValues).
    {
        CFBinaryHeapRef p1 = CFBinaryHeapCreate(kCFAllocatorDefault, 0, NULL, NULL);
        CFBinaryHeapRef p2 = CFBinaryHeapCreate(kCFAllocatorDefault, 0, NULL, NULL);
        int arr[4] = { 0, 1, 2, 3 };
        CFBinaryHeapAddValue(p1, &arr[2]);
        CFBinaryHeapAddValue(p1, &arr[0]);
        CFBinaryHeapAddValue(p1, &arr[2]);
        CFBinaryHeapAddValue(p2, &arr[2]);
        CFBinaryHeapAddValue(p2, &arr[2]);
        CFBinaryHeapAddValue(p2, &arr[0]);

        EXPECT(CFEqual(p1, p2), "NULL-callback heaps with same pointers must be CFEqual");
        EXPECT(CFBinaryHeapContainsValue(p1, &arr[0]), "NULL-callback ContainsValue must find present ptr");
        EXPECT(!CFBinaryHeapContainsValue(p1, &arr[3]), "NULL-callback ContainsValue must not find absent ptr");
        EXPECTF(CFBinaryHeapGetCountOfValue(p1, &arr[2]) == 2,
                "NULL-callback GetCountOfValue expected 2, got %ld",
                (long)CFBinaryHeapGetCountOfValue(p1, &arr[2]));

        const void *out[3] = { NULL, NULL, NULL };
        CFBinaryHeapGetValues(p1, out);
        EXPECT(out[0] == &arr[0] && out[1] == &arr[2] && out[2] == &arr[2],
               "NULL-callback GetValues must return pointers in ascending address order");

        CFRelease(p1);
        CFRelease(p2);
    }

    // 5. CFBinaryHeapApplyFunction keeps each value alive while applier runs.
    {
        CFBinaryHeapCallBacks cb = { 0, boxRetain, boxRelease, NULL, boxCompare };
        CFBinaryHeapRef h = CFBinaryHeapCreate(kCFAllocatorDefault, 0, &cb, NULL);
        int nums[] = { 40, 10, 30, 20, 50 };
        for (int i = 0; i < 5; i++) {
            BoxedInt tmp = { nums[i], BOX_ALIVE };
            CFBinaryHeapAddValue(h, &tmp);
        }

        ApplyState st = { h, 0, 0, 0, 0 };
        CFBinaryHeapApplyFunction(h, checkAliveApplier, &st);
        EXPECTF(st.seen == 5, "applier must see all 5 elements (got %d)", st.seen);
        EXPECTF(st.sawDead == 0, "applier must not receive freed/dead values (sawDead=%d)", st.sawDead);
        EXPECTF(st.outOfOrder == 0, "applier must receive elements in sorted order (outOfOrder=%d)", st.outOfOrder);

        CFRelease(h);
    }

    if (gFailures != 0) {
        fprintf(stderr, "TOTAL FAILURES: %d\n", gFailures);
        return 1;
    }
    printf("ALL PASSED\n");
    return 0;
}
