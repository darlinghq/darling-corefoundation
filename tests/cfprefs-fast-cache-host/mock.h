/* Pure-C host test mocks for CFPreferences.c fast domain cache and CFApplicationPreferences.c init race. */
#pragma once
#include <assert.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

typedef unsigned char Boolean;
#define true 1
#define false 0
typedef long CFIndex;
typedef const void *CFTypeRef;
typedef void *CFAllocatorRef;
typedef void *CFURLRef;
typedef struct MockStr *CFStringRef;
typedef struct MockStr *CFMutableStringRef;
typedef struct MockDict *CFDictionaryRef;
typedef struct MockDict *CFMutableDictionaryRef;
typedef struct MockDomain *CFPreferencesDomainRef;
typedef struct MockArray *CFMutableArrayRef;
typedef struct MockAppPrefs _CFApplicationPreferences;
typedef pthread_mutex_t CFLock_t;
#define CFLockInit PTHREAD_MUTEX_INITIALIZER
#define __CFLock(l) pthread_mutex_lock(l)
#define __CFUnlock(l) pthread_mutex_unlock(l)
#define CF_PRIVATE
#define kCFAllocatorSystemDefault NULL
#define kCFPreferencesCurrentApplication ((CFStringRef)&g_s_cur_app)
#define kCFPreferencesAnyApplication ((CFStringRef)&g_s_any_app)
#define kCFPreferencesCurrentUser ((CFStringRef)&g_s_cur_user)
#define kCFPreferencesAnyUser ((CFStringRef)&g_s_any_user)
#define kCFPreferencesCurrentHost ((CFStringRef)&g_s_cur_host)
#define kCFPreferencesAnyHost ((CFStringRef)&g_s_any_host)

typedef struct { int kind; } CFCallBacks;
static const CFCallBacks kCFTypeDictionaryKeyCallBacks = {1};
static const CFCallBacks kCFTypeDictionaryValueCallBacks = {2};
static const int __kCFXMLPropertyListDomainCallBacks = 3;

enum { TAG_STR = 1, TAG_DICT = 2, TAG_DOMAIN = 3, TAG_ARR = 4 };
typedef struct MockStr { int tag; int rc; int immortal; char *s; } MockStr;
typedef struct MockDict {
    int tag; int rc; int copy_keys; int retain_vals;
    CFStringRef *keys; void **vals; size_t cnt, cap;
} MockDict;
typedef struct MockDomain { int tag; int rc; char *id; int world; } MockDomain;
typedef struct MockArray { int tag; int rc; void **items; size_t cnt, cap; } MockArray;
struct MockAppPrefs {
    CFDictionaryRef _dictRep;
    CFMutableArrayRef _search;
    CFStringRef _appName;
};

static MockStr g_s_cur_app = {TAG_STR, 1, 1, "curApp"};
static MockStr g_s_any_app = {TAG_STR, 1, 1, "anyApp"};
static MockStr g_s_cur_user = {TAG_STR, 1, 1, "curUser"};
static MockStr g_s_any_user = {TAG_STR, 1, 1, "anyUser"};
static MockStr g_s_cur_host = {TAG_STR, 1, 1, "curHost"};
static MockStr g_s_any_host = {TAG_STR, 1, 1, "anyHost"};

static size_t g_copy_user_calls = 0, g_str_mut_calls = 0, g_str_fmt_calls = 0;
static size_t g_domain_creates = 0, g_atexit_calls = 0;
static long g_live_strs = 0, g_live_dicts = 0, g_live_domains = 0, g_live_appprefs = 0;
static int g_fail_create_user = 0;
static int g_fail_std_dict = 0;
static int g_fail_fast_dict = 0;
static int g_fail_str_copy = 0;
static int g_fail_domain_create = 0;
static int g_app_name_returns_null = 0;
static uid_t g_mock_euid = 501;

static void __CFGetUGIDs(uid_t *euid, gid_t *egid) {
    if (euid) *euid = g_mock_euid;
    if (egid) *egid = 20;
}
#define getuid() ((uid_t)501)

static CFAllocatorRef __CFPreferencesAllocator(void) { return NULL; }
static void *CFAllocatorAllocate(CFAllocatorRef a, size_t n, unsigned long flags) {
    (void)a; (void)flags; return malloc(n);
}
static void CFAllocatorDeallocate(CFAllocatorRef a, void *p) { (void)a; if (p) g_live_appprefs--; free(p); }
static int atexit_mock(void (*fn)(void)) { (void)fn; g_atexit_calls++; return 0; }
#define atexit atexit_mock

