// Regression and microbenchmark test for lazy CFBundle dlfcn handle resolution
// and incremental _CFBundleDYLDCopyLoadedImagePathsIfChanged image scanning.
#include <CoreFoundation/CoreFoundation.h>
#include <assert.h>
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

extern void *_CFBundleGetCFMFunctionPointerForName(CFBundleRef bundle, CFStringRef funcName);

typedef int (*BenchValueFn)(void);

typedef struct {
    CFBundleRef bundle;
    void *expected;
    pthread_mutex_t mu;
    pthread_cond_t cv;
    int ready;
    int go;
    int totalThreads;
} LazyRaceCtx;

static void *lazyRaceWorker(void *arg) {
    LazyRaceCtx *ctx = (LazyRaceCtx *)arg;
    int rc = pthread_mutex_lock(&ctx->mu);
    assert(rc == 0);
    ctx->ready++;
    if (ctx->ready == ctx->totalThreads) {
        pthread_cond_broadcast(&ctx->cv);
    }
    while (!ctx->go) {
        pthread_cond_wait(&ctx->cv, &ctx->mu);
    }
    rc = pthread_mutex_unlock(&ctx->mu);
    assert(rc == 0);

    for (int i = 0; i < 32; i++) {
        void *fn = CFBundleGetFunctionPointerForName(ctx->bundle, CFSTR("CFStringGetLength"));
        if (fn != ctx->expected) {
            fprintf(stderr, "concurrent lookup got %p expected %p\n", fn, ctx->expected);
            abort();
        }
        void *missing = CFBundleGetFunctionPointerForName(ctx->bundle, CFSTR("__cfbundle_nonexistent_sym__"));
        if (missing != NULL) {
            fprintf(stderr, "missing symbol resolved to %p\n", missing);
            abort();
        }
    }
    return NULL;
}

static double elapsedMs(struct timespec a, struct timespec b) {
    return (b.tv_sec - a.tv_sec) * 1000.0 + (b.tv_nsec - a.tv_nsec) / 1e6;
}

static CFBundleRef verifyBenchFramework(const char *idStr, int expectedVal) {
    CFStringRef bid = CFStringCreateWithCString(kCFAllocatorDefault, idStr, kCFStringEncodingUTF8);
    assert(bid != NULL);
    CFBundleRef b = CFBundleGetBundleWithIdentifier(bid);
    assert(b != NULL);
    assert(CFBundleIsExecutableLoaded(b));

    BenchValueFn fn = NULL;
    void *rawFn = CFBundleGetFunctionPointerForName(b, CFSTR("bench_value"));
    assert(rawFn != NULL);
    memcpy(&fn, &rawFn, sizeof(fn));
    int v = fn();
    assert(v == expectedVal);

    int *dp = (int *)CFBundleGetDataPointerForName(b, CFSTR("bench_data_tag"));
    assert(dp != NULL && *dp == expectedVal);

    assert(CFBundleGetFunctionPointerForName(b, CFSTR("__bench_missing__")) == NULL);
    assert(_CFBundleGetCFMFunctionPointerForName(b, CFSTR("__bench_missing__")) == NULL);
    CFRelease(bid);
    return b;
}

static CFURLRef copyFrameworkRootURL(const char *execPath) {
    // Expect .../<Name>.framework/Versions/A/<Name>
    const char *fwEnd = strstr(execPath, ".framework/");
    assert(fwEnd != NULL);
    size_t rootLen = (size_t)((fwEnd + strlen(".framework")) - execPath);
    return CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault, (const UInt8 *)execPath, (CFIndex)rootLen, true);
}

static void *fnAsVoidPtr(CFIndex (*fn)(CFStringRef)) {
    void *p = NULL;
    memcpy(&p, &fn, sizeof(p));
    return p;
}

