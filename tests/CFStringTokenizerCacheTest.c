// Host test for CFStringTokenizerCache.h against system ICU.
// Build: cc -I.. CFStringTokenizerCacheTest.c $(pkg-config --cflags --libs icu-uc) -lpthread
// Pass -fsanitize=thread to also check the lock.
#define __CFST_TESTING 1
#include <stdint.h>
#include <unicode/ubrk.h>
// Some ICU builds report U_SAFECLONE_ALLOCATED_WARNING (a warning, not a failure) from a good clone.
static UBreakIterator *warnClone(const UBreakIterator *b, void *buf, int32_t *sz, UErrorCode *e) {
    UBreakIterator *c = ubrk_safeClone(b, buf, sz, e);
    if (U_SUCCESS(*e)) *e = U_SAFECLONE_ALLOCATED_WARNING;
    return c;
}
#define __CFSTSafeClone warnClone
#include "../CFStringTokenizerCache.h"
#include <stdio.h>
#include <string.h>
#include <pthread.h>

static const char *locales[] = {"en", "ja@lb=strict", "ja@lb=loose", "th", "de_DE"};
static const char *texts[] = {
    "Hello, world. It's 3.14 o'clock!  Second sentence?\r\nNew para\n\n",
    "\xE3\x81\xA1\xE3\x82\x87\xE3\x81\xA3\xE3\x81\xA8\xE3\x80\x80\xE3\x83\xBC\xE3\x81\x81 \xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE3\x81\xAE\xE6\x96\x87",
    "\xE0\xB8\xAA\xE0\xB8\xA7\xE0\xB8\xB1\xE0\xB8\xAA\xE0\xB8\x94\xE0\xB8\xB5\xE0\xB8\x8A\xE0\xB8\x99\npa\xE2\x80\xA9x e\xCC\x81!",
};
static const UBreakIteratorType kinds[] = {UBRK_CHARACTER, UBRK_WORD, UBRK_LINE, UBRK_SENTENCE, __CFSTCACHE_PARAGRAPH};

// Serialise every boundary and rule status.
static int dump(UBreakIterator *b, char *out, size_t n) {
    size_t o = 0;
    for (int32_t p = ubrk_first(b); p != UBRK_DONE; p = ubrk_next(b)) {
        int w = snprintf(out + o, n - o, "%d:%d,", p, ubrk_getRuleStatus(b));
        if (w < 0 || (size_t)w >= n - o) return 0;
        o += (size_t)w;
    }
    return o > 0 && o < n;
}

static int check_all(void) {
    int bad = 0;
    for (size_t k = 0; k < sizeof kinds / sizeof *kinds; k++)
    for (size_t l = 0; l < sizeof locales / sizeof *locales; l++)
    for (size_t t = 0; t < sizeof texts / sizeof *texts; t++) {
        UChar u[256];
        UErrorCode e = U_ZERO_ERROR;
        int32_t len = 0;
        u_strFromUTF8(u, 256, &len, texts[t], -1, &e);
        if (U_FAILURE(e) || len <= 0) {
            printf("UTF8 FAIL t=%zu err=%d len=%d\n", t, e, len);
            bad++;
            continue;
        }
        const char *loc = kinds[k] == __CFSTCACHE_PARAGRAPH ? "" : locales[l];
        UBreakIterator *fresh = __CFSTOpenFresh(kinds[k], loc, u, len);
        UBreakIterator *c1 = __CFSTCopyBreakIterator(kinds[k], locales[l], u, len);
        UBreakIterator *c2 = __CFSTCopyBreakIterator(kinds[k], locales[l], u, len);
        char a[4096] = "", b[4096] = "", c[4096] = "";
        if (!fresh || !c1 || !c2 || !dump(fresh, a, sizeof a) || !dump(c1, b, sizeof b) || !dump(c2, c, sizeof c)
            || strcmp(a, b) || strcmp(a, c)) {
            printf("MISMATCH kind=%d loc=%s text=%zu\n  fresh %s\n  clone %s\n", kinds[k], locales[l], t, a, b);
            bad++;
        }
        // Clones are independent: advance one, the other keeps its position.
        if (c1 && c2) { ubrk_first(c1); ubrk_next(c1); ubrk_first(c2); if (ubrk_current(c2) != 0) bad++; }
        if (fresh) ubrk_close(fresh);
        if (c1) ubrk_close(c1);
        if (c2) ubrk_close(c2);
    }
    return bad;
}

static pthread_barrier_t start;

static void *worker(void *arg) {
    int *bad = arg;
    pthread_barrier_wait(&start); // all threads hit the cold cache together
    UChar one[] = {'a', '\n', 'b'};
    UBreakIterator *first = __CFSTCopyBreakIterator(__CFSTCACHE_PARAGRAPH, "", one, 3);
    if (!first) ++*bad; else ubrk_close(first);
    for (int i = 0; i < 20; i++) *bad += check_all();
    return NULL;
}

int main(void) {
    int bad = 0;
    pthread_barrier_init(&start, NULL, 8);
    pthread_t th[8];
    int res[8] = {0};
    for (int i = 0; i < 8; i++) pthread_create(&th[i], NULL, worker, &res[i]);
    for (int i = 0; i < 8; i++) { pthread_join(th[i], NULL); bad += res[i]; }
    bad += check_all();
    // One prototype build served every paragraph create across all threads.
    if (__CFSTProtoBuilds != 1) { printf("proto builds = %d, want 1\n", __CFSTProtoBuilds); bad++; }
    if (__CFSTFallbacks != 0) { printf("fallbacks = %d, want 0\n", __CFSTFallbacks); bad++; }
    printf(bad ? "FAIL (%d)\n" : "PASS\n", bad);
    return bad != 0;
}
