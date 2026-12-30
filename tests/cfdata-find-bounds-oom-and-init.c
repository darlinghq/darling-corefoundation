// Regression test for CFData bugs:
// 1. CFDataReplaceBytes self-overlap (tail shift without grow, fixed-inline, grow, equal-len)
//    and needsToZero invalidation when shrinking via CFDataDeleteBytes/CFDataReplaceBytes.
// 2. CFDataFind anchored+backwards clamping order, OOB ranges, multi-occurrence direction,
//    index-0 backwards step boundary, single/repeating/equal-length needles, non-zero ranges.
// 3. __CFDataInit validation (negative/NULL/fixed-cap-too-small/CFDATA_MAX_SIZE),
//    CFDataSetLength & CFDataReplaceBytes immutability, and OOM safety.

#include <CoreFoundation/CoreFoundation.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
} FailAllocState;

static void *failingAlloc(CFIndex allocSize, CFOptionFlags hint, void *info) {
    (void)hint;
    FailAllocState *st = (FailAllocState *)info;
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

static void expectDataEquals(CFDataRef d, const char *expected, const char *label) {
    CFIndex expLen = (CFIndex)strlen(expected);
    CFIndex gotLen = CFDataGetLength(d);
    const uint8_t *bytes = CFDataGetBytePtr(d);
    EXPECTF(gotLen == expLen && (expLen == 0 || (bytes != NULL && memcmp(bytes, expected, (size_t)expLen) == 0)),
            "%s: got len=%ld '%.*s' expected '%s'",
            label, (long)gotLen, (int)gotLen, bytes ? (const char *)bytes : "", expected);
}

int main(void) {
    // 1. CFDataReplaceBytes self-overlap (no-grow shift, fixed-inline, grow, equal-len)
    //    and needsToZero when shrinking via CFDataDeleteBytes/CFDataReplaceBytes.
    {
        CFMutableDataRef d = CFDataCreateMutable(kCFAllocatorDefault, 0);
        EXPECT(d != NULL, "CFDataCreateMutable failed");
        if (d != NULL) {
            // Grow capacity well past 13 bytes so replace shifts tail without growing.
            CFDataSetLength(d, 64);
            CFDataSetLength(d, 0);
            CFDataAppendBytes(d, (const uint8_t *)"0123456789", 10);

            // Growing-length replace: tail "123456789" shifts right over source "45".
            CFDataReplaceBytes(d, CFRangeMake(0, 1), CFDataGetBytePtr(d) + 2, 4);
            expectDataEquals(d, "2345123456789", "in-place grow self-overlap");

            // Shrinking-length replace: tail "3456789" shifts left over source "51".
            CFDataReplaceBytes(d, CFRangeMake(0, 6), CFDataGetBytePtr(d) + 3, 2);
            expectDataEquals(d, "513456789", "in-place shrink self-overlap");

            // Equal-length overlapping replace (no tail shift; memmove handles overlap).
            CFDataReplaceBytes(d, CFRangeMake(1, 4), CFDataGetBytePtr(d) + 3, 4);
            expectDataEquals(d, "545676789", "equal-len self-overlap");

            CFRelease(d);
        }

        // Fresh growable data (initial capacity 16): self-append 16 -> 32 forces __CFDataGrow.
        CFMutableDataRef gd = CFDataCreateMutable(kCFAllocatorDefault, 0);
        EXPECT(gd != NULL, "fresh growable CFDataCreateMutable failed");
        if (gd != NULL) {
            CFDataAppendBytes(gd, (const uint8_t *)"abcdefghijklmnop", 16);
            CFDataAppendBytes(gd, CFDataGetBytePtr(gd), 16);
            expectDataEquals(gd, "abcdefghijklmnopabcdefghijklmnop", "grow self-overlap");
            CFRelease(gd);
        }

        // Fixed-capacity inline mutable data: tail-shift self-overlap + shrink/re-expand zeroing.
        CFMutableDataRef fd = CFDataCreateMutable(kCFAllocatorDefault, 32);
        EXPECT(fd != NULL, "fixed CFDataCreateMutable failed");
        if (fd != NULL) {
            CFDataAppendBytes(fd, (const uint8_t *)"0123456789", 10);
            CFDataReplaceBytes(fd, CFRangeMake(0, 1), CFDataGetBytePtr(fd) + 2, 4);
            expectDataEquals(fd, "2345123456789", "fixed-inline self-overlap");

            // Shrink via CFDataDeleteBytes then expand via CFDataSetLength: new tail MUST be zeroed.
            CFDataDeleteBytes(fd, CFRangeMake(4, 9));
            EXPECTF(CFDataGetLength(fd) == 4, "length after delete expected 4 got %ld",
                    (long)CFDataGetLength(fd));
            CFDataSetLength(fd, 12);
            const uint8_t *p = CFDataGetBytePtr(fd);
            int allZero = 1;
            for (CFIndex i = 4; i < 12; i++) {
                if (p[i] != 0) allZero = 0;
            }
            EXPECT(allZero, "re-expanded tail after CFDataDeleteBytes must be zeroed");
            CFRelease(fd);
        }
    }

    // 2. CFDataFind clamping order, OOB ranges, direction, boundary steps, and needle edge cases.
    {
        CFDataRef h = CFDataCreate(kCFAllocatorDefault, (const uint8_t *)"0123456789", 10);
        CFDataRef nEnd = CFDataCreate(kCFAllocatorDefault, (const uint8_t *)"89", 2);
        CFDataRef nStart = CFDataCreate(kCFAllocatorDefault, (const uint8_t *)"01", 2);
        CFDataRef empty = CFDataCreate(kCFAllocatorDefault, NULL, 0);
        CFDataRef multi = CFDataCreate(kCFAllocatorDefault, (const uint8_t *)"abXXab", 6);
        CFDataRef ab = CFDataCreate(kCFAllocatorDefault, (const uint8_t *)"ab", 2);
        CFDataRef oneB = CFDataCreate(kCFAllocatorDefault, (const uint8_t *)"X", 1);
        CFDataRef repH = CFDataCreate(kCFAllocatorDefault, (const uint8_t *)"baaaab", 6);
        CFDataRef repN = CFDataCreate(kCFAllocatorDefault, (const uint8_t *)"aaa", 3);
        CFDataRef missN = CFDataCreate(kCFAllocatorDefault, (const uint8_t *)"zzz", 3);
        EXPECT(h && nEnd && nStart && empty && multi && ab && oneB && repH && repN && missN,
               "CFDataFind fixture creation failed");

        if (h && nEnd && nStart && empty && multi && ab && oneB && repH && repN && missN) {
            // Anchored backwards with oversized searchRange.length must clamp BEFORE computing location.
            CFRange r = CFDataFind(h, nEnd, CFRangeMake(0, 100), kCFDataSearchAnchored | kCFDataSearchBackwards);
            EXPECTF(r.location == 8 && r.length == 2,
                    "anchored+backwards clamped find expected (8,2) got (%ld,%ld)",
                    (long)r.location, (long)r.length);
            // Negative anchored checks.
            r = CFDataFind(h, nStart, CFRangeMake(0, 100), kCFDataSearchAnchored | kCFDataSearchBackwards);
            EXPECT(r.location == kCFNotFound && r.length == 0, "anchored+backwards miss expected");
            r = CFDataFind(h, nStart, CFRangeMake(0, 100), kCFDataSearchAnchored);
            EXPECT(r.location == 0 && r.length == 2, "anchored forwards clamped find expected (0,2)");
            r = CFDataFind(h, nEnd, CFRangeMake(0, 100), kCFDataSearchAnchored);
            EXPECT(r.location == kCFNotFound && r.length == 0, "anchored forwards miss expected");

            // Out-of-bounds, negative location, negative length.
            r = CFDataFind(h, nEnd, CFRangeMake(50, 10), 0);
            EXPECT(r.location == kCFNotFound && r.length == 0, "OOB location must return kCFNotFound");
            r = CFDataFind(h, nEnd, CFRangeMake(-5, 10), 0);
            EXPECT(r.location == kCFNotFound && r.length == 0, "negative location must return kCFNotFound");
            r = CFDataFind(h, nEnd, CFRangeMake(0, -1), 0);
            EXPECT(r.location == kCFNotFound && r.length == 0, "negative length must return kCFNotFound");

            // Backwards search that must step exactly onto index 0 (guards `< step` vs `<= step`).
            r = CFDataFind(h, nStart, CFRangeMake(0, 10), kCFDataSearchBackwards);
            EXPECTF(r.location == 0 && r.length == 2,
                    "backwards step onto index 0 expected (0,2) got (%ld,%ld)",
                    (long)r.location, (long)r.length);
            // Forwards search reaching the exact end of haystack.
            r = CFDataFind(h, nEnd, CFRangeMake(0, 10), 0);
            EXPECTF(r.location == 8 && r.length == 2,
                    "forwards match at end expected (8,2) got (%ld,%ld)",
                    (long)r.location, (long)r.length);

            // Multi-occurrence: forward returns first (0,2), backward returns last (4,2).
            r = CFDataFind(multi, ab, CFRangeMake(0, 6), 0);
            EXPECT(r.location == 0 && r.length == 2, "multi forward expected (0,2)");
            r = CFDataFind(multi, ab, CFRangeMake(0, 6), kCFDataSearchBackwards);
            EXPECT(r.location == 4 && r.length == 2, "multi backward expected (4,2)");
            // Non-zero searchRange.location.
            r = CFDataFind(multi, ab, CFRangeMake(1, 5), 0);
            EXPECT(r.location == 4 && r.length == 2, "non-zero range forward expected (4,2)");
            r = CFDataFind(multi, oneB, CFRangeMake(0, 6), 0);
            EXPECT(r.location == 2 && r.length == 1, "single-byte forward expected (2,1)");
            r = CFDataFind(multi, oneB, CFRangeMake(0, 6), kCFDataSearchBackwards);
            EXPECT(r.location == 3 && r.length == 1, "single-byte backward expected (3,1)");

            // Repeating-byte needle and needleLength == haystackLength (hit and miss).
            r = CFDataFind(repH, repN, CFRangeMake(0, 6), 0);
            EXPECT(r.location == 1 && r.length == 3, "repeating forward expected (1,3)");
            r = CFDataFind(repH, repN, CFRangeMake(0, 6), kCFDataSearchBackwards);
            EXPECT(r.location == 2 && r.length == 3, "repeating backward expected (2,3)");
            r = CFDataFind(repN, repN, CFRangeMake(0, 3), 0);
            EXPECT(r.location == 0 && r.length == 3, "equal-length hit forward expected (0,3)");
            r = CFDataFind(repN, repN, CFRangeMake(0, 3), kCFDataSearchBackwards);
            EXPECT(r.location == 0 && r.length == 3, "equal-length hit backward expected (0,3)");
            r = CFDataFind(repN, missN, CFRangeMake(0, 3), 0);
            EXPECT(r.location == kCFNotFound && r.length == 0, "equal-length miss forward expected");
            r = CFDataFind(repN, missN, CFRangeMake(0, 3), kCFDataSearchBackwards);
            EXPECT(r.location == kCFNotFound && r.length == 0, "equal-length miss backward expected");

            // Empty needle / empty haystack.
            r = CFDataFind(h, empty, CFRangeMake(0, 10), 0);
            EXPECT(r.location == kCFNotFound && r.length == 0, "empty needle must return kCFNotFound");
            r = CFDataFind(empty, nEnd, CFRangeMake(0, 0), 0);
            EXPECT(r.location == kCFNotFound && r.length == 0, "empty haystack must return kCFNotFound");
        }

        if (h) CFRelease(h);
        if (nEnd) CFRelease(nEnd);
        if (nStart) CFRelease(nStart);
        if (empty) CFRelease(empty);
        if (multi) CFRelease(multi);
        if (ab) CFRelease(ab);
        if (oneB) CFRelease(oneB);
        if (repH) CFRelease(repH);
        if (repN) CFRelease(repN);
        if (missN) CFRelease(missN);
    }

    // 3. __CFDataInit validation, immutable guards, and OOM safety.
    {
        const uint8_t sample[] = "hello world";
        EXPECT(CFDataCreate(kCFAllocatorDefault, sample, -1) == NULL,
               "negative length CFDataCreate must return NULL");
        EXPECT(CFDataCreate(kCFAllocatorDefault, NULL, 5) == NULL,
               "NULL bytes with length > 0 must return NULL");
        EXPECT(CFDataCreateMutable(kCFAllocatorDefault, -1) == NULL,
               "negative capacity CFDataCreateMutable must return NULL");
        EXPECT(CFDataCreateWithBytesNoCopy(kCFAllocatorDefault, NULL, 5, kCFAllocatorNull) == NULL,
               "NoCopy NULL bytes with length > 0 must return NULL");
        EXPECT(CFDataCreateWithBytesNoCopy(kCFAllocatorDefault, sample, -1, kCFAllocatorNull) == NULL,
               "NoCopy negative length must return NULL");
#if __LP64__
        EXPECT(CFDataCreateMutable(kCFAllocatorDefault, (CFIndex)(1ULL << 42)) == NULL,
               "> CFDATA_MAX_SIZE capacity must return NULL");
        EXPECT(CFDataCreate(kCFAllocatorDefault, sample, (CFIndex)(1ULL << 42)) == NULL,
               "> CFDATA_MAX_SIZE length must return NULL");
#endif

        CFDataRef src = CFDataCreate(kCFAllocatorDefault, sample, 11);
        EXPECT(src != NULL, "sample CFDataCreate failed");
        if (src != NULL) {
            // Fixed-capacity mutable copy < source length returns NULL; growable (capacity 0) succeeds.
            EXPECT(CFDataCreateMutableCopy(kCFAllocatorDefault, 4, src) == NULL,
                   "fixed-capacity mutable copy < source length must return NULL");
            CFMutableDataRef growCopy = CFDataCreateMutableCopy(kCFAllocatorDefault, 0, src);
            EXPECT(growCopy != NULL, "growable mutable copy (capacity 0) must succeed");
            if (growCopy != NULL) {
                expectDataEquals(growCopy, "hello world", "growable mutable copy contents");
                CFRelease(growCopy);
            }

            // Calling CFDataSetLength or CFDataReplaceBytes on immutable data must be a no-op.
            CFDataSetLength((CFMutableDataRef)src, 3);
            CFDataReplaceBytes((CFMutableDataRef)src, CFRangeMake(0, 5), (const uint8_t *)"XXXXX", 5);
            expectDataEquals(src, "hello world", "immutable CFData must not be mutated");
            CFRelease(src);
        }

        // OOM in __CFDataInit (object alloc and out-of-line buffer alloc) and CopyDescription.
        FailAllocState st = { 1, 0, 0, 0 };
        CFAllocatorRef failAlloc = createFailingAllocator(&st);
        EXPECT(failAlloc != NULL, "createFailingAllocator failed");
        if (failAlloc != NULL) {
            EXPECT(CFDataCreate(failAlloc, sample, 11) == NULL, "CFDataCreate OOM must return NULL");
            EXPECT(CFDataCreateMutable(failAlloc, 0) == NULL, "CFDataCreateMutable OOM must return NULL");

            // Allow CFData object alloc (1), fail out-of-line backing buffer alloc (2) for growable mutable.
            st.failAllocs = 1;
            st.allowBeforeFail = 1;
            EXPECT(CFDataCreateMutable(failAlloc, 0) == NULL,
                   "CFDataCreateMutable backing-buffer OOM must return NULL without leaking");

            // Allow empty CFData creation (1 alloc), then fail CopyDescription.
            st.failAllocs = 1;
            st.allowBeforeFail = 1;
            CFDataRef emptyOwned = CFDataCreate(failAlloc, NULL, 0);
            EXPECT(emptyOwned != NULL && CFDataGetLength(emptyOwned) == 0,
                   "empty CFData creation failed");
            if (emptyOwned != NULL) {
                CFDataRef empty2 = CFDataCreate(kCFAllocatorDefault, NULL, 0);
                EXPECT(empty2 != NULL && CFEqual(emptyOwned, empty2),
                       "two empty CFDatas must be CFEqual");
                uint8_t buf[4] = { 0xAA, 0xBB, 0xCC, 0xDD };
                CFDataGetBytes(emptyOwned, CFRangeMake(0, 0), buf);
                EXPECT(buf[0] == 0xAA, "0-length CFDataGetBytes must not touch buffer");
                CFStringRef desc = CFCopyDescription(emptyOwned);
                EXPECT(desc != NULL, "CFCopyDescription fallback must return non-NULL");
                if (desc != NULL) CFRelease(desc);
                if (empty2 != NULL) CFRelease(empty2);
                st.failAllocs = 0;
                CFRelease(emptyOwned);
            }
            EXPECTF(st.allocCount == st.freeCount,
                    "custom allocator leak (alloc=%d free=%d)", st.allocCount, st.freeCount);
            CFRelease(failAlloc);
        }
    }

    if (gFailures != 0) {
        fprintf(stderr, "TOTAL FAILURES: %d\n", gFailures);
        return 1;
    }
    printf("ALL PASSED\n");
    return 0;
}
