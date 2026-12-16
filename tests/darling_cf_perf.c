/*
 * Correctness tests and microbenchmarks for CoreFoundation hot paths.
 */

#include <CoreFoundation/CoreFoundation.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int g_failures = 0;

#define CHECK(cond, fmt, ...) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL (%s:%d): " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__); \
		g_failures++; \
	} \
} while (0)

static double now_ms(void) {
	struct timespec ts = { 0, 0 };
	if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
		CHECK(0, "clock_gettime failed");
		return 0.0;
	}
	return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

static void test_cfstring(void) {
	CFStringRef s1 = CFStringCreateWithCString(kCFAllocatorDefault, "XcodePerfBenchmarkString", kCFStringEncodingUTF8);
	CFStringRef s2 = CFStringCreateWithCString(kCFAllocatorDefault, "XcodePerfBenchmarkString", kCFStringEncodingUTF8);
	const UniChar utf16[] = { 0x0041, 0x03B1, 0x2603, 0x0042 };
	CFStringRef u1 = CFStringCreateWithCharacters(kCFAllocatorDefault, utf16, 4);
	CFStringRef u2 = CFStringCreateWithCharacters(kCFAllocatorDefault, utf16, 4);
	CHECK(s1 && s2 && u1 && u2, "CFString creation failed");
	if (!s1 || !s2 || !u1 || !u2) goto cleanup;

	CHECK(CFEqual(s1, s2), "ASCII CFString CFEqual false");
	CHECK(CFHash(s1) == CFHash(s2), "ASCII CFString CFHash mismatch");
	CHECK(CFEqual(u1, u2), "UTF16 CFString CFEqual false");
	CHECK(CFHash(u1) == CFHash(u2), "UTF16 CFString CFHash mismatch");
	CHECK(!CFEqual(s1, u1), "Distinct CFStrings compared equal");
	CHECK(CFStringCompare(s1, s2, 0) == kCFCompareEqualTo, "CFStringCompare mismatch");
	CHECK(CFStringGetLength(u1) == 4 && CFStringGetCharacterAtIndex(u1, 2) == 0x2603, "UTF16 charAt mismatch");

	CFRange found = CFStringFind(s1, CFSTR("Benchmark"), 0);
	CHECK(found.location == 9 && found.length == 9, "CFStringFind loc=%ld len=%ld", found.location, found.length);

	CFStringRef sub = CFStringCreateWithSubstring(kCFAllocatorDefault, s1, CFRangeMake(5, 4));
	CHECK(sub && CFEqual(sub, CFSTR("Perf")), "CFStringCreateWithSubstring failed");
	if (sub) CFRelease(sub);

	CFMutableStringRef mut = CFStringCreateMutableCopy(kCFAllocatorDefault, 0, s1);
	CHECK(mut != NULL, "CFStringCreateMutableCopy NULL");
	if (mut) {
		CFStringAppend(mut, CFSTR("-Suffix"));
		char buf[64] = { 0 };
		Boolean ok = CFStringGetCString(mut, buf, sizeof(buf), kCFStringEncodingUTF8);
		CHECK(ok && strcmp(buf, "XcodePerfBenchmarkString-Suffix") == 0, "mut string='%s'", buf);
		CFRelease(mut);
	}
cleanup:
	if (s1) CFRelease(s1);
	if (s2) CFRelease(s2);
	if (u1) CFRelease(u1);
	if (u2) CFRelease(u2);
}

