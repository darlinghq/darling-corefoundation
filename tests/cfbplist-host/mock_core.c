#include "mock.h"

#undef malloc
#undef calloc
#undef free

long g_malloc_calls, g_calloc_calls, g_alloc_live;
long g_cfalloc_calls, g_cfalloc_live;
long g_cf_live, g_dict_creates, g_set_creates, g_array_creates;
long g_hash_probes, g_rehashes, g_array_grows, g_ht_allocs;
long g_oom_malloc_at = -1, g_oom_calloc_at = -1, g_oom_cfalloc_at = -1;
long g_oom_array_at = -1, g_oom_dict_at = -1, g_oom_set_at = -1;
long g_malloc_seq, g_calloc_seq, g_cfalloc_seq;
long g_array_seq, g_dict_seq, g_set_seq;
long g_uid_type_id = TY_UID;

static struct MockObj g_true_obj = { {0}, TY_BOOL, 1000000, false, false, false, NULL, NULL, 0, 0, false, 0, 1, 0, 0, NULL, NULL, 0, 0, 0 };
static struct MockObj g_false_obj = { {0}, TY_BOOL, 1000000, false, false, false, NULL, NULL, 0, 0, false, 0, 0, 0, 0, NULL, NULL, 0, 0, 0 };
static struct MockObj g_null_obj = { {0}, TY_NULL, 1000000, false, false, false, NULL, NULL, 0, 0, false, 0, 0, 0, 0, NULL, NULL, 0, 0, 0 };
CFBooleanRef kCFBooleanTrue = &g_true_obj;
CFBooleanRef kCFBooleanFalse = &g_false_obj;
CFNullRef kCFNull = &g_null_obj;

const CFDictionaryKeyCallBacks kCFTypeDictionaryKeyCallBacks = { 0, __CFTypeCollectionRetain, __CFTypeCollectionRelease, NULL, CFEqual, CFHash };
const CFDictionaryValueCallBacks kCFTypeDictionaryValueCallBacks = { 0, __CFTypeCollectionRetain, __CFTypeCollectionRelease, NULL, CFEqual };
const CFSetCallBacks kCFTypeSetCallBacks = { 0, __CFTypeCollectionRetain, __CFTypeCollectionRelease, NULL, CFEqual, CFHash };
const CFArrayCallBacks kCFTypeArrayCallBacks = { 0, __CFTypeCollectionRetain, __CFTypeCollectionRelease, NULL, CFEqual };

void mock_reset_stats(void) {
    g_malloc_calls = g_calloc_calls = g_cfalloc_calls = 0;
    g_dict_creates = g_set_creates = g_array_creates = 0;
    g_hash_probes = g_rehashes = g_array_grows = g_ht_allocs = 0;
    g_malloc_seq = g_calloc_seq = g_cfalloc_seq = 0;
    g_array_seq = g_dict_seq = g_set_seq = 0;
}
void mock_reset_oom(void) {
    g_oom_malloc_at = g_oom_calloc_at = g_oom_cfalloc_at = -1;
    g_oom_array_at = g_oom_dict_at = g_oom_set_at = -1;
}

void *mock_malloc(size_t n) {
    long seq = g_malloc_seq++;
    if (g_oom_malloc_at >= 0 && seq == g_oom_malloc_at) return NULL;
    void *p = malloc(n ? n : 1);
    if (p) { g_malloc_calls++; g_alloc_live++; }
    return p;
}
void *mock_calloc(size_t c, size_t n) {
    long seq = g_calloc_seq++;
    if (g_oom_calloc_at >= 0 && seq == g_oom_calloc_at) return NULL;
    void *p = calloc(c ? c : 1, n ? n : 1);
    if (p) { g_calloc_calls++; g_alloc_live++; }
    return p;
}
void mock_free(void *p) { if (p) { g_alloc_live--; free(p); } }
void *mock_realloc(void *p, size_t n) { return realloc(p, n ? n : 1); }

void *CFAllocatorAllocate(CFAllocatorRef a, CFIndex n, CFOptionFlags h) {
    (void)a; (void)h;
    long seq = g_cfalloc_seq++;
    if (g_oom_cfalloc_at >= 0 && seq == g_oom_cfalloc_at) return NULL;
    void *p = malloc(n > 0 ? (size_t)n : 1);
    if (p) { g_cfalloc_calls++; g_cfalloc_live++; }
    return p;
}
void CFAllocatorDeallocate(CFAllocatorRef a, void *p) { (void)a; if (p) { g_cfalloc_live--; free(p); } }

