// SPDX-License-Identifier: GPL-3.0-or-later
#include "mock.h"
#include "annex_helpers.inc"
#include "compact_bitmap.inc"

static CFMutableCharacterSetRef __CFCSetGenericCreate(CFAllocatorRef a, UInt32 flags) {
    (void)a;
    if (g_fail_create_mutable && (flags & __kCFCharSetIsMutable)) return NULL;
    CFMutableCharacterSetRef s = (CFMutableCharacterSetRef)calloc(1, sizeof(struct __CFCharacterSet));
    if (!s) return NULL;
    s->_base._rc = 1;
    s->_base._cfinfo[0] = (uint8_t)flags;
    g_cf_live++;
    return s;
}

static void CFRelease(CFTypeRef c) {
    CFMutableCharacterSetRef s = (CFMutableCharacterSetRef)c;
    if (!s) { fprintf(stderr, "MOCK_ABORT: CFRelease(NULL)\n"); abort(); }
    if (--s->_base._rc > 0) return;
    if (__CFCSetIsBitmap(s) && __CFCSetBitmapBits(s)) CFAllocatorDeallocate(NULL, __CFCSetBitmapBits(s));
    else if (__CFCSetIsCompactBitmap(s) && __CFCSetCompactBitmapBits(s)) CFAllocatorDeallocate(NULL, __CFCSetCompactBitmapBits(s));
    __CFCSetDeallocateAnnexPlane(s);
    g_cf_live--;
    free(s);
}

static CFMutableCharacterSetRef CFCharacterSetCreateMutableCopy(CFAllocatorRef a, CFCharacterSetRef s) {
    (void)s;
    return g_fail_mutable_copy ? NULL : CFCharacterSetCreateMutable(a);
}

static void CFCharacterSetInvert(CFMutableCharacterSetRef s) {
    if (!s) { fprintf(stderr, "MOCK_ABORT: CFCharacterSetInvert(NULL)\n"); abort(); }
    s->_base._cfinfo[0] ^= __kCFCharSetIsInverted;
}

#include "bitmap_and_invert.inc"

static int g_pass = 0, g_fail = 0;
static void check(int cond, const char *name) {
    if (cond) g_pass++;
    else { g_fail++; fprintf(stderr, "FAIL: %s\n", name); }
}

static void fill_dense(uint8_t *p) {
    memset(p, 0, __kCFBitmapSize);
    for (int pg = 0; pg < 256; pg++) p[pg * 32] = (uint8_t)((pg & 0x7F) | 1);
}

static struct __CFCharacterSet make_range(UInt32 first, CFIndex len, Boolean inv) {
    struct __CFCharacterSet s;
    memset(&s, 0, sizeof(s));
    s._base._cfinfo[0] = (uint8_t)(__kCFCharSetClassRange | (inv ? __kCFCharSetIsInverted : 0));
    s._variants._range._firstChar = first;
    s._variants._range._length = len;
    return s;
}

static struct __CFCharacterSet make_str(UniChar *buf, CFIndex len, Boolean inv) {
    struct __CFCharacterSet s;
    memset(&s, 0, sizeof(s));
    s._base._cfinfo[0] = (uint8_t)(__kCFCharSetClassString | (inv ? __kCFCharSetIsInverted : 0));
    s._variants._string._buffer = buf;
    s._variants._string._length = len;
    return s;
}

static Boolean eq_fast(CFCharacterSetRef cf1, CFCharacterSetRef cf2) {
    Boolean isInvertStateIdentical = (__CFCSetIsInverted(cf1) == __CFCSetIsInverted(cf2));
    if ((__CFCSetClassType(cf1) == __CFCSetClassType(cf2)) && !__CFCSetIsCompactBitmap(cf1)) {
        switch (__CFCSetClassType(cf1)) {
#include "equal_cases.inc"
        }
        return __CFCSetIsEqualAnnex(cf1, cf2);
    }
    return false;
}

static void run_oom_sweep(const uint8_t *buf, CFIndex len, const char *label) {
    struct __CFData d = { buf, len };
    for (int k = 0; k <= 10; k++) {
        g_fail_alloc_after = k;
        g_alloc_calls = 0;
        CFCharacterSetRef s = CFCharacterSetCreateWithBitmapRepresentation(NULL, &d);
        if (s) CFRelease(s);
        check(g_alloc_live == 0 && g_cf_live == 0, label);
    }
    g_fail_alloc_after = -1;
}