static CFStringRef mk_str(const char *s) {
    MockStr *m = calloc(1, sizeof(*m));
    m->tag = TAG_STR; m->rc = 1; m->s = strdup(s);
    g_live_strs++;
    return m;
}
#define CFSTR(x) ((CFStringRef)mk_str_imm(x))
static MockStr g_imm_pool[64];
static int g_imm_used = 0;
static MockStr *mk_str_imm(const char *s) {
    for (int i = 0; i < g_imm_used; i++) if (strcmp(g_imm_pool[i].s, s) == 0) return &g_imm_pool[i];
    assert(g_imm_used < 64);
    MockStr *m = &g_imm_pool[g_imm_used++];
    m->tag = TAG_STR; m->rc = 1; m->immortal = 1; m->s = strdup(s);
    return m;
}
static CFStringRef CFStringCreateCopy(CFAllocatorRef a, CFStringRef s) {
    (void)a; assert(s != NULL);
    if (g_fail_str_copy) return NULL;
    return mk_str(s->s);
}
static CFMutableStringRef CFStringCreateMutable(CFAllocatorRef a, CFIndex cap) {
    (void)a; (void)cap; g_str_mut_calls++; return mk_str("");
}
static void CFStringAppend(CFMutableStringRef m, CFStringRef s) {
    size_t nl = strlen(m->s) + strlen(s->s) + 1;
    m->s = realloc(m->s, nl);
    strcat(m->s, s->s);
}
static CFStringRef CFStringCreateWithFormat(CFAllocatorRef a, void *opts, CFStringRef fmt, ...) {
    (void)a; (void)opts; (void)fmt; g_str_fmt_calls++;
    va_list ap; va_start(ap, fmt);
    CFStringRef s1 = va_arg(ap, CFStringRef);
    CFStringRef s2 = va_arg(ap, CFStringRef);
    va_end(ap);
    size_t nl = strlen(s1->s) + strlen(s2->s) + 1;
    char *buf = malloc(nl);
    strcpy(buf, s1->s); strcat(buf, s2->s);
    CFStringRef r = mk_str(buf);
    free(buf);
    return r;
}
static Boolean CFEqual(CFTypeRef a, CFTypeRef b) {
    if (a == b) return true;
    if (!a || !b) return false;
    return strcmp(((const MockStr *)a)->s, ((const MockStr *)b)->s) == 0;
}
static CFIndex CFStringGetLength(CFStringRef s) { return (CFIndex)strlen(s->s); }
static Boolean CFStringHasSuffix(CFStringRef s, CFStringRef suffix) {
    size_t n = strlen(s->s), m = strlen(suffix->s);
    return n >= m && strcmp(s->s + n - m, suffix->s) == 0;
}
static CFStringRef CFCopyUserName(void) {
    g_copy_user_calls++;
    return g_mock_euid == 501 ? mk_str("alice") : mk_str("bob");
}
static CFStringRef _CFPreferencesGetByHostIdentifierString(void) { return CFSTR("host1"); }
static CFStringRef _CFPreferencesCurrentApplicationName(void) {
    return g_app_name_returns_null ? NULL : CFSTR("MyApp");
}

static CFTypeRef CFRetain(CFTypeRef p) {
    if (!p) return NULL;
    int tag = *(const int *)p;
    if (tag == TAG_STR) { MockStr *m = (MockStr *)p; if (!m->immortal) m->rc++; }
    else if (tag == TAG_DICT) ((MockDict *)p)->rc++;
    else if (tag == TAG_DOMAIN) ((MockDomain *)p)->rc++;
    else if (tag == TAG_ARR) ((MockArray *)p)->rc++;
    return p;
}
static void CFRelease(CFTypeRef p) {
    if (!p) return;
    int tag = *(const int *)p;
    if (tag == TAG_STR) {
        MockStr *m = (MockStr *)p;
        if (m->immortal) return;
        if (--m->rc == 0) { g_live_strs--; free(m->s); free(m); }
    } else if (tag == TAG_DICT) {
        MockDict *d = (MockDict *)p;
        if (--d->rc == 0) {
            for (size_t i = 0; i < d->cnt; i++) {
                CFRelease(d->keys[i]);
                if (d->retain_vals) CFRelease(d->vals[i]);
            }
            g_live_dicts--; free(d->keys); free(d->vals); free(d);
        }
    } else if (tag == TAG_DOMAIN) {
        MockDomain *dm = (MockDomain *)p;
        if (--dm->rc == 0) { g_live_domains--; free(dm->id); free(dm); }
    } else if (tag == TAG_ARR) {
        MockArray *a = (MockArray *)p;
        if (--a->rc == 0) { free(a->items); free(a); }
    }
}

