// Regression test for CFArray _CFArraySetCapacity shrink heap-buffer overflow,
// OOM NULL-deref crashes in CFArrayCreate/CreateCopy/CreateMutableCopy,
// 32-bit size truncation/negative-count guards, reentrant retain in
// CFArraySetValueAtIndex, empty replace, and sort/bsearch hardening.

#include <CoreFoundation/CoreFoundation.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void _CFArraySetCapacity(CFMutableArrayRef array, CFIndex cap);

static int gFailures = 0;

#define EXPECT(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL line %d: %s\n", __LINE__, (msg)); \
        gFailures++; \
    } \
} while (0)

#define EXPECTF(cond, fmt, ...) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL line %d: " fmt "\n", __LINE__, __VA_ARGS__); \
        gFailures++; \
    } \
} while (0)

typedef struct {
    int failAllocs;
    int allowBeforeFail;
    int allocCount;
    int freeCount;
    CFIndex lastRequestedSize;
} FailAllocState;

static void *failingAlloc(CFIndex allocSize, CFOptionFlags hint, void *info) {
    (void)hint;
    FailAllocState *st = (FailAllocState *)info;
    st->lastRequestedSize = allocSize;
    if (st->failAllocs) {
        if (st->allowBeforeFail > 0) {
            st->allowBeforeFail--;
        } else {
            return NULL;
        }
    }
    void *p = malloc((size_t)allocSize);
    if (p) st->allocCount++;
    return p;
}

static void failingDealloc(void *ptr, void *info) {
    FailAllocState *st = (FailAllocState *)info;
    if (ptr) st->freeCount++;
    free(ptr);
}

static CFAllocatorRef createFailingAllocator(FailAllocState *st) {
    CFAllocatorContext ctx = {
        0,
        st,
        NULL,
        NULL,
        NULL,
        failingAlloc,
        NULL,
        failingDealloc,
        NULL
    };
    return CFAllocatorCreate(kCFAllocatorDefault, &ctx);
}

typedef struct {
    int refcount;
    int value;
} ItemBox;

static const void *boxRetain(CFAllocatorRef alloc, const void *val) {
    (void)alloc;
    ItemBox *b = (ItemBox *)val;
    b->refcount++;
    return val;
}

static void boxRelease(CFAllocatorRef alloc, const void *val) {
    (void)alloc;
    ItemBox *b = (ItemBox *)val;
    b->refcount--;
}

static Boolean boxEqual(const void *v1, const void *v2) {
    return ((const ItemBox *)v1)->value == ((const ItemBox *)v2)->value;
}

static CFComparisonResult boxCompare(const void *v1, const void *v2, void *ctx) {
    (void)ctx;
    int a = ((const ItemBox *)v1)->value;
    int b = ((const ItemBox *)v2)->value;
    if (a < b) return kCFCompareLessThan;
    if (a > b) return kCFCompareGreaterThan;
    return kCFCompareEqualTo;
}

static CFMutableArrayRef gReentrantArr = NULL;
static ItemBox gGrowBoxes[64];
static int gDidGrowInRetain = 0;
static int gClearInRetain = 0;

static const void *reentrantGrowRetain(CFAllocatorRef alloc, const void *val) {
    (void)alloc;
    ItemBox *b = (ItemBox *)val;
    b->refcount++;
    if (gReentrantArr != NULL && gClearInRetain) {
        gClearInRetain = 0;
        CFArrayRemoveAllValues(gReentrantArr);
    } else if (gReentrantArr != NULL && !gDidGrowInRetain) {
        gDidGrowInRetain = 1;
        // Force deque reallocation while CFArraySetValueAtIndex is in progress.
        for (int i = 0; i < 64; i++) {
            gGrowBoxes[i].refcount = 1;
            gGrowBoxes[i].value = 1000 + i;
            CFArrayAppendValue(gReentrantArr, &gGrowBoxes[i]);
        }
    }
    return val;
}

