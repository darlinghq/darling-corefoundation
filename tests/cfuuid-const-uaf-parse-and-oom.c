// Regression test for CFUUID bugs:
// 1. CFUUIDGetConstantUUIDWithBytes UAF when a non-constant CFUUID with the same bytes
//    was created first and later released, plus idempotency of repeated constant lookups.
// 2. CFUUIDCreateFromString OOB stack read on non-hex strings and bogus zero-padded UUIDs
//    returned for invalid/truncated/malformed inputs.
// 3. CFUUIDCreateString, CFCopyDescription, and CFUUIDGetUUIDBytes OOM and NULL safety.

#include <CoreFoundation/CoreFoundation.h>
#include <pthread.h>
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

typedef struct {
    int uniqueMismatches;
    CFUUIDBytes target;
} RaceCtx;

static void *raceWorker(void *arg) {
    RaceCtx *ctx = (RaceCtx *)arg;
    for (int i = 0; i < 4000; i++) {
        CFUUIDRef a = CFUUIDCreateFromUUIDBytes(kCFAllocatorDefault, ctx->target);
        CFUUIDRef b = CFUUIDCreateFromUUIDBytes(kCFAllocatorDefault, ctx->target);
        if (a == NULL || b == NULL || a != b || !CFEqual(a, b)) {
            __atomic_fetch_add(&ctx->uniqueMismatches, 1, __ATOMIC_RELAXED);
        }
        if (b != NULL) CFRelease(b);
        if (a != NULL) CFRelease(a);
    }
    return NULL;
}

