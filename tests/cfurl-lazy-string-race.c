#include <CoreFoundation/CoreFoundation.h>
#include <malloc/malloc.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#define kThreads 16
#define kRounds 300
#define kURLs 4

static CFURLRef g_urls[kURLs];
static CFStringRef g_expected[kURLs];
static atomic_int g_ready, g_go, g_bad;

static void *worker(void *arg) {
    long t = (long)arg;
    atomic_fetch_add(&g_ready, 1);
    while (!atomic_load(&g_go)) { }
    for (int i = 0; i < kURLs; i++) {
        int k = (i + (int)t) % kURLs;
        CFStringRef s = CFURLGetString(g_urls[k]);
        if (!s || !CFEqual(s, g_expected[k])) atomic_fetch_add(&g_bad, 1);
        CFStringRef h = CFURLCopyHostName(g_urls[k]);
        if (h) CFRelease(h);
        CFRange r;
        (void)CFURLGetByteRangeForComponent(g_urls[k], kCFURLComponentQuery, &r);
    }
    return NULL;
}

static CFURLRef make(int k, CFURLRef base) {
    const char *bad = "http://us er:p%zzass@[::1]:8080/pa th/\xC3\xA9/%41%2f?q=a b&r=\xC3\xBC#fr ag";
    const char *rel = "rel dir/\xC3\xA9 x?a b#c d";
    switch (k) {
    case 0: return CFURLCreateWithBytes(NULL, (const UInt8 *)bad, strlen(bad), kCFStringEncodingUTF8, NULL);
    case 1: return CFURLCreateWithBytes(NULL, (const UInt8 *)rel, strlen(rel), kCFStringEncodingUTF8, base);
    case 2: return CFURLCreateWithString(NULL, CFSTR("http://user:pass@[::1]:8080/p/a%20t/h;params?q=1&r=%20x#frag%2Fment"), NULL);
    default: return CFURLCreateWithBytes(NULL, (const UInt8 *)"a b/\xC3\xA9", 6, kCFStringEncodingUTF8, base);
    }
}

int main(void) {
    CFURLRef base = CFURLCreateWithString(NULL, CFSTR("http://base.example:9/dir/file?bq#bf"), NULL);
    if (!base) { printf("FAIL: base URL could not be created\n"); return 1; }
    for (int round = 0; round < kRounds; round++) {
        // The expected strings come from a private twin of each URL, computed before any sharing.
        for (int k = 0; k < kURLs; k++) {
            CFURLRef twin = make(k, base);
            g_urls[k] = make(k, base);
            if (!twin || !g_urls[k]) { printf("FAIL: URL %d could not be created\n", k); return 1; }
            CFStringRef ts = CFURLGetString(twin);
            if (!ts) { printf("FAIL: twin %d has no string\n", k); return 1; }
            g_expected[k] = CFStringCreateCopy(NULL, ts);
            CFRelease(twin);
        }
        atomic_store(&g_ready, 0);
        atomic_store(&g_go, 0);
        pthread_t th[kThreads];
        for (long t = 0; t < kThreads; t++) pthread_create(&th[t], NULL, worker, (void *)t);
        while (atomic_load(&g_ready) < kThreads) { }
        atomic_store(&g_go, 1);
        for (int t = 0; t < kThreads; t++) pthread_join(th[t], NULL);
        for (int k = 0; k < kURLs; k++) { CFRelease(g_urls[k]); CFRelease(g_expected[k]); }
        if (!malloc_zone_check(NULL)) { printf("FAIL: malloc_zone_check failed in round %d\n", round); return 1; }
    }
    if (atomic_load(&g_bad)) { printf("FAIL: %d racing reads returned a wrong string\n", atomic_load(&g_bad)); return 1; }
    printf("PASS: cfurl_lazy_string_race\n");
    return 0;
}