static void *mainBundleFnAsVoidPtr(CFBundleRef (*fn)(void)) {
    void *p = NULL;
    memcpy(&p, &fn, sizeof(p));
    return p;
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);

    Dl_info cfInfo;
    if (dladdr(mainBundleFnAsVoidPtr(&CFBundleGetMainBundle), &cfInfo) != 0 && cfInfo.dli_fname) {
        printf("CoreFoundation dylib: %s\n", cfInfo.dli_fname);
    }

    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    CFArrayRef initial = CFBundleGetAllBundles();
    assert(initial != NULL && CFArrayGetCount(initial) > 0);
    CFIndex initialCount = CFArrayGetCount(initial);

    CFBundleRef cfBundle = CFBundleGetBundleWithIdentifier(CFSTR("com.apple.CoreFoundation"));
    assert(cfBundle != NULL);
    assert(CFBundleIsExecutableLoaded(cfBundle));

    // Concurrent lazy _handleCookie initialization test BEFORE any symbol lookup on cfBundle.
    LazyRaceCtx ctx = {
        .bundle = cfBundle,
        .expected = fnAsVoidPtr(&CFStringGetLength),
        .mu = PTHREAD_MUTEX_INITIALIZER,
        .cv = PTHREAD_COND_INITIALIZER,
        .ready = 0,
        .go = 0,
        .totalThreads = 8,
    };
    pthread_t threads[8];
    for (int i = 0; i < 8; i++) {
        int rc = pthread_create(&threads[i], NULL, lazyRaceWorker, &ctx);
        assert(rc == 0);
    }
    int mrc = pthread_mutex_lock(&ctx.mu);
    assert(mrc == 0);
    while (ctx.ready < ctx.totalThreads) {
        pthread_cond_wait(&ctx.cv, &ctx.mu);
    }
    ctx.go = 1;
    pthread_cond_broadcast(&ctx.cv);
    mrc = pthread_mutex_unlock(&ctx.mu);
    assert(mrc == 0);
    for (int i = 0; i < 8; i++) {
        int rc = pthread_join(threads[i], NULL);
        assert(rc == 0);
    }

    void *fn2 = CFBundleGetFunctionPointerForName(cfBundle, CFSTR("CFBundleGetMainBundle"));
    void *dp1 = CFBundleGetDataPointerForName(cfBundle, CFSTR("kCFAllocatorDefault"));
    assert(fn2 == mainBundleFnAsVoidPtr(&CFBundleGetMainBundle));
    assert(dp1 == (const void *)&kCFAllocatorDefault);
    assert(CFBundleGetFunctionPointerForName(cfBundle, CFSTR("__nonexistent_cf_symbol__")) == NULL);
    assert(CFBundleGetDataPointerForName(cfBundle, CFSTR("__nonexistent_cf_data__")) == NULL);
    assert(_CFBundleGetCFMFunctionPointerForName(cfBundle, CFSTR("CFStringGetLength")) == fnAsVoidPtr(&CFStringGetLength));

    // Creating and releasing an unloaded bundle must not break discovery.
    char tmpDir[] = "/tmp/cfbundle-unloaded-XXXXXX";
    char *createdDir = mkdtemp(tmpDir);
    assert(createdDir != NULL);
    CFURLRef tmpURL = CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault, (const UInt8 *)createdDir, (CFIndex)strlen(createdDir), true);
    assert(tmpURL != NULL);
    CFBundleRef tmpBundle = CFBundleCreate(kCFAllocatorDefault, tmpURL);
    if (tmpBundle) {
        assert(!CFBundleIsExecutableLoaded(tmpBundle));
        CFRelease(tmpBundle);
    }
    CFRelease(tmpURL);
    rmdir(createdDir);

    if (argc < 3) {
        puts("skipped_dynamic_frameworks=1");
    } else {
        uint32_t beforeCnt = _dyld_image_count();

        // 1. Discover BenchA with NULL _handleCookie, then unload BEFORE symbol lookup.
        void *hA = dlopen(argv[1], RTLD_LAZY | RTLD_LOCAL);
        assert(hA != NULL);
        CFArrayRef afterA = CFBundleGetAllBundles();
        assert(afterA != NULL && CFArrayGetCount(afterA) >= initialCount);
        CFBundleRef bA = CFBundleGetBundleWithIdentifier(CFSTR("org.darling.test.BenchA"));
        assert(bA != NULL && CFBundleIsExecutableLoaded(bA));
        CFBundleUnloadExecutable(bA);
        assert(!CFBundleIsExecutableLoaded(bA));
        int rcCloseA = dlclose(hA);
        assert(rcCloseA == 0);
        assert(_dyld_image_count() == beforeCnt);

        // 2. Load BenchB at identical image index slot, discover, lazily lookup symbols, then unload & close.
        void *hB = dlopen(argv[2], RTLD_LAZY | RTLD_LOCAL);
        assert(hB != NULL);
        assert(_dyld_image_count() == beforeCnt + 1);
        CFArrayRef afterB = CFBundleGetAllBundles();
        assert(afterB != NULL);
        CFBundleRef bB = verifyBenchFramework("org.darling.test.BenchB", 83);
        CFBundleUnloadExecutable(bB);
        assert(!CFBundleIsExecutableLoaded(bB));
        int rcCloseB = dlclose(hB);
        assert(rcCloseB == 0);
        assert(_dyld_image_count() == beforeCnt);

        // 3. Unload + deallocate a CFBundleRef while dyld image stays loaded, then rediscover via CFBundleGetAllBundles.
        if (argc > 3) {
            void *hPin = dlopen(argv[3], RTLD_LAZY | RTLD_LOCAL);
            assert(hPin != NULL);
            CFURLRef pinURL = copyFrameworkRootURL(argv[3]);
            assert(pinURL != NULL);
            CFBundleRef bPin = CFBundleCreate(kCFAllocatorDefault, pinURL);
            assert(bPin != NULL);
            Boolean loadedPin = CFBundleLoadExecutable(bPin);
            assert(loadedPin);
            CFArrayRef allBeforeDealloc = CFBundleGetAllBundles();
            assert(allBeforeDealloc != NULL);
            CFBundleUnloadExecutable(bPin);
            CFRelease(bPin);
            CFRelease(pinURL);

            CFArrayRef allAfterDealloc = CFBundleGetAllBundles();
            assert(allAfterDealloc != NULL);
            CFBundleRef bRedisc = verifyBenchFramework("org.darling.test.BenchExtra0", 100);
            CFBundleUnloadExecutable(bRedisc);
            int rcClosePin = dlclose(hPin);
            assert(rcClosePin == 0);
            assert(_dyld_image_count() == beforeCnt);
        }

        // 4. Incremental scan benchmark + verification across extra frameworks.
        void **extraHandles = (argc > 3) ? calloc((size_t)(argc - 3), sizeof(void *)) : NULL;
        for (int i = 3; i < argc; i++) {
            extraHandles[i - 3] = dlopen(argv[i], RTLD_LAZY | RTLD_LOCAL);
            assert(extraHandles[i - 3] != NULL);
            CFArrayRef allAfter = CFBundleGetAllBundles();
            assert(allAfter != NULL && CFArrayGetCount(allAfter) >= initialCount);
            char idBuf[128];
            snprintf(idBuf, sizeof(idBuf), "org.darling.test.BenchExtra%d", i - 3);
            CFBundleRef bE = verifyBenchFramework(idBuf, 100 + (i - 3));
            CFBundleUnloadExecutable(bE);
        }
        for (int i = 3; i < argc; i++) {
            int rcCloseE = dlclose(extraHandles[i - 3]);
            assert(rcCloseE == 0);
        }
        free(extraHandles);
    }

    clock_gettime(CLOCK_MONOTONIC, &t1);
    double ms = elapsedMs(t0, t1);
    printf("initial_bundles=%ld extra_frameworks=%d cfbundle-scan-ms=%.3f\n",
           (long)initialCount, argc > 3 ? (argc - 3) : 0, ms);
    puts("PASS: lazy CFBundle dlfcn handle resolution and incremental dyld image scan");
    return 0;
}