int main(void) {
    // 1. _CFArraySetCapacity shrink must not overflow the heap or corrupt _leftIdx.
    {
        CFMutableArrayRef arr = CFArrayCreateMutable(kCFAllocatorDefault, 0, NULL);
        EXPECT(arr != NULL, "CFArrayCreateMutable failed");
        if (arr != NULL) {
            // Grow deque to a large capacity so _leftIdx > 8 and oldcap == 256.
            _CFArraySetCapacity(arr, 200);
            for (intptr_t i = 1; i <= 5; i++) {
                CFArrayAppendValue(arr, (const void *)i);
            }
            // Requesting a smaller capacity than current deque capacity (count=5 <= cap=6 < oldcap=256)
            // used to allocate 8 slots and memmove 256 slots into it + leave _leftIdx out of bounds.
            _CFArraySetCapacity(arr, 6);
            // Requesting cap < count or cap < 0, or negative newCount in ReplaceValues, must be ignored safely.
            _CFArraySetCapacity(arr, 2);
            _CFArraySetCapacity(arr, -10);
            CFArrayReplaceValues(arr, CFRangeMake(0, 0), NULL, -1);
            EXPECTF(CFArrayGetCount(arr) == 5, "count expected 5 got %ld", (long)CFArrayGetCount(arr));
            for (CFIndex i = 0; i < 5; i++) {
                intptr_t v = (intptr_t)CFArrayGetValueAtIndex(arr, i);
                EXPECTF(v == i + 1, "arr[%ld] expected %ld got %ld", (long)i, (long)(i + 1), (long)v);
            }
            // Growing further must still preserve all elements cleanly.
            _CFArraySetCapacity(arr, 512);
            for (CFIndex i = 0; i < 5; i++) {
                intptr_t v = (intptr_t)CFArrayGetValueAtIndex(arr, i);
                EXPECTF(v == i + 1, "after grow arr[%ld] expected %ld got %ld", (long)i, (long)(i + 1), (long)v);
            }
            CFRelease(arr);
        }
    }

    // 2. OOM in CFArrayCreate / CFArrayCreateCopy / CFArrayCreateMutableCopy / CopyDescription.
    {
        FailAllocState st = { 1, 0, 0, 0, 0 };
        CFAllocatorRef failAlloc = createFailingAllocator(&st);
        const void *vals[2] = { (const void *)1, (const void *)2 };

        EXPECT(CFArrayCreate(failAlloc, vals, 2, NULL) == NULL,
               "CFArrayCreate OOM must return NULL without crashing");
        EXPECT(CFArrayCreateMutable(failAlloc, 0, NULL) == NULL,
               "CFArrayCreateMutable OOM must return NULL without crashing");

        CFArrayRef src = CFArrayCreate(kCFAllocatorDefault, vals, 2, NULL);
        EXPECT(src != NULL, "source CFArrayCreate failed");
        if (src != NULL) {
            EXPECT(CFArrayCreateCopy(failAlloc, src) == NULL,
                   "CFArrayCreateCopy OOM must return NULL without crashing");
            EXPECT(CFArrayCreateMutableCopy(failAlloc, 0, src) == NULL,
                   "CFArrayCreateMutableCopy OOM must return NULL without crashing");
            CFRelease(src);
        }

        // Empty mutable copy must only allocate the CFArray object itself (no eager deque),
        // empty replace must not allocate storage, and CFCopyDescription under OOM must not crash.
        CFArrayRef emptySrc = CFArrayCreate(kCFAllocatorDefault, NULL, 0, NULL);
        EXPECT(emptySrc != NULL, "empty source CFArrayCreate failed");
        if (emptySrc != NULL) {
            st.failAllocs = 1;
            st.allowBeforeFail = 1;
            int beforeAllocs = st.allocCount;
            CFMutableArrayRef emptyCopy = CFArrayCreateMutableCopy(failAlloc, 0, emptySrc);
            EXPECT(emptyCopy != NULL && CFArrayGetCount(emptyCopy) == 0,
                   "empty mutable copy must succeed with a single object allocation");
            EXPECTF(st.allocCount == beforeAllocs + 1,
                    "empty mutable copy must not eagerly allocate deque (allocs=%d)",
                    st.allocCount - beforeAllocs);
            if (emptyCopy != NULL) {
                // Empty replace on empty array must not allocate storage (failAllocs still 1, allow=0).
                CFArrayReplaceValues(emptyCopy, CFRangeMake(0, 0), NULL, 0);
                EXPECTF(st.allocCount == beforeAllocs + 1,
                        "empty replace must not allocate storage (allocs=%d)",
                        st.allocCount - beforeAllocs);
                CFStringRef desc = CFCopyDescription(emptyCopy);
                if (desc != NULL) CFRelease(desc);
                st.failAllocs = 0;
                CFRelease(emptyCopy);
            }
            CFRelease(emptySrc);
        }

        EXPECTF(st.allocCount == st.freeCount, "custom allocator leak (alloc=%d free=%d)",
                st.allocCount, st.freeCount);
        CFRelease(failAlloc);
    }

    // 3. Negative count/capacity, boundary overflow, and 64-bit size > UINT32_MAX.
    {
        FailAllocState recSt = { 1, 0, 0, 0, 0 };
        CFAllocatorRef recAlloc = createFailingAllocator(&recSt);
        const void *v = (const void *)1;
        EXPECT(CFArrayCreate(kCFAllocatorDefault, &v, -1, NULL) == NULL,
               "negative numValues must return NULL");
        EXPECT(CFArrayCreate(kCFAllocatorDefault, NULL, 1, NULL) == NULL,
               "NULL values with numValues > 0 must return NULL");
        EXPECT(CFArrayCreate(recAlloc, &v, (CFIndex)(LONG_MAX / sizeof(void *) + 1), NULL) == NULL &&
               recSt.lastRequestedSize == 0,
               "overflowing numValues must return NULL before calling allocator");
        // Boundary near LONG_MAX that would overflow _CFRuntimeCreateInstance's +sizeof(CFAllocatorRef)+0xF.
        CFIndex nearMax = (CFIndex)((size_t)LONG_MAX / sizeof(void *) - 6);
        recSt.lastRequestedSize = 0;
        EXPECT(CFArrayCreate(recAlloc, &v, nearMax, NULL) == NULL && recSt.lastRequestedSize == 0,
               "near-LONG_MAX numValues must be rejected before _CFRuntimeCreateInstance");
        // 32-bit UInt32 size truncation check: 0x20000001 * 8 == 0x100000008 (> UINT32_MAX on 64-bit).
        recSt.lastRequestedSize = 0;
        EXPECT(CFArrayCreate(recAlloc, &v, (CFIndex)0x20000001L, NULL) == NULL,
               "0x20000001 numValues with failing allocator must return NULL");
        if (sizeof(void *) >= 8) {
            EXPECTF(recSt.lastRequestedSize > (CFIndex)UINT32_MAX,
                    "64-bit size must not truncate to 32-bit (got %ld)", (long)recSt.lastRequestedSize);
        }
        // The capacity of a mutable array is a hint: a negative one is ignored.
        CFMutableArrayRef negative = CFArrayCreateMutable(kCFAllocatorDefault, -1, NULL);
        EXPECT(negative != NULL, "a negative capacity of a mutable array must be ignored");
        if (negative != NULL) {
            CFArrayAppendValue(negative, v);
            EXPECT(CFArrayGetCount(negative) == 1, "append to that array failed");
            CFRelease(negative);
        }
        CFRelease(recAlloc);
    }

    // 4. Reentrant retain in CFArraySetValueAtIndex (grow and clear during retain).
    {
        CFArrayCallBacks cb = { 0, reentrantGrowRetain, boxRelease, NULL, boxEqual };
        ItemBox orig = { 1, 10 };
        ItemBox repl = { 1, 20 };
        ItemBox repl2 = { 1, 30 };
        CFMutableArrayRef arr = CFArrayCreateMutable(kCFAllocatorDefault, 0, &cb);
        EXPECT(arr != NULL, "reentrant array creation failed");
        if (arr != NULL) {
            gReentrantArr = NULL;
            gDidGrowInRetain = 0;
            gClearInRetain = 0;
            CFArrayAppendValue(arr, &orig);
            EXPECTF(orig.refcount == 2, "orig refcount expected 2 got %d", orig.refcount);

            gReentrantArr = arr;
            CFArraySetValueAtIndex(arr, 0, &repl);
            gReentrantArr = NULL;

            EXPECT(gDidGrowInRetain == 1, "reentrant retain must have grown array");
            EXPECTF(CFArrayGetCount(arr) == 65, "count expected 65 got %ld", (long)CFArrayGetCount(arr));
            EXPECT(CFArrayGetValueAtIndex(arr, 0) == &repl, "slot 0 must hold replacement item");
            EXPECTF(orig.refcount == 1, "orig must be released once (ref=%d)", orig.refcount);
            EXPECTF(repl.refcount == 2, "repl must be retained once (ref=%d)", repl.refcount);

            // Reentrant clear during retain: idx becomes out of bounds, repl2 must be released (no leak/OOB).
            gClearInRetain = 1;
            gReentrantArr = arr;
            CFArraySetValueAtIndex(arr, 0, &repl2);
            gReentrantArr = NULL;
            EXPECTF(CFArrayGetCount(arr) == 0, "count after reentrant clear expected 0 got %ld", (long)CFArrayGetCount(arr));
            EXPECTF(repl.refcount == 1, "repl must be released by clear (ref=%d)", repl.refcount);
            EXPECTF(repl2.refcount == 1, "repl2 must be released when idx becomes OOB (ref=%d)", repl2.refcount);

            CFRelease(arr);
            for (int i = 0; i < 64; i++) {
                EXPECTF(gGrowBoxes[i].refcount == 1, "growBox[%d] leaked (ref=%d)", i, gGrowBoxes[i].refcount);
            }
        }
    }

    // 5. Sort (>256 elements) and BSearch (incl. NULL comparator guard) correctness.
    {
        enum { kN = 300 };
        ItemBox boxes[kN];
        CFArrayCallBacks cb = { 0, boxRetain, boxRelease, NULL, boxEqual };
        CFMutableArrayRef arr = CFArrayCreateMutable(kCFAllocatorDefault, 0, &cb);
        EXPECT(arr != NULL, "sort array creation failed");
        if (arr != NULL) {
            for (int i = 0; i < kN; i++) {
                boxes[i].refcount = 1;
                boxes[i].value = (kN - 1 - i) * 3;
                CFArrayAppendValue(arr, &boxes[i]);
            }
            // NULL comparator must not crash.
            CFArraySortValues(arr, CFRangeMake(0, kN), NULL, NULL);
            EXPECT(CFArrayBSearchValues(arr, CFRangeMake(0, kN), &boxes[0], NULL, NULL) == 0,
                   "BSearch with NULL comparator must return range.location");

            CFArraySortValues(arr, CFRangeMake(0, kN), boxCompare, NULL);
            for (int i = 0; i < kN; i++) {
                const ItemBox *got = (const ItemBox *)CFArrayGetValueAtIndex(arr, i);
                EXPECTF(got->value == i * 3, "sorted[%d] expected %d got %d", i, i * 3, got->value);
            }
            ItemBox target = { 1, 150 * 3 };
            CFIndex found = CFArrayBSearchValues(arr, CFRangeMake(0, kN), &target, boxCompare, NULL);
            EXPECTF(found == 150, "BSearch expected 150 got %ld", (long)found);

            ItemBox missing = { 1, 150 * 3 + 1 };
            CFIndex ins = CFArrayBSearchValues(arr, CFRangeMake(0, kN), &missing, boxCompare, NULL);
            EXPECTF(ins == 151, "BSearch insertion point expected 151 got %ld", (long)ins);

            CFRelease(arr);
            for (int i = 0; i < kN; i++) {
                EXPECTF(boxes[i].refcount == 1, "sort box[%d] refcount expected 1 got %d", i, boxes[i].refcount);
            }
        }
    }

    if (gFailures != 0) {
        fprintf(stderr, "TOTAL FAILURES: %d\n", gFailures);
        return 1;
    }
    printf("ALL PASSED\n");
    return 0;
}
