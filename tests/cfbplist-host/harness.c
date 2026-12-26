#include "mock.h"
#include <time.h>

extern CFIndex __CFBinaryPlistWrite(CFPropertyListRef plist, CFTypeRef stream, uint64_t estimate, CFOptionFlags options, CFErrorRef *error);
extern bool __CFTryParseBinaryPlist(CFAllocatorRef allocator, CFDataRef data, CFOptionFlags option, CFPropertyListRef *plist, CFStringRef *errorString);
extern bool __CFBinaryPlistGetTopLevelInfo(const uint8_t *databytes, uint64_t datalen, uint8_t *marker, uint64_t *offset, CFBinaryPlistTrailer *trailer);
extern bool __CFBinaryPlistCreateObject(const uint8_t *databytes, uint64_t datalen, uint64_t startOffset, const CFBinaryPlistTrailer *trailer, CFAllocatorRef allocator, CFOptionFlags mutabilityOption, CFMutableDictionaryRef objects, CFPropertyListRef *plist);
extern bool __CFBinaryPlistCreateObjectFiltered(const uint8_t *databytes, uint64_t datalen, uint64_t startOffset, const CFBinaryPlistTrailer *trailer, CFAllocatorRef allocator, CFOptionFlags mutabilityOption, CFMutableDictionaryRef objects, CFMutableSetRef set, CFIndex curDepth, CFSetRef keyPaths, CFPropertyListRef *plist);

int g_pass, g_fail;
#define CHECK(cond, msg) do { \
    if (cond) g_pass++; \
    else { g_fail++; fprintf(stderr, "FAIL: %s (line %d)\n", msg, __LINE__); } \
} while (0)

static CFDataRef encode_plist(CFPropertyListRef pl) {
    CFMutableDataRef d = CFDataCreateMutable(0, 0);
    CFErrorRef err = NULL;
    CFIndex n = __CFBinaryPlistWrite(pl, d, 0, 0, &err);
    assert(n > 0 && !err);
    return d;
}

