#import <CoreFoundation/CoreFoundation.h>
#import <CoreServices/CoreServices.h>
#import <Foundation/Foundation.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int fails;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_cond = PTHREAD_COND_INITIALIZER;
static int g_ready = 0;
static int g_abort = 0;
static const int kThreads = 8;

static CFURLRef g_targetURL = NULL;
static FSRef g_targetFSRef;
static CFStringRef g_expectedBasename = NULL;

static void verify_url_path(CFURLRef url) {
    if (url == NULL) {
        __sync_fetch_and_add(&fails, 1);
        return;
    }
    CFStringRef path = CFURLCopyFileSystemPath(url, kCFURLPOSIXPathStyle);
    if (path == NULL || CFStringGetLength(path) == 0 || !CFStringHasSuffix(path, g_expectedBasename)) {
        __sync_fetch_and_add(&fails, 1);
    }
    if (path != NULL) {
        CFRelease(path);
    }
}

static void *worker(void *arg) {
    int idx = (int)(intptr_t)arg;

    pthread_mutex_lock(&g_lock);
    g_ready++;
    if (g_ready == kThreads || g_abort) {
        pthread_cond_broadcast(&g_cond);
    } else {
        while (g_ready < kThreads && !g_abort) {
            pthread_cond_wait(&g_cond, &g_lock);
        }
    }
    int abort_now = g_abort;
    pthread_mutex_unlock(&g_lock);
    if (abort_now) {
        return NULL;
    }

    for (int i = 0; i < 16; i++) {
        if ((idx & 1) == 0) {
            FSRef ref;
            memset(&ref, 0, sizeof(ref));
            if (!CFURLGetFSRef(g_targetURL, &ref)) {
                __sync_fetch_and_add(&fails, 1);
                continue;
            }
            CFURLRef roundtrip = CFURLCreateFromFSRef(kCFAllocatorDefault, &ref);
            verify_url_path(roundtrip);
            if (roundtrip != NULL) {
                CFRelease(roundtrip);
            }
        } else {
            CFURLRef fromRef = CFURLCreateFromFSRef(kCFAllocatorDefault, &g_targetFSRef);
            verify_url_path(fromRef);
            if (fromRef != NULL) {
                FSRef backRef;
                memset(&backRef, 0, sizeof(backRef));
                if (!CFURLGetFSRef(fromRef, &backRef)) {
                    __sync_fetch_and_add(&fails, 1);
                }
                CFRelease(fromRef);
            }
        }
    }
    return NULL;
}

int main(void) {
    @autoreleasepool {
        char tmpl[] = "/tmp/cfurl_fsref_once_XXXXXX";
        int fd = mkstemp(tmpl);
        if (fd < 0) {
            fprintf(stderr, "FAIL: mkstemp failed\n");
            return 1;
        }
        close(fd);

        const char *base = strrchr(tmpl, '/');
        base = base ? (base + 1) : tmpl;
        g_expectedBasename = CFStringCreateWithCString(kCFAllocatorDefault, base, kCFStringEncodingUTF8);
        g_targetURL = CFURLCreateFromFileSystemRepresentation(
            kCFAllocatorDefault, (const UInt8 *)tmpl, (CFIndex)strlen(tmpl), false);
        if (g_targetURL == NULL || g_expectedBasename == NULL ||
            FSPathMakeRef((const UInt8 *)tmpl, &g_targetFSRef, NULL) != noErr) {
            if (g_targetURL != NULL) CFRelease(g_targetURL);
            if (g_expectedBasename != NULL) CFRelease(g_expectedBasename);
            unlink(tmpl);
            fprintf(stderr, "FAIL: setup failed\n");
            return 1;
        }

        pthread_t threads[kThreads];
        int created = 0;
        for (int i = 0; i < kThreads; i++) {
            if (pthread_create(&threads[i], NULL, worker, (void *)(intptr_t)i) != 0) {
                __sync_fetch_and_add(&fails, 1);
                pthread_mutex_lock(&g_lock);
                g_abort = 1;
                pthread_cond_broadcast(&g_cond);
                pthread_mutex_unlock(&g_lock);
                break;
            }
            created++;
        }
        for (int i = 0; i < created; i++) {
            pthread_join(threads[i], NULL);
        }

        CFRelease(g_targetURL);
        CFRelease(g_expectedBasename);
        unlink(tmpl);
    }

    if (fails == 0) {
        fprintf(stderr, "PASS: cfurl_fsref_concurrent\n");
    } else {
        fprintf(stderr, "FAIL: cfurl_fsref_concurrent (%d failures)\n", fails);
    }
    return fails != 0;
}