struct MockObj *mock_obj_new(CFTypeID ty, bool mut) {
    struct MockObj *o = (struct MockObj *)calloc(1, sizeof(*o));
    if (!o) return NULL;
    o->type = ty; o->rc = 1; o->is_mutable = mut; g_cf_live++;
    return o;
}
CFTypeRef CFRetain(CFTypeRef cf) {
    if (!cf) return NULL;
    struct MockObj *o = (struct MockObj *)cf;
    if (o != &g_true_obj && o != &g_false_obj && o != &g_null_obj) o->rc++;
    return cf;
}
void CFRelease(CFTypeRef cf) {
    if (!cf) return;
    struct MockObj *o = (struct MockObj *)cf;
    if (o == &g_true_obj || o == &g_false_obj || o == &g_null_obj) return;
    if (--o->rc > 0) return;
    assert(o->rc == 0);
    if (o->bytes) free(o->bytes);
    if (o->uchars) free(o->uchars);
    if (o->type == TY_ARRAY && o->items) {
        for (CFIndex i = 0; i < o->len; i++) CFRelease(o->items[i]);
        free(o->items);
    }
    if ((o->type == TY_DICT || o->type == TY_SET) && o->slots) {
        for (size_t i = 0; i < o->nslots; i++) {
            if (o->slots[i].state == 1) {
                if (o->retain_keys) CFRelease(o->slots[i].key);
                if (o->type == TY_DICT && o->retain_vals) CFRelease(o->slots[i].val);
            }
        }
        free(o->slots);
    }
    g_cf_live--;
    free(o);
}
CFTypeID CFGetTypeID(CFTypeRef cf) { return cf ? ((struct MockObj *)cf)->type : 0; }
CFAllocatorRef CFGetAllocator(CFTypeRef cf) { (void)cf; return kCFAllocatorSystemDefault; }
CFTypeRef __CFTypeCollectionRetain(CFAllocatorRef a, CFTypeRef cf) { (void)a; return CFRetain(cf); }
void __CFTypeCollectionRelease(CFAllocatorRef a, CFTypeRef cf) { (void)a; CFRelease(cf); }
void dispatch_once(dispatch_once_t *pred, void (^block)(void)) {
    if (*pred != 1) { *pred = 1; block(); }
}

CFTypeID CFStringGetTypeID(void) { return TY_STR; }
CFTypeID CFDataGetTypeID(void) { return TY_DATA; }
CFTypeID CFNumberGetTypeID(void) { return TY_NUM; }
CFTypeID CFBooleanGetTypeID(void) { return TY_BOOL; }
CFTypeID CFDateGetTypeID(void) { return TY_DATE; }
CFTypeID CFDictionaryGetTypeID(void) { return TY_DICT; }
CFTypeID CFArrayGetTypeID(void) { return TY_ARRAY; }
CFTypeID CFSetGetTypeID(void) { return TY_SET; }
CFTypeID CFNullGetTypeID(void) { return TY_NULL; }
CFTypeID CFUUIDGetTypeID(void) { return TY_UUID; }
CFTypeID CFURLGetTypeID(void) { return TY_URL; }
CFTypeID _CFRuntimeRegisterClass(const CFRuntimeClass *cls) { (void)cls; return TY_UID; }
void *_CFRuntimeCreateInstance(CFAllocatorRef a, CFTypeID tid, CFIndex extra, void *cat) {
    (void)a; (void)cat;
    size_t sz = sizeof(CFRuntimeBase) + (size_t)extra;
    struct MockObj *o = mock_obj_new(tid, false);
    if (!o) return NULL;
    if (sz > sizeof(CFRuntimeBase)) o->u64 = 0;
    return o;
}

