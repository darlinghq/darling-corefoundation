#include "mock.h"
#include <time.h>
extern bool __CFTryParseBinaryPlist(CFAllocatorRef,CFDataRef,CFOptionFlags,CFPropertyListRef*,CFStringRef*);
extern CFDataRef make_plugin_plist_data(int,int);
extern CFDataRef make_utf16_plist_data(int);
extern void run_tests(int);
extern int g_pass, g_fail;
static uint64_t now_ns(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}
static int cmp_u64(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}
static void bench_one(const char *name, CFDataRef data, CFOptionFlags opt, int iters) {
    uint64_t samples[15];
    long allocs = 0, ht_allocs = 0, dicts = 0, probes = 0, rehashes = 0, arr_grows = 0;
    for (int r = 0; r < 15; r++) {
        mock_reset_stats();
        uint64_t t0 = now_ns();
        for (int i = 0; i < iters; i++) {
            CFPropertyListRef out = NULL;
            bool ok = __CFTryParseBinaryPlist(0, data, opt, &out, NULL);
            assert(ok && out);
            CFRelease(out);
        }
        uint64_t t1 = now_ns();
        samples[r] = (t1 - t0) / (uint64_t)iters;
        if (r == 0) {
            allocs = (g_malloc_calls + g_calloc_calls + g_cfalloc_calls) / iters;
            ht_allocs = g_ht_allocs / iters;
            dicts = g_dict_creates / iters;
            probes = g_hash_probes / iters;
            rehashes = g_rehashes / iters;
            arr_grows = g_array_grows / iters;
        }
    }
    qsort(samples, 15, sizeof(uint64_t), cmp_u64);
    printf("BENCH %-30s med_ns=%8llu min_ns=%8llu bp_allocs=%ld ht_allocs=%ld dicts=%ld probes=%ld rehashes=%ld agrows=%ld\n",
           name, (unsigned long long)samples[7], (unsigned long long)samples[0], allocs, ht_allocs, dicts, probes, rehashes, arr_grows);
}

int main(int argc, char **argv) {
    int bench = 0, check_perf = 1;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--bench") == 0) bench = 1;
        if (strcmp(argv[i], "--no-perf-assert") == 0) check_perf = 0;
    }
    if (bench) {
        CFDataRef small = make_plugin_plist_data(3, 8);
        CFDataRef plug = make_plugin_plist_data(120, 10);
        CFDataRef u16 = make_utf16_plist_data(100);
        bench_one("small_info_plist_immut", small, kCFPropertyListImmutable, 2000);
        bench_one("xcode_plugin_plist_immut", plug, kCFPropertyListImmutable, 200);
        bench_one("xcode_plugin_plist_mutable", plug, kCFPropertyListMutableContainers, 200);
        bench_one("utf16_strings_plist", u16, kCFPropertyListImmutable, 500);
        CFRelease(small); CFRelease(plug); CFRelease(u16);
        return 0;
    }
    run_tests(check_perf);
    printf("SUMMARY: PASS=%d FAIL=%d alloc_live=%ld cfalloc_live=%ld cf_live=%ld\n",
           g_pass, g_fail, g_alloc_live, g_cfalloc_live, g_cf_live);
    return g_fail ? 1 : 0;
}
