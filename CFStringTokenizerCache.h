// Prototype cache for the paragraph break iterator of CFStringTokenizer.
//
// The paragraph unit is opened with ubrk_openRules, which recompiles the same fixed rules
// (RBBIRuleBuilder::build, utrie2_setRange32) on every CFStringTokenizerCreate. The other units
// use ubrk_open, which loads compiled break data, so they are not cached. One text-less
// prototype is built lazily under a lock and every tokenizer gets a ubrk_safeClone of it.
// RBBI clones share their data through an atomic refcount (rbbidata.cpp removeReference).
#ifndef CFSTRINGTOKENIZERCACHE_H
#define CFSTRINGTOKENIZERCACHE_H

#include <pthread.h>
#include <unicode/ubrk.h>
#include <unicode/ustring.h>

#ifdef __CFST_TESTING // host test only: counters and a substitutable clone function
static int __CFSTProtoBuilds;
static int __CFSTFallbacks; // paragraph creates that bypassed the cache
#define __CFST_COUNT(c) __atomic_fetch_add(&(c), 1, __ATOMIC_RELAXED)
#else
#define __CFST_COUNT(c) ((void)0)
#endif
#ifndef __CFSTSafeClone
#define __CFSTSafeClone ubrk_safeClone
#endif

#define __CFSTCACHE_PARAGRAPH ((UBreakIteratorType)-1)

static pthread_mutex_t __CFSTCacheLock = PTHREAD_MUTEX_INITIALIZER;
static UBreakIterator *__CFSTParagraphProto;

static UBreakIterator *__CFSTOpenFresh(UBreakIteratorType kind, const char *locale, const UChar *text, int32_t len) {
    UErrorCode err = U_ZERO_ERROR;
    if (kind == __CFSTCACHE_PARAGRAPH) {
        // GUESS: a paragraph token runs up to and including its separator, and the separators are
        // CR, LF, CRLF and U+2029 (not NEL or U+2028); same set as CFStringGetParagraphBounds.
        static const char rules[] = "$Sep = [\\u000A\\u000D\\u2029];\n"
                                    "[^$Sep]* (\\u000D \\u000A | $Sep) | [^$Sep]+;\n";
        UChar urules[sizeof(rules)];
        u_uastrcpy(urules, rules);
        UParseError parseError;
        return ubrk_openRules(urules, -1, text, len, &parseError, &err);
    }
    return ubrk_open(kind, locale, text, len, &err);
}

// Returns a break iterator bound to text, owned by the caller (ubrk_close it), or NULL on failure.
static UBreakIterator *__CFSTCopyBreakIterator(UBreakIteratorType kind, const char *locale, const UChar *text, int32_t len) {
    if (kind != __CFSTCACHE_PARAGRAPH) {
        return __CFSTOpenFresh(kind, locale, text, len);
    }
    UBreakIterator *clone = NULL;
    pthread_mutex_lock(&__CFSTCacheLock);
    if (__CFSTParagraphProto == NULL) {
        __CFSTParagraphProto = __CFSTOpenFresh(kind, locale, NULL, 0);
        if (__CFSTParagraphProto != NULL) {
            __CFST_COUNT(__CFSTProtoBuilds);
        }
    }
    if (__CFSTParagraphProto != NULL) {
        UErrorCode err = U_ZERO_ERROR;
        clone = __CFSTSafeClone(__CFSTParagraphProto, NULL, NULL, &err);
        if (U_FAILURE(err) && clone != NULL) {
            ubrk_close(clone);
            clone = NULL;
        }
    }
    pthread_mutex_unlock(&__CFSTCacheLock);

    if (clone == NULL) {
        __CFST_COUNT(__CFSTFallbacks);
        return __CFSTOpenFresh(kind, locale, text, len);
    }
    UErrorCode err = U_ZERO_ERROR;
    ubrk_setText(clone, text, len, &err);
    if (U_FAILURE(err)) {
        ubrk_close(clone);
        return NULL;
    }
    return clone;
}

#endif