static CFMutableDictionaryRef CFDictionaryCreateMutable(CFAllocatorRef a, CFIndex cap, const CFCallBacks *kcb, const CFCallBacks *vcb) {
    (void)a; (void)cap; (void)kcb;
    if (g_fail_std_dict && vcb == NULL) return NULL;
    if (g_fail_fast_dict && vcb != NULL) { if (g_fail_fast_dict == 1) return NULL; g_fail_fast_dict--; }
    MockDict *d = calloc(1, sizeof(*d));
    d->tag = TAG_DICT; d->rc = 1;
    d->copy_keys = 0; /* real kCFTypeDictionaryKeyCallBacks retains, does NOT copy */
    d->retain_vals = (vcb != NULL);
    g_live_dicts++;
    return d;
}
static const void *CFDictionaryGetValue(CFDictionaryRef d, const void *k) {
    assert(d != NULL && k != NULL);
    for (size_t i = 0; i < d->cnt; i++) if (CFEqual(d->keys[i], k)) return d->vals[i];
    return NULL;
}
static void CFDictionarySetValue(CFMutableDictionaryRef d, const void *k, const void *v) {
    assert(d != NULL && k != NULL);
    for (size_t i = 0; i < d->cnt; i++) {
        if (CFEqual(d->keys[i], k)) {
            if (d->retain_vals) { CFRetain(v); CFRelease(d->vals[i]); }
            d->vals[i] = (void *)v;
            return;
        }
    }
    if (d->cnt == d->cap) {
        d->cap = d->cap ? d->cap * 2 : 8;
        d->keys = realloc(d->keys, d->cap * sizeof(*d->keys));
        d->vals = realloc(d->vals, d->cap * sizeof(*d->vals));
    }
    d->keys[d->cnt] = (CFStringRef)CFRetain(k);
    d->vals[d->cnt] = d->retain_vals ? (void *)CFRetain(v) : (void *)v;
    d->cnt++;
}
static void CFDictionaryRemoveValue(CFMutableDictionaryRef d, const void *k) {
    for (size_t i = 0; i < d->cnt; i++) {
        if (CFEqual(d->keys[i], k)) {
            CFRelease(d->keys[i]);
            if (d->retain_vals) CFRelease(d->vals[i]);
            d->keys[i] = d->keys[--d->cnt];
            d->vals[i] = d->vals[d->cnt];
            return;
        }
    }
}
static void CFDictionaryApplyFunction(CFDictionaryRef d, void (*fn)(const void *, const void *, void *), void *ctx) {
    for (size_t i = 0; i < d->cnt; i++) fn(d->keys[i], d->vals[i], ctx);
}
static Boolean _CFPreferencesDomainSynchronize(CFPreferencesDomainRef dm) { (void)dm; return true; }
static CFURLRef _CFPreferencesURLForStandardDomain(CFStringRef dom, CFStringRef u, CFStringRef h, CFStringRef container) {
    (void)container;
    char buf[256];
    snprintf(buf, sizeof(buf), "%s|%s|%s", u->s, h->s, dom->s);
    return (CFURLRef)mk_str(buf);
}
static CFPreferencesDomainRef _CFPreferencesDomainCreate(CFURLRef url, const void *cb) {
    (void)cb;
    if (g_fail_domain_create) return NULL;
    g_domain_creates++;
    MockDomain *dm = calloc(1, sizeof(*dm));
    dm->tag = TAG_DOMAIN; dm->rc = 1; dm->id = strdup(((MockStr *)url)->s);
    g_live_domains++;
    return dm;
}
static void _CFPreferencesDomainSetIsWorldReadable(CFPreferencesDomainRef dm, Boolean w) { dm->world = w; }
static CFMutableArrayRef mk_arr(void) {
    MockArray *a = calloc(1, sizeof(*a)); a->tag = TAG_ARR; a->rc = 1; return a;
}
static void CFArrayAppendValue(CFMutableArrayRef a, const void *v) {
    if (a->cnt == a->cap) { a->cap = a->cap ? a->cap * 2 : 4; a->items = realloc(a->items, a->cap * sizeof(void *)); }
    a->items[a->cnt++] = (void *)v;
}
static Boolean _CFApplicationPreferencesContainsDomainNoLock(_CFApplicationPreferences *self, CFPreferencesDomainRef dm) {
    for (size_t i = 0; i < self->_search->cnt; i++) if (self->_search->items[i] == dm) return true;
    return false;
}
static _CFApplicationPreferences *_CFApplicationPreferencesCreateWithUser(CFStringRef u, CFStringRef app) {
    (void)u;
    if (g_fail_create_user) return NULL;
    _CFApplicationPreferences *p = calloc(1, sizeof(*p));
    p->_appName = (CFStringRef)CFRetain(app);
    p->_search = mk_arr();
    g_live_appprefs++;
    return p;
}
static void (*g_hook_set_search)(_CFApplicationPreferences *) = NULL;
static void _CFApplicationPreferencesSetStandardSearchList(_CFApplicationPreferences *p) {
    if (g_hook_set_search) g_hook_set_search(p);
}
static void updateDictRep(_CFApplicationPreferences *self) {
    if (self->_dictRep) { CFRelease(self->_dictRep); self->_dictRep = NULL; }
}
static CFPreferencesDomainRef g_reg_domain = NULL;
static CFPreferencesDomainRef __CFRegistrationDomainIfExists(void) { return g_reg_domain; }
static Boolean __CFAppNameIsCurrentApplication(CFStringRef appName, CFStringRef currentName);
static CFLock_t __CFApplicationPreferencesLock = CFLockInit;
static CFMutableDictionaryRef __CFStandardUserPreferences = NULL;
static Boolean _CFSynchronizeDomainCache(void);