int main(void) {
    uint8_t *buf = (uint8_t *)calloc(1, __kCFBitmapSize + 2 * (1 + __kCFBitmapSize));
    if (!buf) return 2;

    /* 1. Invalid annex plane bytes rejected + direct helper bounds checks */
    const uint8_t bad_planes[] = { 0, 17, 32, 255 };
    for (int i = 0; i < 4; i++) {
        buf[__kCFBitmapSize] = bad_planes[i];
        struct __CFData d = { buf, __kCFBitmapSize + 1 + __kCFBitmapSize };
        check(CFCharacterSetCreateWithBitmapRepresentation(NULL, &d) == NULL &&
              g_alloc_live == 0 && g_cf_live == 0, "invalid annex plane rejected cleanly");
    }
    CFMutableCharacterSetRef tmp = CFCharacterSetCreateMutable(NULL);
    __CFCSetPutCharacterSetToAnnexPlane(tmp, tmp, -1);
    __CFCSetPutCharacterSetToAnnexPlane(tmp, tmp, 0);
    __CFCSetPutCharacterSetToAnnexPlane(tmp, tmp, 17);
    __CFCSetPutCharacterSetToAnnexPlane(tmp, tmp, 32);
    check(__CFCSetGetAnnexPlaneCharacterSet(tmp, -1) == NULL &&
          __CFCSetGetAnnexPlaneCharacterSet(tmp, 0) == NULL &&
          __CFCSetGetAnnexPlaneCharacterSet(tmp, 17) == NULL &&
          __CFCSetGetAnnexPlaneCharacterSet(tmp, 32) == NULL,
          "Put/GetAnnexPlane reject out-of-range planes directly");
    CFRelease(tmp);

    /* 2. Valid planes 1 and 16 (compact) + NoAlloc bounds checks */
    buf[__kCFBitmapSize] = 1;
    buf[__kCFBitmapSize + 1 + __kCFBitmapSize] = 16;
    struct __CFData d_ok = { buf, __kCFBitmapSize + 2 * (1 + __kCFBitmapSize) };
    CFCharacterSetRef ok = CFCharacterSetCreateWithBitmapRepresentation(NULL, &d_ok);
    check(ok != NULL && __CFCSetIsCompactBitmap(ok), "sparse planes 1 and 16 accepted as compact bitmap");
    check(__CFCSetGetAnnexPlaneCharacterSetNoAlloc(ok, 1) != NULL &&
          __CFCSetGetAnnexPlaneCharacterSetNoAlloc(ok, 16) != NULL &&
          __CFCSetGetAnnexPlaneCharacterSetNoAlloc(ok, 0) == NULL &&
          __CFCSetGetAnnexPlaneCharacterSetNoAlloc(ok, 17) == NULL &&
          __CFCSetGetAnnexPlaneCharacterSetNoAlloc(ok, 32) == NULL &&
          __CFCSetGetAnnexPlaneCharacterSetNoAlloc(ok, -1) == NULL,
          "NoAlloc finds 1,16 and rejects out-of-range planes");
    CFRelease(ok);
    check(g_alloc_live == 0 && g_cf_live == 0, "planes 1 and 16 freed cleanly");

    /* 3. Duplicate annex plane: compact->dense and dense->compact transitions */
    buf[__kCFBitmapSize] = 1;
    buf[__kCFBitmapSize + 1 + __kCFBitmapSize] = 1;
    memset(buf + __kCFBitmapSize + 1, 0, __kCFBitmapSize);
    fill_dense(buf + __kCFBitmapSize + 1 + __kCFBitmapSize + 1);
    CFCharacterSetRef cd = CFCharacterSetCreateWithBitmapRepresentation(NULL, &d_ok);
    CFCharacterSetRef cd1 = cd ? __CFCSetGetAnnexPlaneCharacterSetNoAlloc(cd, 1) : NULL;
    check(cd1 != NULL && __CFCSetIsBitmap(cd1), "duplicate plane compact->dense replaces cleanly");
    if (cd) CFRelease(cd);
    check(g_alloc_live == 0 && g_cf_live == 0, "duplicate compact->dense frees old bitmap");

    fill_dense(buf + __kCFBitmapSize + 1);
    memset(buf + __kCFBitmapSize + 1 + __kCFBitmapSize + 1, 0, __kCFBitmapSize);
    buf[__kCFBitmapSize + 1 + __kCFBitmapSize + 1] = 0x04;
    CFCharacterSetRef dc = CFCharacterSetCreateWithBitmapRepresentation(NULL, &d_ok);
    CFCharacterSetRef dc1 = dc ? __CFCSetGetAnnexPlaneCharacterSetNoAlloc(dc, 1) : NULL;
    check(dc1 != NULL && __CFCSetIsCompactBitmap(dc1), "duplicate plane dense->compact replaces cleanly");
    if (dc) CFRelease(dc);
    check(g_alloc_live == 0 && g_cf_live == 0, "duplicate dense->compact frees old bitmap");

    /* 4. Range and string equality */
    struct __CFCharacterSet r_a3 = make_range('a', 3, false), r_a3b = make_range('a', 3, false);
    struct __CFCharacterSet r_a2 = make_range('a', 2, false), r_a1 = make_range('a', 1, false);
    struct __CFCharacterSet r_a100 = make_range('a', 100, false), r_b3 = make_range('b', 3, false);
    struct __CFCharacterSet r_00 = make_range(0, 0, false), r_a0 = make_range('a', 0, false);
    struct __CFCharacterSet r_00i = make_range(0, 0, true), r_a3i = make_range('a', 3, true);
    check(eq_fast(&r_a3, &r_a3b) && !eq_fast(&r_a3, &r_a2) && !eq_fast(&r_a1, &r_a100) &&
          !eq_fast(&r_a3, &r_b3) && eq_fast(&r_00, &r_00) && eq_fast(&r_a0, &r_00) &&
          !eq_fast(&r_00, &r_00i) && !eq_fast(&r_a3, &r_a3i), "range equality cases");

    UniChar u_a[] = { 'a' }, u_ab[] = { 'a', 'b' }, u_aab[] = { 'a', 'a', 'b' }, u_abb[] = { 'a', 'b', 'b' }, u_e[] = { 0 };
    struct __CFCharacterSet s_a = make_str(u_a, 1, false), s_ab = make_str(u_ab, 2, false);
    struct __CFCharacterSet s_aab = make_str(u_aab, 3, false), s_abb = make_str(u_abb, 3, false);
    struct __CFCharacterSet s_e = make_str(u_e, 0, false), s_ai = make_str(u_a, 1, true), s_abi = make_str(u_ab, 2, true);
    check(eq_fast(&s_ab, &s_ab) && eq_fast(&s_aab, &s_abb) && !eq_fast(&s_a, &s_ab) &&
          !eq_fast(&s_ab, &s_a) && !eq_fast(&s_e, &s_a) && eq_fast(&s_e, &s_e) &&
          !eq_fast(&s_ai, &s_abi), "string equality cases");

    /* 5. OOM sweeps (sparse, dense, duplicate, CreateMutable fail, CreateInvertedSet) */
    g_fail_mutable_copy = 1;
    check(CFCharacterSetCreateInvertedSet(NULL, &r_a3) == NULL, "CreateInvertedSet handles NULL copy");
    g_fail_mutable_copy = 0;

    buf[__kCFBitmapSize] = 1;
    buf[__kCFBitmapSize + 1 + __kCFBitmapSize] = 16;
    memset(buf + __kCFBitmapSize + 1, 0, __kCFBitmapSize);
    memset(buf + __kCFBitmapSize + 1 + __kCFBitmapSize + 1, 0, __kCFBitmapSize);
    run_oom_sweep(buf, d_ok.len, "sparse OOM sweep leak-free");
    fill_dense(buf + __kCFBitmapSize + 1);
    fill_dense(buf + __kCFBitmapSize + 1 + __kCFBitmapSize + 1);
    run_oom_sweep(buf, d_ok.len, "dense OOM sweep leak-free");
    buf[__kCFBitmapSize + 1 + __kCFBitmapSize] = 1;
    run_oom_sweep(buf, d_ok.len, "duplicate-plane OOM sweep leak-free");

    g_fail_create_mutable = 1;
    check(CFCharacterSetCreateWithBitmapRepresentation(NULL, &d_ok) == NULL &&
          g_alloc_live == 0 && g_cf_live == 0, "annex CreateMutable NULL returns NULL leak-free");
    g_fail_create_mutable = 0;

    free(buf);
    printf("PASS=%d FAIL=%d alloc_live=%d cf_live=%d\n", g_pass, g_fail, g_alloc_live, g_cf_live);
    return g_fail ? 1 : 0;
}