uint64_t mock_hash_bytes(const void *p, size_t n) {
    const uint8_t *b = (const uint8_t *)p;
    uint64_t h = 1469598103934665603ULL;
    for (size_t i = 0; i < n; i++) { h ^= b[i]; h *= 1099511628211ULL; }
    return h;
}
CFHashCode CFHash(CFTypeRef cf) {
    if (!cf) return 0;
    const struct MockObj *o = (const struct MockObj *)cf;
    if (o->type == TY_STR) {
        uint64_t h = 1469598103934665603ULL;
        for (CFIndex i = 0; i < o->len; i++) {
            uint16_t c = o->is_utf16 ? o->uchars[i] : o->bytes[i];
            h ^= c; h *= 1099511628211ULL;
        }
        return (CFHashCode)h;
    }
    if (o->type == TY_DATE) {
        uint64_t bits; memcpy(&bits, &o->f64, 8);
        return (CFHashCode)mock_hash_bytes(&bits, 8);
    }
    if (o->type == TY_DATA) return (CFHashCode)mock_hash_bytes(o->bytes, (size_t)o->len);
    if (o->type == TY_NUM) return (CFHashCode)(o->u64 ^ (uint64_t)(o->num_type * 2654435761U));
    return (CFHashCode)((uintptr_t)cf >> 3);
}
Boolean CFEqual(CFTypeRef a, CFTypeRef b) {
    if (a == b) return true;
    if (!a || !b) return false;
    const struct MockObj *x = (const struct MockObj *)a, *y = (const struct MockObj *)b;
    if (x->type != y->type) return false;
    if (x->type == TY_STR) {
        if (x->len != y->len) return false;
        for (CFIndex i = 0; i < x->len; i++) {
            UniChar cx = x->is_utf16 ? x->uchars[i] : x->bytes[i];
            UniChar cy = y->is_utf16 ? y->uchars[i] : y->bytes[i];
            if (cx != cy) return false;
        }
        return true;
    }
    if (x->type == TY_DATA) return x->len == y->len && (x->len == 0 || memcmp(x->bytes, y->bytes, (size_t)x->len) == 0);
    if (x->type == TY_NUM) return x->num_type == y->num_type && x->u64 == y->u64;
    if (x->type == TY_DATE) return x->f64 == y->f64;
    if (x->type == TY_ARRAY) {
        if (x->len != y->len) return false;
        for (CFIndex i = 0; i < x->len; i++) if (!CFEqual(x->items[i], y->items[i])) return false;
        return true;
    }
    if (x->type == TY_DICT) {
        if (x->used != y->used) return false;
        for (size_t i = 0; i < x->nslots; i++) {
            if (x->slots[i].state != 1) continue;
            const void *yv = CFDictionaryGetValue((CFDictionaryRef)y, x->slots[i].key);
            if (!yv || !CFEqual(x->slots[i].val, yv)) return false;
        }
        return true;
    }
    if (x->type == TY_SET) {
        if (x->used != y->used) return false;
        for (size_t i = 0; i < x->nslots; i++) {
            if (x->slots[i].state == 1 && !CFSetContainsValue((CFSetRef)y, x->slots[i].key)) return false;
        }
        return true;
    }
    return false;
}

static struct MockObj *g_lits[32];
static int g_nlit = 0;
CFStringRef mock_cfstr_lit(const char *s) {
    for (int i = 0; i < g_nlit; i++) {
        if ((CFIndex)strlen(s) == g_lits[i]->len && memcmp(g_lits[i]->bytes, s, (size_t)g_lits[i]->len) == 0)
            return g_lits[i];
    }
    struct MockObj *o = (struct MockObj *)CFStringCreateWithBytes(0, (const UInt8 *)s, (CFIndex)strlen(s), kCFStringEncodingASCII, false);
    o->rc = 1000000; g_cf_live--;
    if (g_nlit < 32) g_lits[g_nlit++] = o;
    return o;
}
CFIndex CFStringGetLength(CFStringRef s) { return s->len; }
CFIndex CFStringGetBytes(CFStringRef s, CFRange r, CFStringEncoding enc, UInt8 loss, Boolean ext, UInt8 *buf, CFIndex max, CFIndex *used) {
    (void)enc; (void)loss; (void)ext;
    CFIndex out = 0;
    for (CFIndex i = 0; i < r.length; i++) {
        UniChar c = s->is_utf16 ? s->uchars[r.location + i] : s->bytes[r.location + i];
        if (c > 0x7f) break;
        if (out < max) buf[out] = (uint8_t)c;
        out++;
    }
    if (used) *used = out;
    return out;
}
void CFStringGetCharacters(CFStringRef s, CFRange r, UniChar *buf) {
    for (CFIndex i = 0; i < r.length; i++)
        buf[i] = s->is_utf16 ? s->uchars[r.location + i] : s->bytes[r.location + i];
}
CFStringRef CFStringCreateWithBytes(CFAllocatorRef a, const UInt8 *b, CFIndex n, CFStringEncoding e, Boolean ext) {
    (void)a; (void)e; (void)ext;
    struct MockObj *o = mock_obj_new(TY_STR, false);
    if (!o) return NULL;
    o->len = n; o->is_utf16 = false;
    o->bytes = (uint8_t *)malloc((size_t)n + 1);
    if (n > 0) memcpy(o->bytes, b, (size_t)n);
    o->bytes[n] = 0;
    return o;
}
CFStringRef CFStringCreateWithCharacters(CFAllocatorRef a, const UniChar *u, CFIndex n) {
    (void)a;
    struct MockObj *o = mock_obj_new(TY_STR, false);
    if (!o) return NULL;
    o->len = n; o->is_utf16 = true;
    o->uchars = (UniChar *)malloc(((size_t)n + 1) * sizeof(UniChar));
    if (n > 0) memcpy(o->uchars, u, (size_t)n * sizeof(UniChar));
    o->uchars[n] = 0;
    return o;
}
CFMutableStringRef CFStringCreateMutableCopy(CFAllocatorRef a, CFIndex max, CFStringRef s) {
    (void)max;
    struct MockObj *o = s->is_utf16
        ? (struct MockObj *)CFStringCreateWithCharacters(a, s->uchars, s->len)
        : (struct MockObj *)CFStringCreateWithBytes(a, s->bytes, s->len, kCFStringEncodingASCII, false);
    if (o) o->is_mutable = true;
    return o;
}
const char *CFStringGetCStringPtr(CFStringRef s, CFStringEncoding e) { (void)e; return s->is_utf16 ? NULL : (const char *)s->bytes; }
Boolean CFStringGetCString(CFStringRef s, char *buf, CFIndex sz, CFStringEncoding e) {
    (void)e;
    if (s->is_utf16 || s->len + 1 > sz) return false;
    memcpy(buf, s->bytes, (size_t)s->len + 1);
    return true;
}
CFComparisonResult CFStringCompare(CFStringRef a, CFStringRef b, CFOptionFlags o) { (void)o; return CFEqual(a, b) ? 0 : 1; }
SInt32 CFStringGetIntValue(CFStringRef s) { return s->is_utf16 ? 0 : (SInt32)strtol((const char *)s->bytes, NULL, 10); }
CFStringRef CFStringCreateWithFormat(CFAllocatorRef a, CFDictionaryRef o, CFStringRef fmt, ...) { (void)a; (void)o; return (CFStringRef)CFRetain(fmt); }