static void test_cfcollections(void) {
	enum { N = 2000 };
	CFMutableDictionaryRef dict = CFDictionaryCreateMutable(
		kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFMutableSetRef set = CFSetCreateMutable(kCFAllocatorDefault, 0, &kCFTypeSetCallBacks);
	CFMutableArrayRef arr = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
	CHECK(dict && set && arr, "collection creation failed");
	if (!dict || !set || !arr) goto cleanup;

	for (int i = 0; i < N; i++) {
		char kbuf[32];
		snprintf(kbuf, sizeof(kbuf), "key-%04d", i);
		CFStringRef k = CFStringCreateWithCString(kCFAllocatorDefault, kbuf, kCFStringEncodingASCII);
		int64_t val = (int64_t)i * 7 + 3;
		CFNumberRef v = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt64Type, &val);
		if (k && v) {
			CFDictionarySetValue(dict, k, v);
			CFSetAddValue(set, k);
			CFArrayAppendValue(arr, v);
		}
		if (k) CFRelease(k);
		if (v) CFRelease(v);
	}
	CHECK(CFDictionaryGetCount(dict) == N, "dict count=%ld", CFDictionaryGetCount(dict));
	CHECK(CFSetGetCount(set) == N, "set count=%ld", CFSetGetCount(set));
	CHECK(CFArrayGetCount(arr) == N, "array count=%ld", CFArrayGetCount(arr));

	for (int i = 0; i < N; i += 2) {
		char kbuf[32];
		snprintf(kbuf, sizeof(kbuf), "key-%04d", i);
		CFStringRef k = CFStringCreateWithCString(kCFAllocatorDefault, kbuf, kCFStringEncodingASCII);
		if (k) {
			CFDictionaryRemoveValue(dict, k);
			CFSetRemoveValue(set, k);
			CFRelease(k);
		}
	}
	CHECK(CFDictionaryGetCount(dict) == N / 2, "post-remove dict count=%ld", CFDictionaryGetCount(dict));
	CHECK(CFSetGetCount(set) == N / 2, "post-remove set count=%ld", CFSetGetCount(set));

	CFStringRef probe = CFStringCreateWithCString(kCFAllocatorDefault, "key-0123", kCFStringEncodingASCII);
	if (probe) {
		CFNumberRef got = (CFNumberRef)CFDictionaryGetValue(dict, probe);
		int64_t num = -1;
		CHECK(got && CFNumberGetValue(got, kCFNumberSInt64Type, &num) && num == 123 * 7 + 3,
			"dict lookup mismatch num=%lld", (long long)num);
		CHECK(CFSetContainsValue(set, probe), "set missing odd key");
		CFRelease(probe);
	}
	if (CFArrayGetCount(arr) == N) {
		CHECK(CFArrayGetValueAtIndex(arr, N - 1) != NULL, "array tail missing");
	}
cleanup:
	if (dict) CFRelease(dict);
	if (set) CFRelease(set);
	if (arr) CFRelease(arr);
}