int main(void) {
    // 1. CFUUIDGetConstantUUIDWithBytes must stay immortal even when a non-const CFUUID
    //    with the same bytes was created first and later released.
    {
        CFUUIDRef created = CFUUIDCreateWithBytes(
            kCFAllocatorDefault,
            0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
            0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x01);
        EXPECT(created != NULL, "CFUUIDCreateWithBytes failed");
        if (created != NULL) {
            CFIndex rcBefore = CFGetRetainCount(created);
            CFUUIDRef constant1 = CFUUIDGetConstantUUIDWithBytes(
                kCFAllocatorDefault,
                0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
                0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x01);
            EXPECT(constant1 == created, "constant UUID must unique with existing CFUUID");
            EXPECTF(CFGetRetainCount(constant1) == rcBefore + 1,
                    "first constant lookup on non-const UUID must pin 1 retain (got %ld expected %ld)",
                    (long)CFGetRetainCount(constant1), (long)(rcBefore + 1));

            // Repeated constant lookups must NOT keep bumping retain count.
            CFUUIDRef constant2 = CFUUIDGetConstantUUIDWithBytes(
                kCFAllocatorDefault,
                0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
                0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x01);
            EXPECT(constant2 == constant1, "second constant lookup must return same pointer");
            EXPECTF(CFGetRetainCount(constant1) == rcBefore + 1,
                    "repeated constant lookup must not leak retains (got %ld expected %ld)",
                    (long)CFGetRetainCount(constant1), (long)(rcBefore + 1));

            // Releasing the original created ref must NOT deallocate constant1!
            CFRelease(created);
            EXPECTF(CFGetRetainCount(constant1) == 1,
                    "constant UUID must retain count 1 after creator releases (got %ld)",
                    (long)CFGetRetainCount(constant1));

            // Subsequent constant lookup must still return the exact same pointer (not a reallocated one).
            CFUUIDRef constant3 = CFUUIDGetConstantUUIDWithBytes(
                kCFAllocatorDefault,
                0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
                0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x01);
            EXPECT(constant3 == constant1, "constant UUID must survive creator CFRelease");
            CFStringRef s = CFUUIDCreateString(kCFAllocatorDefault, constant1);
            EXPECT(s != NULL && CFEqual(s, CFSTR("11223344-5566-7788-99AA-BBCCDDEEFF01")),
                   "constant UUID string must match after creator CFRelease");
            if (s != NULL) CFRelease(s);
        }

        // Also test creating constant FIRST, then Create + Release.
        CFUUIDRef cFirst = CFUUIDGetConstantUUIDWithBytes(
            kCFAllocatorDefault,
            0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28,
            0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F, 0x30);
        EXPECT(cFirst != NULL && CFGetRetainCount(cFirst) == 1,
               "fresh constant UUID must start with retain count 1");
        if (cFirst != NULL) {
            CFUUIDRef cAgain = CFUUIDGetConstantUUIDWithBytes(
                kCFAllocatorDefault,
                0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28,
                0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F, 0x30);
            EXPECT(cAgain == cFirst && CFGetRetainCount(cFirst) == 1,
                   "second constant lookup on fresh constant must keep retain count 1");
            CFUUIDRef u = CFUUIDCreateWithBytes(
                kCFAllocatorDefault,
                0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28,
                0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F, 0x30);
            EXPECT(u == cFirst && CFGetRetainCount(cFirst) == 2,
                   "Create on existing constant must bump retain count to 2");
            if (u != NULL) CFRelease(u);
            EXPECTF(CFGetRetainCount(cFirst) == 1,
                    "constant UUID must remain at retain count 1 after Create+Release (got %ld)",
                    (long)CFGetRetainCount(cFirst));
        }
    }

    // 2. CFUUIDCreateFromString: valid canonical/braced/whitespace strings vs invalid strings.
    {
        // Valid canonical uppercase, lowercase, braced, and whitespace-padded strings.
        CFUUIDRef u1 = CFUUIDCreateFromString(kCFAllocatorDefault, CFSTR("01234567-89AB-CDEF-0123-456789ABCDEF"));
        CFUUIDRef u2 = CFUUIDCreateFromString(kCFAllocatorDefault, CFSTR("01234567-89ab-cdef-0123-456789abcdef"));
        CFUUIDRef u3 = CFUUIDCreateFromString(kCFAllocatorDefault, CFSTR("{01234567-89AB-CDEF-0123-456789ABCDEF}"));
        CFUUIDRef u4 = CFUUIDCreateFromString(kCFAllocatorDefault, CFSTR("  01234567-89AB-CDEF-0123-456789ABCDEF\n"));
        EXPECT(u1 != NULL && u2 == u1 && u3 == u1 && u4 == u1,
               "canonical/lowercase/braced/whitespace UUID strings must parse to same CFUUID");
        if (u1 != NULL) {
            CFUUIDBytes got = CFUUIDGetUUIDBytes(u1);
            const uint8_t exp[16] = {
                0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF,
                0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF
            };
            EXPECT(memcmp(&got, exp, 16) == 0, "CFUUIDCreateFromString parsed bytes mismatch");
            CFStringRef s = CFUUIDCreateString(kCFAllocatorDefault, u1);
            EXPECT(s != NULL && CFEqual(s, CFSTR("01234567-89AB-CDEF-0123-456789ABCDEF")),
                   "CFUUIDCreateString round-trip mismatch");
            if (s != NULL) CFRelease(s);
        }
        if (u4) CFRelease(u4);
        if (u3) CFRelease(u3);
        if (u2) CFRelease(u2);
        if (u1) CFRelease(u1);

        // Invalid strings MUST return NULL (not bogus zero-padded UUIDs or OOB stack reads).
        const char *invalidStrs[] = {
            "",
            "----",
            "not-a-uuid",
            "1234",
            "01234567-89AB-CDEF-0123-456789ABCDE",
            "01234567-89AB-CDEF-0123-456789ABCDEF0",
            "01234567_89AB_CDEF_0123_456789ABCDEF",
            "ZZZZZZZZ-ZZZZ-ZZZZ-ZZZZ-ZZZZZZZZZZZZ",
            "01234567-89AB-CDEF-0123-456789ABCDEG",
            "{01234567-89AB-CDEF-0123-456789ABCDEF",
            "01234567-89AB-CDEF-0123-456789ABCDEF}",
            "{ 01234567-89AB-CDEF-0123-456789ABCDEF }",
            "01234567-89AB-CDEF-0123-456789ABCDEF extra",
            // 100 non-hex chars (used to read chars[100] past stack buffer!).
            "----------------------------------------------------------------------------------------------------",
            // > 100 chars: valid UUID padded with spaces beyond 100 chars must return NULL.
            "01234567-89AB-CDEF-0123-456789ABCDEF                                                                      ",
        };
        for (size_t i = 0; i < sizeof(invalidStrs) / sizeof(invalidStrs[0]); i++) {
            CFStringRef s = CFStringCreateWithCString(kCFAllocatorDefault, invalidStrs[i], kCFStringEncodingUTF8);
            EXPECT(s != NULL, "CFStringCreateWithCString failed");
            if (s != NULL) {
                CFUUIDRef bad = CFUUIDCreateFromString(kCFAllocatorDefault, s);
                EXPECTF(bad == NULL, "invalid UUID string '%s' must return NULL", invalidStrs[i]);
                if (bad != NULL) CFRelease(bad);
                CFRelease(s);
            }
        }
        // Non-ASCII lookalikes (fullwidth '0' U+FF10 and Unicode hyphen U+2010) must be rejected.
        {
            UniChar nonAscii[36];
            const char *canon = "01234567-89AB-CDEF-0123-456789ABCDEF";
            for (int j = 0; j < 36; j++) nonAscii[j] = (UniChar)canon[j];
            nonAscii[0] = 0xFF10;
            CFStringRef s1 = CFStringCreateWithCharacters(kCFAllocatorDefault, nonAscii, 36);
            EXPECT(s1 != NULL && CFUUIDCreateFromString(kCFAllocatorDefault, s1) == NULL,
                   "fullwidth digit U+FF10 must be rejected");
            if (s1) CFRelease(s1);

            nonAscii[0] = (UniChar)'0';
            nonAscii[8] = 0x2010;
            CFStringRef s2 = CFStringCreateWithCharacters(kCFAllocatorDefault, nonAscii, 36);
            EXPECT(s2 != NULL && CFUUIDCreateFromString(kCFAllocatorDefault, s2) == NULL,
                   "Unicode hyphen U+2010 must be rejected");
            if (s2) CFRelease(s2);
        }
        EXPECT(CFUUIDCreateFromString(kCFAllocatorDefault, NULL) == NULL,
               "NULL string must return NULL");
    }

    // 4. Concurrent CFRelease vs CFUUIDCreateFromUUIDBytes must never orphan live UUIDs.
    {
        RaceCtx ctx;
        memset(&ctx, 0, sizeof(ctx));
        for (int b = 0; b < 16; b++) ((uint8_t *)&ctx.target)[b] = (uint8_t)(0xD0 + b);
        pthread_t threads[4];
        int created[4] = { 0, 0, 0, 0 };
        for (int t = 0; t < 4; t++) {
            int rc = pthread_create(&threads[t], NULL, raceWorker, &ctx);
            EXPECTF(rc == 0, "pthread_create[%d] failed (%d)", t, rc);
            created[t] = (rc == 0);
        }
        for (int t = 0; t < 4; t++) {
            if (created[t]) pthread_join(threads[t], NULL);
        }
        EXPECTF(ctx.uniqueMismatches == 0,
                "concurrent create/release broke uniquing (%d mismatches)", ctx.uniqueMismatches);
    }

    // 3. OOM and NULL safety in CFUUIDCreateWithBytes, CFUUIDCreateString, CFCopyDescription, CFUUIDGetUUIDBytes.
    {
        EXPECT(CFUUIDCreateString(kCFAllocatorDefault, NULL) == NULL,
               "CFUUIDCreateString(NULL) must return NULL");
        CFUUIDBytes zb = CFUUIDGetUUIDBytes(NULL);
        CFUUIDBytes expZero = {0};
        EXPECT(memcmp(&zb, &expZero, sizeof(zb)) == 0,
               "CFUUIDGetUUIDBytes(NULL) must return all-zero bytes");

        FailAllocState st = { 1, 0, 0, 0 };
        CFAllocatorRef failAlloc = createFailingAllocator(&st);
        EXPECT(failAlloc != NULL, "createFailingAllocator failed");
        if (failAlloc != NULL) {
            // Fresh unique bytes under failing allocator must return NULL.
            CFUUIDRef oomUuid = CFUUIDCreateWithBytes(
                failAlloc,
                0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8,
                0xA9, 0xAA, 0xAB, 0xAC, 0xAD, 0xAE, 0xAF, 0xB0);
            EXPECT(oomUuid == NULL, "CFUUIDCreateWithBytes OOM must return NULL");

            // Allow 1 allocation for CFUUID itself, then fail CFUUIDCreateString & CFCopyDescription.
            st.failAllocs = 1;
            st.allowBeforeFail = 1;
            CFUUIDRef owned = CFUUIDCreateWithBytes(
                failAlloc,
                0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8,
                0xB9, 0xBA, 0xBB, 0xBC, 0xBD, 0xBE, 0xBF, 0xC0);
            EXPECT(owned != NULL, "single-alloc CFUUIDCreateWithBytes failed");
            if (owned != NULL) {
                EXPECT(CFUUIDCreateString(failAlloc, owned) == NULL,
                       "CFUUIDCreateString OOM must return NULL without crashing");
                // CFCopyDescription calls __CFUUIDCopyDescription which uses CFGetAllocator(owned) (failAlloc);
                // returning NULL triggers CFRuntime's fallback description without CFRelease(NULL).
                CFStringRef desc = CFCopyDescription(owned);
                EXPECT(desc != NULL, "CFCopyDescription fallback must return non-NULL");
                if (desc != NULL) CFRelease(desc);
                st.failAllocs = 0;
                CFRelease(owned);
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