CFDataRef CFDataCreate(CFAllocatorRef a, const UInt8 *b, CFIndex n) {
    (void)a;
    struct MockObj *o = mock_obj_new(TY_DATA, false);
    if (!o) return NULL;
    o->len = n; o->cap = n;
    o->bytes = n > 0 ? (uint8_t *)malloc((size_t)n) : NULL;
    if (n > 0) memcpy(o->bytes, b, (size_t)n);
    return o;
}
CFMutableDataRef CFDataCreateMutable(CFAllocatorRef a, CFIndex cap) {
    (void)a;
    struct MockObj *o = mock_obj_new(TY_DATA, true);
    if (!o) return NULL;
    o->cap = cap;
    o->bytes = cap > 0 ? (uint8_t *)malloc((size_t)cap) : NULL;
    return o;
}
void CFDataAppendBytes(CFMutableDataRef d, const UInt8 *b, CFIndex n) {
    if (n <= 0) return;
    if (d->len + n > d->cap) {
        CFIndex nc = d->cap ? d->cap * 2 : 64;
        while (nc < d->len + n) nc *= 2;
        d->bytes = (uint8_t *)realloc(d->bytes, (size_t)nc);
        d->cap = nc;
    }
    memcpy(d->bytes + d->len, b, (size_t)n);
    d->len += n;
}
const UInt8 *CFDataGetBytePtr(CFDataRef d) { return d->bytes ? d->bytes : (const UInt8 *)""; }
CFIndex CFDataGetLength(CFDataRef d) { return d->len; }

CFNumberRef CFNumberCreate(CFAllocatorRef a, CFNumberType t, const void *v) {
    (void)a;
    struct MockObj *o = mock_obj_new(TY_NUM, false);
    if (!o) return NULL;
    o->num_type = t;
    if (t == kCFNumberFloat32Type) { memcpy(&o->f32, v, 4); memcpy(&o->u64, v, 4); }
    else if (t == kCFNumberFloat64Type) { memcpy(&o->f64, v, 8); memcpy(&o->u64, v, 8); }
    else if (t == 17) { struct { int64_t h; uint64_t l; } s; memcpy(&s, v, 16); o->u64 = s.l; }
    else memcpy(&o->u64, v, 8);
    return o;
}
Boolean CFNumberIsFloatType(CFNumberRef n) { return n->num_type == kCFNumberFloat32Type || n->num_type == kCFNumberFloat64Type; }
CFIndex CFNumberGetByteSize(CFNumberRef n) { return n->num_type == kCFNumberFloat32Type ? 4 : 8; }
Boolean CFNumberGetValue(CFNumberRef n, CFNumberType t, void *v) {
    if (t == kCFNumberFloat32Type) memcpy(v, &n->f32, 4);
    else if (t == kCFNumberFloat64Type) memcpy(v, &n->f64, 8);
    else if (t == 17) { struct { int64_t h; uint64_t l; } s = { 0, n->u64 }; memcpy(v, &s, 16); }
    else memcpy(v, &n->u64, 8);
    return true;
}
CFNumberType _CFNumberGetType2(CFNumberRef n) { return n->num_type; }
CFDateRef CFDateCreate(CFAllocatorRef a, CFAbsoluteTime t) { (void)a; struct MockObj *o = mock_obj_new(TY_DATE, false); o->f64 = t; return o; }
CFAbsoluteTime CFDateGetAbsoluteTime(CFDateRef d) { return d->f64; }
Boolean CFBooleanGetValue(CFBooleanRef b) { return b == kCFBooleanTrue; }