static CFPropertyListRef make_all_types_plist(void) {
    CFMutableDictionaryRef d = CFDictionaryCreateMutable(0, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFStringRef s_ascii = CFStringCreateWithBytes(0, (const UInt8 *)"hello world", 11, kCFStringEncodingASCII, false);
    UniChar u_short[4] = { 0x00E9, 0x03B1, 0x4E2D, 0x0021 };
    CFStringRef s_u16 = CFStringCreateWithCharacters(0, u_short, 4);
    UniChar u_long[300];
    for (int i = 0; i < 300; i++) u_long[i] = (UniChar)(0x00C0 + (i % 64));
    CFStringRef s_u16_long = CFStringCreateWithCharacters(0, u_long, 300);
    int64_t iv = -1234567890123LL;
    CFNumberRef n_i = CFNumberCreate(0, kCFNumberSInt64Type, &iv);
    float fv = 3.25f;
    CFNumberRef n_f = CFNumberCreate(0, kCFNumberFloat32Type, &fv);
    double dv = 6.283185307179586;
    CFNumberRef n_d = CFNumberCreate(0, kCFNumberFloat64Type, &dv);
    CFDateRef dt = CFDateCreate(0, 750000000.5);
    uint8_t raw[5] = { 1, 2, 3, 4, 5 };
    CFDataRef dat = CFDataCreate(0, raw, 5);
    CFMutableArrayRef arr = CFArrayCreateMutable(0, 0, &kCFTypeArrayCallBacks);
    CFArrayAppendValue(arr, s_ascii);
    CFArrayAppendValue(arr, s_u16);
    CFArrayAppendValue(arr, n_i);
    CFArrayAppendValue(arr, kCFBooleanTrue);
    CFArrayAppendValue(arr, kCFBooleanFalse);
    CFDictionarySetValue(d, CFSTR("ascii"), s_ascii);
    CFDictionarySetValue(d, CFSTR("u16_short"), s_u16);
    CFDictionarySetValue(d, CFSTR("u16_long"), s_u16_long);
    CFDictionarySetValue(d, CFSTR("int"), n_i);
    CFDictionarySetValue(d, CFSTR("float"), n_f);
    CFDictionarySetValue(d, CFSTR("double"), n_d);
    CFDictionarySetValue(d, CFSTR("date"), dt);
    CFDictionarySetValue(d, CFSTR("data"), dat);
    CFDictionarySetValue(d, CFSTR("boolT"), kCFBooleanTrue);
    CFDictionarySetValue(d, CFSTR("boolF"), kCFBooleanFalse);
    CFDictionarySetValue(d, CFSTR("arr"), arr);
    CFRelease(s_ascii); CFRelease(s_u16); CFRelease(s_u16_long);
    CFRelease(n_i); CFRelease(n_f); CFRelease(n_d);
    CFRelease(dt); CFRelease(dat); CFRelease(arr);
    return d;
}

CFDataRef make_plugin_plist_data(int ndicts, int nkeys) {
    CFMutableArrayRef arr = CFArrayCreateMutable(0, 0, &kCFTypeArrayCallBacks);
    CFStringRef keys[16];
    char buf[32];
    for (int k = 0; k < nkeys; k++) {
        snprintf(buf, sizeof(buf), "com.example.key_%d", k);
        keys[k] = CFStringCreateWithBytes(0, (const UInt8 *)buf, (CFIndex)strlen(buf), kCFStringEncodingASCII, false);
    }
    for (int i = 0; i < ndicts; i++) {
        CFMutableDictionaryRef d = CFDictionaryCreateMutable(0, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        for (int k = 0; k < nkeys; k++) {
            snprintf(buf, sizeof(buf), "val_%d_%d", i % 17, k);
            CFStringRef v = CFStringCreateWithBytes(0, (const UInt8 *)buf, (CFIndex)strlen(buf), kCFStringEncodingASCII, false);
            CFDictionarySetValue(d, keys[k], v);
            CFRelease(v);
        }
        CFArrayAppendValue(arr, d);
        CFRelease(d);
    }
    for (int k = 0; k < nkeys; k++) CFRelease(keys[k]);
    CFDataRef data = encode_plist(arr);
    CFRelease(arr);
    return data;
}

CFDataRef make_utf16_plist_data(int nstrings) {
    CFMutableArrayRef arr = CFArrayCreateMutable(0, 0, &kCFTypeArrayCallBacks);
    UniChar u[24];
    for (int i = 0; i < nstrings; i++) {
        for (int j = 0; j < 24; j++) u[j] = (UniChar)(0x00C0 + ((i + j) % 64));
        CFStringRef s = CFStringCreateWithCharacters(0, u, 24);
        CFArrayAppendValue(arr, s);
        CFRelease(s);
    }
    CFDataRef data = encode_plist(arr);
    CFRelease(arr);
    return data;
}

static CFDataRef build_raw_bplist(const uint8_t *objs, size_t objs_len, const uint64_t *offs, uint64_t nobj, uint64_t top) {
    CFMutableDataRef d = CFDataCreateMutable(0, 0);
    CFDataAppendBytes(d, (const UInt8 *)"bplist00", 8);
    CFDataAppendBytes(d, objs, (CFIndex)objs_len);
    uint64_t off_tbl = 8 + objs_len;
    for (uint64_t i = 0; i < nobj; i++) {
        uint8_t b[2] = { (uint8_t)(offs[i] >> 8), (uint8_t)(offs[i] & 0xff) };
        CFDataAppendBytes(d, b, 2);
    }
    uint8_t tr[32];
    memset(tr, 0, sizeof(tr));
    tr[6] = 2; tr[7] = 1;
    uint64_t no = CFSwapInt64HostToBig(nobj), tp = CFSwapInt64HostToBig(top), ot = CFSwapInt64HostToBig(off_tbl);
    memcpy(tr + 8, &no, 8);
    memcpy(tr + 16, &tp, 8);
    memcpy(tr + 24, &ot, 8);
    CFDataAppendBytes(d, tr, 32);
    return d;
}

/* Deep chain of 18 single-element arrays ending in a cycle back to array 17. */
static CFDataRef make_deep_cycle_data(void) {
    uint8_t objs[36];
    uint64_t offs[18];
    for (int i = 0; i < 18; i++) {
        offs[i] = 8 + (uint64_t)(i * 2);
        objs[i * 2] = 0xA1;
        objs[i * 2 + 1] = (uint8_t)((i < 17) ? (i + 1) : 17);
    }
    return build_raw_bplist(objs, 36, offs, 18, 0);
}

/* Deep chain of 18 single-element dictionaries ending in a cycle back to dict 17. */
static CFDataRef make_deep_cycle_dict_data(void) {
    uint8_t objs[54 + 2];
    uint64_t offs[19];
    offs[18] = 8;
    objs[0] = 0x51; objs[1] = 'k';
    for (int i = 0; i < 18; i++) {
        offs[i] = 10 + (uint64_t)(i * 3);
        objs[2 + i * 3] = 0xD1;
        objs[2 + i * 3 + 1] = 18;
        objs[2 + i * 3 + 2] = (uint8_t)((i < 17) ? (i + 1) : 17);
    }
    return build_raw_bplist(objs, sizeof(objs), offs, 19, 0);
}

/* Two distinct refs (1 and 2) aliasing the same array offset (3). */
static CFDataRef make_alias_data(void) {
    uint8_t objs[9] = { 0xA2, 0x01, 0x02, 0xA1, 0x03, 0x53, 'a', 'b', 'c' };
    uint64_t offs[4] = { 8, 11, 11, 13 };
    return build_raw_bplist(objs, 9, offs, 4, 0);
}

/* Dictionary with duplicate keys "k" and "k" referencing values 1 and 2. */
static CFDataRef make_dup_key_dict_data(void) {
    uint8_t objs[13] = { 0xD2, 0x01, 0x01, 0x02, 0x03, 0x51, 'k', 0x52, 'v', '1', 0x52, 'v', '2' };
    uint64_t offs[4] = { 8, 13, 15, 18 };
    return build_raw_bplist(objs, 13, offs, 4, 0);
}

void run_tests(int check_perf) {
    long base_cf = g_cf_live, base_al = g_alloc_live, base_ca = g_cfalloc_live;

    /* 1. Round-trip across all 3 mutability options. */
    CFPropertyListRef src = make_all_types_plist();
    CFDataRef data = encode_plist(src);
    CFOptionFlags opts[3] = { kCFPropertyListImmutable, kCFPropertyListMutableContainers, kCFPropertyListMutableContainersAndLeaves };
    for (int i = 0; i < 3; i++) {
        CFPropertyListRef out = NULL;
        CFStringRef err = NULL;
        mock_reset_stats();
        bool ok = __CFTryParseBinaryPlist(0, data, opts[i], &out, &err);
        CHECK(ok && out && !err, "roundtrip parse succeeds");
        CHECK(CFEqual(src, out), "roundtrip equals source");
        if (check_perf && i == 0) {
            CHECK(g_dict_creates == 1, "small immut uses 0 dict creates for offsetCache");
            CHECK(g_rehashes == 0, "small immut has 0 rehashes");
            CHECK(g_array_grows == 0, "small immut has 0 array grows");
        }
        if (opts[i] != kCFPropertyListImmutable) {
            CFMutableArrayRef a = (CFMutableArrayRef)CFDictionaryGetValue((CFDictionaryRef)out, CFSTR("arr"));
            CFArrayAppendValue(a, CFSTR("extra"));
            CHECK(CFArrayGetCount(a) == 6, "mutable array supports growth");
        }
        CFRelease(out);
    }
    CFRelease(data);
    CFRelease(src);

    /* 2. Large (>128 objects) plugin plist + mutable presize check. */
    CFDataRef pdata = make_plugin_plist_data(120, 10);
    {
        CFPropertyListRef out = NULL;
        mock_reset_stats();
        bool ok = __CFTryParseBinaryPlist(0, pdata, kCFPropertyListImmutable, &out, NULL);
        CHECK(ok && out && CFArrayGetCount((CFArrayRef)out) == 120, "large immut parse ok");
        if (check_perf) CHECK(g_dict_creates == 120, "large immut creates 0 objects cache dicts");
        CFRelease(out);
    }
    {
        CFPropertyListRef out = NULL;
        mock_reset_stats();
        bool ok = __CFTryParseBinaryPlist(0, pdata, kCFPropertyListMutableContainers, &out, NULL);
        CHECK(ok && out && CFArrayGetCount((CFArrayRef)out) == 120, "large mutable parse ok");
        if (check_perf) {
            CHECK(g_dict_creates == 120, "large mutable creates 0 objects cache dicts");
            CHECK(g_rehashes == 0, "large mutable has 0 rehashes");
            CHECK(g_array_grows == 0, "large mutable has 0 array grows");
        }
        CFRelease(out);
    }
    CFRelease(pdata);

    /* 3. UTF-16 short strings avoid heap buffer allocation. */
    CFDataRef udata = make_utf16_plist_data(30);
    {
        CFPropertyListRef out = NULL;
        mock_reset_stats();
        bool ok = __CFTryParseBinaryPlist(0, udata, kCFPropertyListImmutable, &out, NULL);
        CHECK(ok && out && CFArrayGetCount((CFArrayRef)out) == 30, "utf16 parse ok");
        if (check_perf) CHECK(g_cfalloc_calls == 0, "short utf16 uses stack buffer (0 cfalloc)");
        CFRelease(out);
    }
    CFRelease(udata);

    /* 3b. UTF-16 exact boundaries (0, 256 stack, 257 heap). */
    {
        UniChar b257[257];
        for (int i = 0; i < 257; i++) b257[i] = (UniChar)(0x00C0 + (i % 64));
        CFIndex lens[3] = { 0, 256, 257 };
        for (int t = 0; t < 3; t++) {
            CFStringRef s = CFStringCreateWithCharacters(0, b257, lens[t]);
            CFDataRef sd = encode_plist(s);
            CFPropertyListRef out = NULL;
            mock_reset_stats();
            CHECK(__CFTryParseBinaryPlist(0, sd, kCFPropertyListImmutable, &out, NULL) && out && CFEqual(s, out), "utf16 boundary roundtrip ok");
            if (check_perf && lens[t] <= 256) CHECK(g_cfalloc_calls == 0, "utf16 <=256 uses stack buffer");
            if (check_perf && lens[t] == 257) CHECK(g_cfalloc_calls == 1, "utf16 257 uses heap buffer");
            CFRelease(out); CFRelease(sd); CFRelease(s);
        }
    }

    /* 4. Two distinct refs aliasing same array offset (exact pointer dedup) + dup-key dict. */
    CFDataRef adata = make_alias_data();
    {
        CFPropertyListRef out = NULL;
        mock_reset_stats();
        CHECK(__CFTryParseBinaryPlist(0, adata, kCFPropertyListImmutable, &out, NULL) && out, "alias parse ok");
        if (out) {
            CHECK(CFArrayGetValueAtIndex((CFArrayRef)out, 0) == CFArrayGetValueAtIndex((CFArrayRef)out, 1), "alias refs share single object");
            CFRelease(out);
        }
    }
    CFRelease(adata);

    CFDataRef ddata = make_dup_key_dict_data();
    {
        CFPropertyListRef out = NULL;
        CHECK(__CFTryParseBinaryPlist(0, ddata, kCFPropertyListImmutable, &out, NULL) && out, "dup-key dict parse ok");
        if (out) {
            CFStringRef v2 = CFStringCreateWithBytes(0, (const UInt8 *)"v2", 2, kCFStringEncodingASCII, false);
            CHECK(CFEqual(CFDictionaryGetValue((CFDictionaryRef)out, CFSTR("k")), v2), "dup-key keeps last value");
            CFRelease(v2); CFRelease(out);
        }
    }
    CFRelease(ddata);

    /* 5. Deep cycles (>15 depth) in array and dict reject cleanly with 0 leaks. */
    CFDataRef cdata = make_deep_cycle_data();
    {
        long before_cf = g_cf_live;
        CFPropertyListRef out = NULL;
        CFStringRef err = NULL;
        bool ok = __CFTryParseBinaryPlist(0, cdata, kCFPropertyListImmutable, &out, &err);
        CHECK(!ok && !out, "deep array cycle rejected");
        if (err) CFRelease(err);
        if (check_perf) CHECK(g_cf_live == before_cf, "deep array cycle frees madeSet (0 CF leak)");
    }
    CFRelease(cdata);
    CFDataRef dcdata = make_deep_cycle_dict_data();
    {
        long before_cf = g_cf_live;
        CFPropertyListRef out = NULL;
        CFStringRef err = NULL;
        bool ok = __CFTryParseBinaryPlist(0, dcdata, kCFPropertyListImmutable, &out, &err);
        CHECK(!ok && !out, "deep dict cycle rejected");
        if (err) CFRelease(err);
        if (check_perf) CHECK(g_cf_live == before_cf, "deep dict cycle frees madeSet (0 CF leak)");
    }
    CFRelease(dcdata);

    /* 6. External __CFBinaryPlistCreateObject / Filtered with CFMutableDictionaryRef objects. */
    CFDataRef edata = make_alias_data();
    {
        uint8_t m = 0; uint64_t off = 0; CFBinaryPlistTrailer tr;
        CHECK(__CFBinaryPlistGetTopLevelInfo(CFDataGetBytePtr(edata), (uint64_t)CFDataGetLength(edata), &m, &off, &tr), "top level info ok");
        CFMutableDictionaryRef objects = CFDictionaryCreateMutable(0, 0, NULL, &kCFTypeDictionaryValueCallBacks);
        CFPropertyListRef out = NULL;
        CHECK(__CFBinaryPlistCreateObject(CFDataGetBytePtr(edata), (uint64_t)CFDataGetLength(edata), off, &tr, 0, kCFPropertyListImmutable, objects, &out), "external CreateObject ok");
        CHECK(CFDictionaryGetCount(objects) > 0, "external objects cache populated");
        CFRelease(out);
        CFRelease(objects);
    }
    CFRelease(edata);

    /* 7. OOM guards (only enforced on fixed build). */
    if (check_perf) {
        CFDataRef odata = make_plugin_plist_data(4, 3);
        mock_reset_stats(); mock_reset_oom(); g_oom_array_at = 0;
        CFPropertyListRef out = NULL; CFStringRef err = NULL;
        CHECK(!__CFTryParseBinaryPlist(0, odata, kCFPropertyListMutableContainers, &out, &err) && !out, "mutable array OOM fails cleanly");
        if (err) CFRelease(err);
        mock_reset_stats(); mock_reset_oom(); g_oom_dict_at = 0;
        out = NULL; err = NULL;
        CHECK(!__CFTryParseBinaryPlist(0, odata, kCFPropertyListMutableContainers, &out, &err) && !out, "mutable dict OOM fails cleanly");
        if (err) CFRelease(err);
        mock_reset_oom(); CFRelease(odata);

        uint8_t sobjs[7] = { 0xC2, 0x01, 0x02, 0x51, 'a', 0x51, 'b' };
        uint64_t soffs[3] = { 8, 11, 13 };
        CFDataRef sdata = build_raw_bplist(sobjs, 7, soffs, 3, 0);
        mock_reset_stats(); mock_reset_oom(); g_oom_set_at = 0;
        out = NULL; err = NULL;
        CHECK(!__CFTryParseBinaryPlist(0, sdata, kCFPropertyListMutableContainers, &out, &err) && !out, "mutable set OOM fails cleanly");
        if (err) CFRelease(err);
        mock_reset_oom(); CFRelease(sdata);

        CFDataRef lodata = make_plugin_plist_data(40, 6);
        mock_reset_stats(); mock_reset_oom(); g_oom_calloc_at = 0;
        out = NULL; err = NULL;
        CHECK(!__CFTryParseBinaryPlist(0, lodata, kCFPropertyListImmutable, &out, &err) && !out, "offsetCache calloc OOM fails cleanly");
        if (err) CFRelease(err);
        mock_reset_oom(); CFRelease(lodata);

        /* Heap UTF-16 writer OOM (>1024 chars exercises bytes != buffer cleanup).
         * cfalloc #0 = offsets, #1 = write buffer, #2 = ASCII probe (>1024), #3 = UTF-16 chars. */
        UniChar big[1100];
        for (int i = 0; i < 1100; i++) big[i] = (UniChar)(0x00C0 + (i % 64));
        CFStringRef bstr = CFStringCreateWithCharacters(0, big, 1100);
        CFMutableDataRef md = CFDataCreateMutable(0, 0);
        mock_reset_stats(); mock_reset_oom(); g_oom_cfalloc_at = 3;
        CFErrorRef werr = NULL;
        CFIndex wn = __CFBinaryPlistWrite(bstr, md, 0, 0, &werr);
        CHECK(wn == 0 && werr != NULL, "writer >1024 utf16 OOM returns error");
        if (werr) CFRelease(werr);
        mock_reset_oom(); CFRelease(md); CFRelease(bstr);

        /* Reader UTF-16 OOM (>256 chars) fails cleanly. */
        CFStringRef rstr = CFStringCreateWithCharacters(0, big, 257);
        CFDataRef rd = encode_plist(rstr);
        mock_reset_stats(); mock_reset_oom(); g_oom_cfalloc_at = 0;
        out = NULL; err = NULL;
        CHECK(!__CFTryParseBinaryPlist(0, rd, kCFPropertyListImmutable, &out, &err) && !out, "reader utf16 OOM fails cleanly");
        if (err) CFRelease(err);
        mock_reset_oom(); CFRelease(rd); CFRelease(rstr);
    }

    CHECK(g_alloc_live == base_al, "zero malloc/calloc leak");
    CHECK(g_cfalloc_live == base_ca, "zero CFAllocator leak");
    CHECK(g_cf_live == base_cf, "zero CF object leak");
}