static CFPropertyListRef build_sample_plist(void) {
	CFMutableDictionaryRef root = CFDictionaryCreateMutable(
		kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFMutableArrayRef list = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
	const uint8_t bytes[] = { 0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02 };
	CFDataRef data = CFDataCreate(kCFAllocatorDefault, bytes, sizeof(bytes));
	double dval = 42.25;
	CFNumberRef dnum = CFNumberCreate(kCFAllocatorDefault, kCFNumberDoubleType, &dval);
	if (!root || !list || !data || !dnum) {
		if (root) CFRelease(root);
		if (list) CFRelease(list);
		if (data) CFRelease(data);
		if (dnum) CFRelease(dnum);
		return NULL;
	}
	for (int i = 0; i < 8; i++) {
		CFStringRef item = CFStringCreateWithFormat(kCFAllocatorDefault, NULL, CFSTR("entry-%d"), i);
		if (item) { CFArrayAppendValue(list, item); CFRelease(item); }
	}
	CFDictionarySetValue(root, CFSTR("CFBundleIdentifier"), CFSTR("org.darling.cfperf"));
	CFDictionarySetValue(root, CFSTR("Enabled"), kCFBooleanTrue);
	CFDictionarySetValue(root, CFSTR("Items"), list);
	CFDictionarySetValue(root, CFSTR("Payload"), data);
	CFDictionarySetValue(root, CFSTR("Weight"), dnum);
	CFRelease(list);
	CFRelease(data);
	CFRelease(dnum);
	return root;
}

static void test_plist_roundtrip(void) {
	CFPropertyListRef plist = build_sample_plist();
	CHECK(plist != NULL, "build_sample_plist failed");
	if (!plist) return;
	static const CFPropertyListFormat fmts[2] = { kCFPropertyListXMLFormat_v1_0, kCFPropertyListBinaryFormat_v1_0 };
	for (int i = 0; i < 2; i++) {
		CFErrorRef err = NULL;
		CFDataRef encoded = CFPropertyListCreateData(kCFAllocatorDefault, plist, fmts[i], 0, &err);
		CHECK(encoded != NULL && err == NULL, "plist encode fmt=%d failed", (int)fmts[i]);
		if (err) { CFRelease(err); err = NULL; }
		if (encoded) {
			CFPropertyListRef decoded = CFPropertyListCreateWithData(
				kCFAllocatorDefault, encoded, kCFPropertyListImmutable, NULL, &err);
			CHECK(decoded != NULL && err == NULL, "plist decode fmt=%d failed", (int)fmts[i]);
			if (decoded) {
				CHECK(CFEqual(plist, decoded), "plist roundtrip fmt=%d unequal", (int)fmts[i]);
				CFRelease(decoded);
			}
			if (err) CFRelease(err);
			CFRelease(encoded);
		}
	}
	CFRelease(plist);
}

static void test_url_and_runtime(void) {
	CFURLRef base = CFURLCreateWithFileSystemPath(
		kCFAllocatorDefault, CFSTR("/Applications/Xcode.app/Contents"), kCFURLPOSIXPathStyle, true);
	CHECK(base != NULL, "CFURLCreateWithFileSystemPath failed");
	if (base) {
		CFURLRef appended = CFURLCreateCopyAppendingPathComponent(kCFAllocatorDefault, base, CFSTR("Info.plist"), false);
		CHECK(appended != NULL, "CFURLCreateCopyAppendingPathComponent failed");
		if (appended) {
			CFStringRef last = CFURLCopyLastPathComponent(appended);
			CFStringRef ext = CFURLCopyPathExtension(appended);
			CHECK(last && CFEqual(last, CFSTR("Info.plist")), "last component mismatch");
			CHECK(ext && CFEqual(ext, CFSTR("plist")), "path extension mismatch");
			CHECK(CFGetAllocator(appended) == kCFAllocatorSystemDefault, "allocator mismatch");
			if (last) CFRelease(last);
			if (ext) CFRelease(ext);
			CFRelease(appended);
		}
		CFIndex rc0 = CFGetRetainCount(base);
		CFRetain(base);
		CHECK(CFGetRetainCount(base) == rc0 + 1, "CFRetain count mismatch");
		CFRelease(base);
		CFRelease(base);
	}
}

static void run_benchmarks(void) {
	enum { NSTR = 64, NDICT = 1024 };
	CFStringRef strs[NSTR];
	CFStringRef keys[NDICT];
	CFNumberRef vals[NDICT];
	uintptr_t sink = 0;

	CFMutableDictionaryRef dict = CFDictionaryCreateMutable(
		kCFAllocatorDefault, NDICT, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	if (!dict) { CHECK(0, "bench dict NULL"); return; }

	for (int i = 0; i < NSTR; i++) {
		strs[i] = CFStringCreateWithFormat(kCFAllocatorDefault, NULL, CFSTR("com.apple.dt.Xcode.PerfKey.%03d"), i);
		if (!strs[i]) { CHECK(0, "bench str NULL"); CFRelease(dict); for (int k = 0; k < i; k++) CFRelease(strs[k]); return; }
	}
	for (int i = 0; i < NDICT; i++) {
		keys[i] = CFStringCreateWithFormat(kCFAllocatorDefault, NULL, CFSTR("DVTPlugIn.Extension.%04d"), i);
		int v = i;
		vals[i] = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &v);
		if (!keys[i] || !vals[i]) {
			CHECK(0, "bench key/val NULL");
			for (int k = 0; k <= i; k++) { if (keys[k]) CFRelease(keys[k]); if (vals[k]) CFRelease(vals[k]); }
			for (int k = 0; k < NSTR; k++) CFRelease(strs[k]);
			CFRelease(dict);
			return;
		}
		CFDictionarySetValue(dict, keys[i], vals[i]);
	}

	CFHashCode (*volatile fn_hash)(CFTypeRef) = CFHash;
	Boolean (*volatile fn_equal)(CFTypeRef, CFTypeRef) = CFEqual;
	const void *(*volatile fn_dict_get)(CFDictionaryRef, const void *) = CFDictionaryGetValue;

	double t0 = now_ms();
	for (int it = 0; it < 200000; it++) {
		int a = it & (NSTR - 1);
		int b = (it + 1) & (NSTR - 1);
		sink ^= (uintptr_t)fn_hash(strs[a]);
		sink ^= (uintptr_t)fn_equal(strs[a], strs[a]);
		sink ^= (uintptr_t)fn_equal(strs[a], strs[b]);
	}
	double t_str = now_ms() - t0;

	CFStringRef miss = CFSTR("NonExistentLookupKey");
	t0 = now_ms();
	for (int it = 0; it < 500000; it++) {
		const void *k = (it & 7) == 7 ? miss : keys[it & (NDICT - 1)];
		sink ^= (uintptr_t)fn_dict_get(dict, k);
	}
	double t_dict_get = now_ms() - t0;

	t0 = now_ms();
	for (int it = 0; it < 200; it++) {
		CFMutableDictionaryRef m = CFDictionaryCreateMutable(
			kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		if (!m) { CHECK(0, "bench churn dict NULL"); break; }
		for (int i = 0; i < 512; i++) CFDictionarySetValue(m, keys[i], vals[i]);
		sink ^= (uintptr_t)CFDictionaryGetCount(m);
		CFRelease(m);
	}
	double t_dict_churn = now_ms() - t0;

	CFPropertyListRef plist = build_sample_plist();
	CHECK(plist != NULL, "bench build_sample_plist NULL");
	t0 = now_ms();
	if (plist) {
		for (int it = 0; it < 500; it++) {
			CFDataRef x = CFPropertyListCreateData(kCFAllocatorDefault, plist, kCFPropertyListXMLFormat_v1_0, 0, NULL);
			CFDataRef b = CFPropertyListCreateData(kCFAllocatorDefault, plist, kCFPropertyListBinaryFormat_v1_0, 0, NULL);
			CHECK(x != NULL && b != NULL, "bench plist encode NULL");
			if (x) {
				CFPropertyListRef px = CFPropertyListCreateWithData(kCFAllocatorDefault, x, kCFPropertyListImmutable, NULL, NULL);
				CHECK(px != NULL, "bench plist xml decode NULL");
				sink ^= (uintptr_t)px;
				if (px) CFRelease(px);
				CFRelease(x);
			}
			if (b) {
				CFPropertyListRef pb = CFPropertyListCreateWithData(kCFAllocatorDefault, b, kCFPropertyListImmutable, NULL, NULL);
				CHECK(pb != NULL, "bench plist bin decode NULL");
				sink ^= (uintptr_t)pb;
				if (pb) CFRelease(pb);
				CFRelease(b);
			}
			if (!x || !b) break;
		}
		CFRelease(plist);
	}
	double t_plist = now_ms() - t0;

	for (int i = 0; i < NDICT; i++) { CFRelease(keys[i]); CFRelease(vals[i]); }
	for (int i = 0; i < NSTR; i++) CFRelease(strs[i]);
	CFRelease(dict);

	printf("BENCH cfstring_hash_eq_ms=%.2f cfdict_lookup_ms=%.2f cfdict_churn_ms=%.2f cfplist_roundtrip_ms=%.2f sink=%lu\n",
		t_str, t_dict_get, t_dict_churn, t_plist, (unsigned long)sink);
}

int main(int argc, char **argv) {
	int do_bench = 0;
	for (int i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--bench") == 0) do_bench = 1;
	}
	test_cfstring();
	test_cfcollections();
	test_plist_roundtrip();
	test_url_and_runtime();
	if (do_bench && g_failures == 0) run_benchmarks();
	if (g_failures != 0) {
		fprintf(stderr, "CF_TESTS_FAILED count=%d\n", g_failures);
		return 1;
	}
	printf("ALL_CF_TESTS_PASS\n");
	return 0;
}
