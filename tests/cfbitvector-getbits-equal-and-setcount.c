// Regression tests for CFBitVectorGetBits (aligned & unaligned ranges, exact
// end-of-capacity reads, no buffer overrun), CFEqual trailing-bit masking,
// CFBitVectorSetCount shrink/grow past capacity, and query/creation edge cases.
// Build: clang -framework CoreFoundation tests/cfbitvector-getbits-equal-and-setcount.c -o test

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

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);

    // 1. Exhaustive CFBitVectorGetBits across every bit offset (0..7) and length (1..40 - loc),
    //    checking exact bit-for-bit match against CFBitVectorGetBitAtIndex AND guard canary
    //    so out-of-bounds byte writes fail immediately.
    {
        const uint8_t pattern[5] = { 0xB5, 0x6A, 0xF0, 0x3C, 0x9E }; // 40 bits
        CFBitVectorRef bv = CFBitVectorCreate(kCFAllocatorDefault, pattern, 40);
        EXPECT(bv != NULL, "CFBitVectorCreate must succeed");

        for (CFIndex loc = 0; loc <= 16; loc++) {
            for (CFIndex len = 1; len <= 40 - loc; len++) {
                CFIndex outBytes = (len + 7) / 8;
                uint8_t buf[16];
                memset(buf, 0xA5, sizeof(buf));
                CFBitVectorGetBits(bv, CFRangeMake(loc, len), buf);

                for (CFIndex i = 0; i < len; i++) {
                    CFBit expected = CFBitVectorGetBitAtIndex(bv, loc + i);
                    CFBit got = (buf[i / 8] >> (7 - (i & 7))) & 1;
                    if (got != expected) {
                        EXPECTF(0, "GetBits loc=%ld len=%ld bit=%ld got=%u exp=%u",
                                (long)loc, (long)len, (long)i, (unsigned)got, (unsigned)expected);
                        break;
                    }
                }

                CFIndex rem = len & 7;
                if (rem > 0) {
                    uint8_t trailingMask = (uint8_t)((1u << (8 - rem)) - 1u);
                    if ((buf[outBytes - 1] & trailingMask) != 0) {
                        EXPECTF(0, "GetBits loc=%ld len=%ld non-zero trailing bits 0x%02x",
                                (long)loc, (long)len, (unsigned)(buf[outBytes - 1] & trailingMask));
                    }
                }

                for (CFIndex g = outBytes; g < (CFIndex)sizeof(buf); g++) {
                    if (buf[g] != 0xA5) {
                        EXPECTF(0, "GetBits loc=%ld len=%ld overwrote guard byte %ld (0x%02x)",
                                (long)loc, (long)len, (long)g, (unsigned)buf[g]);
                        break;
                    }
                }
            }
        }

        // Zero-length range and NULL output pointer are safe no-ops.
        uint8_t guard[2] = { 0xA5, 0xA5 };
        CFBitVectorGetBits(bv, CFRangeMake(3, 0), guard);
        EXPECT(guard[0] == 0xA5 && guard[1] == 0xA5, "GetBits with length 0 must not modify buffer");
        CFBitVectorGetBits(bv, CFRangeMake(0, 8), NULL);
        CFRelease(bv);

        // Exact end-of-capacity (64-bit) boundary reads.
        const uint8_t pat64[8] = { 0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE, 0xF1 };
        CFBitVectorRef bv64 = CFBitVectorCreate(kCFAllocatorDefault, pat64, 64);
        uint8_t tail9[3] = { 0xA5, 0xA5, 0xA5 };
        CFBitVectorGetBits(bv64, CFRangeMake(55, 9), tail9);
        // bit 55 is LSB of 0xDE (0), bits 56..63 are 0xF1 -> 0_1111000_1 => {0x78, 0x80}.
        EXPECTF(tail9[0] == 0x78 && tail9[1] == 0x80 && tail9[2] == 0xA5,
                "GetBits(55,9) expected {0x78,0x80,0xA5} got {0x%02x,0x%02x,0x%02x}",
                (unsigned)tail9[0], (unsigned)tail9[1], (unsigned)tail9[2]);

        uint8_t tail1[2] = { 0xA5, 0xA5 };
        CFBitVectorGetBits(bv64, CFRangeMake(63, 1), tail1);
        EXPECTF(tail1[0] == 0x80 && tail1[1] == 0xA5,
                "GetBits(63,1) expected {0x80,0xA5} got {0x%02x,0x%02x}",
                (unsigned)tail1[0], (unsigned)tail1[1]);
        CFRelease(bv64);
    }

    // 2. CFEqual trailing-bit masking & SetCount grow/shrink across capacity boundaries.
    {
        const uint8_t b1[1] = { 0xE0 };
        const uint8_t b2[1] = { 0xFF };
        const uint8_t b3[1] = { 0xC0 };
        CFBitVectorRef v1 = CFBitVectorCreate(kCFAllocatorDefault, b1, 3);
        CFBitVectorRef v2 = CFBitVectorCreate(kCFAllocatorDefault, b2, 3);
        CFBitVectorRef v3 = CFBitVectorCreate(kCFAllocatorDefault, b3, 3);
        EXPECT(CFEqual(v1, v2), "3-bit vectors {0xE0} and {0xFF} must be CFEqual");
        EXPECT(!CFEqual(v1, v3), "3-bit vectors {0xE0} and {0xC0} must not be CFEqual");
        CFRelease(v1);
        CFRelease(v2);
        CFRelease(v3);

        // Grow past 64-bit initial capacity: 0 -> 75 -> 200 -> 67 -> 130.
        CFMutableBitVectorRef mv = CFBitVectorCreateMutable(kCFAllocatorDefault, 0);
        CFBitVectorSetCount(mv, 75);
        EXPECTF(CFBitVectorGetCountOfBit(mv, CFRangeMake(0, 75), 1) == 0,
                "newly grown 75-bit vector must be all zero (got %ld ones)",
                (long)CFBitVectorGetCountOfBit(mv, CFRangeMake(0, 75), 1));
        CFBitVectorSetAllBits(mv, 1);
        CFBitVectorSetCount(mv, 200);
        EXPECTF(CFBitVectorGetCountOfBit(mv, CFRangeMake(0, 75), 1) == 75,
                "first 75 bits must remain 1 after growing to 200 (got %ld)",
                (long)CFBitVectorGetCountOfBit(mv, CFRangeMake(0, 75), 1));
        EXPECTF(CFBitVectorGetCountOfBit(mv, CFRangeMake(75, 125), 1) == 0,
                "bits 75..199 must be 0 after growing to 200 (got %ld ones)",
                (long)CFBitVectorGetCountOfBit(mv, CFRangeMake(75, 125), 1));

        // Shrink from 200 -> 67, compare with fresh 67-bit all-ones vector.
        CFBitVectorSetCount(mv, 67);
        uint8_t ones67[9];
        memset(ones67, 0xFF, sizeof(ones67));
        CFBitVectorRef imm67 = CFBitVectorCreate(kCFAllocatorDefault, ones67, 67);
        EXPECT(CFEqual(mv, imm67), "shrunk 67-bit vector must equal fresh 67-bit all-ones vector");

        // Regrow 67 -> 130: bits 67..129 must be 0.
        CFBitVectorSetCount(mv, 130);
        EXPECTF(CFBitVectorGetCountOfBit(mv, CFRangeMake(0, 130), 1) == 67,
                "regrown 130-bit vector must have exactly 67 ones (got %ld)",
                (long)CFBitVectorGetCountOfBit(mv, CFRangeMake(0, 130), 1));
        EXPECT(CFBitVectorGetBitAtIndex(mv, 66) == 1 && CFBitVectorGetBitAtIndex(mv, 67) == 0 && CFBitVectorGetBitAtIndex(mv, 129) == 0,
               "regrown boundary bits at 66/67/129 mismatch");

        // Shrink to byte-aligned 8 bits and compare with fresh immutable.
        CFBitVectorSetCount(mv, 8);
        const uint8_t allOnes1[1] = { 0xFF };
        CFBitVectorRef imm8 = CFBitVectorCreate(kCFAllocatorDefault, allOnes1, 8);
        EXPECT(CFEqual(mv, imm8), "shrunk 8-bit vector must equal fresh 8-bit vector");

        // Negative count is ignored on mutable vector.
        CFBitVectorSetCount(mv, -5);
        EXPECTF(CFBitVectorGetCount(mv) == 8, "negative SetCount must be ignored (got %ld)",
                (long)CFBitVectorGetCount(mv));

        // SetCount on immutable vector is ignored.
        CFBitVectorSetCount((CFMutableBitVectorRef)imm8, 16);
        EXPECTF(CFBitVectorGetCount(imm8) == 8, "immutable SetCount must be ignored (got %ld)",
                (long)CFBitVectorGetCount(imm8));

        CFRelease(mv);
        CFRelease(imm67);
        CFRelease(imm8);
    }

    // 3. Create / CreateMutableCopy edge cases and First/LastIndexOfBit queries.
    {
        EXPECT(CFBitVectorCreate(kCFAllocatorDefault, NULL, -1) == NULL,
               "CFBitVectorCreate with negative numBits must return NULL");

        CFBitVectorRef zeros10 = CFBitVectorCreate(kCFAllocatorDefault, NULL, 10);
        EXPECT(zeros10 != NULL && CFBitVectorGetCount(zeros10) == 10,
               "CFBitVectorCreate(NULL, NULL, 10) must create 10-bit vector");
        EXPECT(CFBitVectorGetCountOfBit(zeros10, CFRangeMake(0, 10), 1) == 0,
               "CFBitVectorCreate(NULL, NULL, 10) must be all zero");

        const uint8_t b[2] = { 0x24, 0x80 }; // set bits at 2, 5, 8
        CFBitVectorRef bv = CFBitVectorCreate(kCFAllocatorDefault, b, 16);
        CFMutableBitVectorRef mcSmall = CFBitVectorCreateMutableCopy(kCFAllocatorDefault, 4, bv);
        CFMutableBitVectorRef mcLarge = CFBitVectorCreateMutableCopy(kCFAllocatorDefault, 200, bv);
        EXPECT(mcSmall != NULL && CFEqual(mcSmall, bv), "CreateMutableCopy(cap < count) must preserve bits");
        EXPECT(mcLarge != NULL && CFEqual(mcLarge, bv), "CreateMutableCopy(cap > count) must preserve bits");

        CFRange all = CFRangeMake(0, 16);
        CFRange sub = CFRangeMake(3, 10); // bits 3..12 -> set at 5, 8
        CFRange none = CFRangeMake(9, 7); // bits 9..15 -> all 0
        EXPECTF(CFBitVectorGetFirstIndexOfBit(bv, all, 1) == 2,
                "FirstIndex(all, 1) expected 2 got %ld", (long)CFBitVectorGetFirstIndexOfBit(bv, all, 1));
        EXPECTF(CFBitVectorGetLastIndexOfBit(bv, all, 1) == 8,
                "LastIndex(all, 1) expected 8 got %ld", (long)CFBitVectorGetLastIndexOfBit(bv, all, 1));
        EXPECTF(CFBitVectorGetFirstIndexOfBit(bv, sub, 1) == 5,
                "FirstIndex(sub, 1) expected 5 got %ld", (long)CFBitVectorGetFirstIndexOfBit(bv, sub, 1));
        EXPECTF(CFBitVectorGetLastIndexOfBit(bv, sub, 1) == 8,
                "LastIndex(sub, 1) expected 8 got %ld", (long)CFBitVectorGetLastIndexOfBit(bv, sub, 1));
        EXPECT(CFBitVectorGetFirstIndexOfBit(bv, none, 1) == kCFNotFound,
               "FirstIndex(none, 1) must be kCFNotFound");
        EXPECT(CFBitVectorGetLastIndexOfBit(bv, none, 1) == kCFNotFound,
               "LastIndex(none, 1) must be kCFNotFound");
        EXPECT(CFBitVectorGetFirstIndexOfBit(bv, CFRangeMake(0, 0), 1) == kCFNotFound,
               "FirstIndex(empty, 1) must be kCFNotFound");
        EXPECT(CFBitVectorGetLastIndexOfBit(bv, CFRangeMake(0, 0), 1) == kCFNotFound,
               "LastIndex(empty, 1) must be kCFNotFound");
        EXPECT(CFBitVectorGetLastIndexOfBit(bv, CFRangeMake(0, -1), 1) == kCFNotFound,
               "LastIndex(neg len, 1) must be kCFNotFound");
        EXPECTF(CFBitVectorGetFirstIndexOfBit(bv, all, 0) == 0,
                "FirstIndex(all, 0) expected 0 got %ld", (long)CFBitVectorGetFirstIndexOfBit(bv, all, 0));
        EXPECTF(CFBitVectorGetLastIndexOfBit(bv, all, 0) == 15,
                "LastIndex(all, 0) expected 15 got %ld", (long)CFBitVectorGetLastIndexOfBit(bv, all, 0));

        CFRelease(zeros10);
        CFRelease(bv);
        CFRelease(mcSmall);
        CFRelease(mcLarge);
    }

    // 4. Empty bit vectors and description.
    {
        CFBitVectorRef e1 = CFBitVectorCreate(kCFAllocatorDefault, NULL, 0);
        CFMutableBitVectorRef e2 = CFBitVectorCreateMutable(kCFAllocatorDefault, 128);
        EXPECT(CFEqual(e1, e2), "empty bit vectors must be CFEqual");
        CFStringRef desc = CFCopyDescription(e2);
        EXPECT(desc != NULL && CFStringGetLength(desc) > 0, "CFCopyDescription on empty bit vector must succeed");
        if (desc) CFRelease(desc);
        CFRelease(e1);
        CFRelease(e2);

        CFMutableBitVectorRef neg = CFBitVectorCreateMutable(NULL, -1);
        EXPECT(neg != NULL, "a negative capacity is still accepted");
        if (neg) CFRelease(neg);
    }

    if (gFailures != 0) {
        fprintf(stderr, "TOTAL FAILURES: %d\n", gFailures);
        return 1;
    }
    printf("ALL PASSED\n");
    return 0;
}
