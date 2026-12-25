#include "mock.h"
#undef malloc
#undef calloc
#undef free
static void arr_reserve(struct MockObj *o, CFIndex need) {
    if (need <= o->cap) return;
    if (o->cap > 0) g_array_grows++;
    CFIndex nc = o->cap ? o->cap : 8;
    while (nc < need) nc *= 2;
    o->items = (const void **)realloc(o->items, (size_t)nc * sizeof(const void *));
    o->cap = nc;
    g_ht_allocs++;
}
CFMutableArrayRef CFArrayCreateMutable(CFAllocatorRef a, CFIndex cap, const CFArrayCallBacks *cb) {
    (void)a; (void)cb;
    long seq = g_array_seq++;
    if (g_oom_array_at >= 0 && seq == g_oom_array_at) return NULL;
    g_array_creates++;
    struct MockObj *o = mock_obj_new(TY_ARRAY, true);
    if (cap > 0) arr_reserve(o, cap);
    return o;
}
CFArrayRef __CFArrayCreateTransfer(CFAllocatorRef a, const void **vals, CFIndex n) {
    (void)a;
    struct MockObj *o = mock_obj_new(TY_ARRAY, false);
    if (n > 0) {
        o->items = (const void **)malloc((size_t)n * sizeof(const void *));
        memcpy(o->items, vals, (size_t)n * sizeof(const void *));
    }
    o->len = o->cap = n;
    return o;
}
CFArrayRef CFArrayCreate(CFAllocatorRef a, const void **vals, CFIndex n, const CFArrayCallBacks *cb) {
    (void)cb;
    for (CFIndex i = 0; i < n; i++) CFRetain(vals[i]);
    return __CFArrayCreateTransfer(a, vals, n);
}
CFArrayRef CFArrayCreateCopy(CFAllocatorRef a, CFArrayRef src) { return CFArrayCreate(a, src->items, src->len, NULL); }
CFIndex CFArrayGetCount(CFArrayRef arr) { return arr->len; }
const void *CFArrayGetValueAtIndex(CFArrayRef arr, CFIndex idx) { return arr->items[idx]; }
void CFArrayGetValues(CFArrayRef arr, CFRange r, const void **vals) { if (r.length > 0) memcpy(vals, arr->items + r.location, (size_t)r.length * sizeof(const void *)); }
void CFArrayAppendValue(CFMutableArrayRef arr, const void *v) { arr_reserve(arr, arr->len + 1); arr->items[arr->len++] = CFRetain(v); }
void CFArrayReplaceValues(CFMutableArrayRef arr, CFRange r, const void **vals, CFIndex n) {
    (void)r;
    arr_reserve(arr, arr->len + n);
    for (CFIndex i = 0; i < n; i++) arr->items[arr->len++] = CFRetain(vals[i]);
}
void _CFArraySetCapacity(CFMutableArrayRef arr, CFIndex cap) { arr_reserve(arr, cap); }

static size_t next_pow2(size_t n) { size_t p = 8; while (p < n) p <<= 1; return p; }
static uint64_t ht_hash(struct MockObj *o, const void *k) { return o->retain_keys ? CFHash(k) : mock_hash_bytes(&k, sizeof(k)); }
static bool ht_eq(struct MockObj *o, const void *a, const void *b) { return o->retain_keys ? CFEqual(a, b) : (a == b); }
static void ht_grow(struct MockObj *o, size_t target_cap) {
    size_t ns = next_pow2(target_cap * 2);
    if (ns <= o->nslots) return;
    if (o->nslots > 0) g_rehashes++;
    g_ht_allocs++;
    MockSlot *old = o->slots;
    size_t on = o->nslots;
    o->slots = (MockSlot *)calloc(ns, sizeof(MockSlot));
    o->nslots = ns; o->tomb = 0;
    for (size_t i = 0; i < on; i++) {
        if (old[i].state != 1) continue;
        size_t idx = (size_t)ht_hash(o, old[i].key) & (ns - 1);
        while (o->slots[idx].state == 1) { g_hash_probes++; idx = (idx + 1) & (ns - 1); }
        o->slots[idx] = old[i];
    }
    free(old);
}
static MockSlot *ht_find(struct MockObj *o, const void *k, bool for_insert) {
    if (o->nslots == 0) { if (!for_insert) return NULL; ht_grow(o, 4); }
    else if (for_insert && (o->used + o->tomb + 1) * 2 >= o->nslots) ht_grow(o, o->used + 1);
    size_t idx = (size_t)ht_hash(o, k) & (o->nslots - 1);
    MockSlot *first_tomb = NULL;
    for (;;) {
        g_hash_probes++;
        MockSlot *s = &o->slots[idx];
        if (s->state == 0) return for_insert ? (first_tomb ? first_tomb : s) : NULL;
        if (s->state == 1 && ht_eq(o, s->key, k)) return s;
        if (s->state == 2 && !first_tomb) first_tomb = s;
        idx = (idx + 1) & (o->nslots - 1);
    }
}
CFMutableDictionaryRef CFDictionaryCreateMutable(CFAllocatorRef a, CFIndex cap, const CFDictionaryKeyCallBacks *kcb, const CFDictionaryValueCallBacks *vcb) {
    (void)a;
    long seq = g_dict_seq++;
    if (g_oom_dict_at >= 0 && seq == g_oom_dict_at) return NULL;
    g_dict_creates++;
    struct MockObj *o = mock_obj_new(TY_DICT, true);
    o->retain_keys = kcb && kcb->retain != NULL;
    o->retain_vals = vcb && vcb->retain != NULL;
    if (cap > 0) ht_grow(o, (size_t)cap);
    return o;
}
CFDictionaryRef __CFDictionaryCreateTransfer(CFAllocatorRef a, const void **keys, const void **vals, CFIndex n) {
    CFMutableDictionaryRef d = CFDictionaryCreateMutable(a, n, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    for (CFIndex i = 0; i < n; i++) {
        MockSlot *s = ht_find(d, keys[i], true);
        if (s->state == 1) { CFRelease(keys[i]); CFRelease(s->val); s->val = vals[i]; }
        else { if (s->state == 2) d->tomb--; s->key = keys[i]; s->val = vals[i]; s->state = 1; d->used++; }
    }
    d->is_mutable = false;
    return d;
}
CFDictionaryRef CFDictionaryCreate(CFAllocatorRef a, const void **keys, const void **vals, CFIndex n, const CFDictionaryKeyCallBacks *kcb, const CFDictionaryValueCallBacks *vcb) {
    (void)kcb; (void)vcb;
    for (CFIndex i = 0; i < n; i++) { CFRetain(keys[i]); CFRetain(vals[i]); }
    return __CFDictionaryCreateTransfer(a, keys, vals, n);
}
CFDictionaryRef CFDictionaryCreateCopy(CFAllocatorRef a, CFDictionaryRef src) {
    CFMutableDictionaryRef d = CFDictionaryCreateMutable(a, (CFIndex)src->used, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    for (size_t i = 0; i < src->nslots; i++) if (src->slots[i].state == 1) CFDictionarySetValue(d, src->slots[i].key, src->slots[i].val);
    d->is_mutable = false; return d;
}
CFIndex CFDictionaryGetCount(CFDictionaryRef d) { return (CFIndex)d->used; }
const void *CFDictionaryGetValue(CFDictionaryRef d, const void *k) { MockSlot *s = ht_find(d, k, false); return s ? s->val : NULL; }
void CFDictionaryGetKeysAndValues(CFDictionaryRef d, const void **ks, const void **vs) {
    size_t j = 0;
    for (size_t i = 0; i < d->nslots; i++) if (d->slots[i].state == 1) { if (ks) ks[j] = d->slots[i].key; if (vs) vs[j] = d->slots[i].val; j++; }
}
void CFDictionarySetValue(CFMutableDictionaryRef d, const void *k, const void *v) {
    MockSlot *s = ht_find(d, k, true);
    if (s->state == 1) { if (d->retain_vals) { CFRetain(v); CFRelease(s->val); } s->val = v; }
    else { if (s->state == 2) d->tomb--; s->key = d->retain_keys ? CFRetain(k) : k; s->val = d->retain_vals ? CFRetain(v) : v; s->state = 1; d->used++; }
}
void CFDictionaryAddValue(CFMutableDictionaryRef d, const void *k, const void *v) {
    MockSlot *s = ht_find(d, k, true);
    if (s->state == 1) return;
    if (s->state == 2) d->tomb--;
    s->key = d->retain_keys ? CFRetain(k) : k; s->val = d->retain_vals ? CFRetain(v) : v; s->state = 1; d->used++;
}
void _CFDictionarySetCapacity(CFMutableDictionaryRef d, CFIndex cap) { if (cap > 0) ht_grow(d, (size_t)cap); }

CFMutableSetRef CFSetCreateMutable(CFAllocatorRef a, CFIndex cap, const CFSetCallBacks *cb) {
    (void)a;
    long seq = g_set_seq++;
    if (g_oom_set_at >= 0 && seq == g_oom_set_at) return NULL;
    g_set_creates++;
    struct MockObj *o = mock_obj_new(TY_SET, true);
    o->retain_keys = cb && cb->retain != NULL;
    if (cap > 0) ht_grow(o, (size_t)cap);
    return o;
}
CFSetRef __CFSetCreateTransfer(CFAllocatorRef a, const void **vals, CFIndex n) {
    CFMutableSetRef s = CFSetCreateMutable(a, n, &kCFTypeSetCallBacks);
    for (CFIndex i = 0; i < n; i++) {
        MockSlot *sl = ht_find(s, vals[i], true);
        if (sl->state == 1) CFRelease(vals[i]);
        else { if (sl->state == 2) s->tomb--; sl->key = vals[i]; sl->val = vals[i]; sl->state = 1; s->used++; }
    }
    s->is_mutable = false; return s;
}
CFSetRef CFSetCreate(CFAllocatorRef a, const void **vals, CFIndex n, const CFSetCallBacks *cb) {
    (void)cb; for (CFIndex i = 0; i < n; i++) CFRetain(vals[i]); return __CFSetCreateTransfer(a, vals, n);
}
CFIndex CFSetGetCount(CFSetRef s) { return (CFIndex)s->used; }
Boolean CFSetContainsValue(CFSetRef s, const void *v) { return ht_find(s, v, false) != NULL; }
const void *CFSetGetValue(CFSetRef s, const void *v) { MockSlot *sl = ht_find(s, v, false); return sl ? sl->key : NULL; }
void CFSetGetValues(CFSetRef s, const void **vs) {
    size_t j = 0; for (size_t i = 0; i < s->nslots; i++) if (s->slots[i].state == 1) vs[j++] = s->slots[i].key;
}
void CFSetAddValue(CFMutableSetRef s, const void *v) {
    MockSlot *sl = ht_find(s, v, true);
    if (sl->state == 1) return;
    if (sl->state == 2) s->tomb--;
    sl->key = s->retain_keys ? CFRetain(v) : v; sl->val = sl->key; sl->state = 1; s->used++;
}
void CFSetRemoveValue(CFMutableSetRef s, const void *v) {
    MockSlot *sl = ht_find(s, v, false);
    if (!sl) return;
    if (s->retain_keys) CFRelease(sl->key);
    sl->state = 2; s->used--; s->tomb++;
}
void _CFSetSetCapacity(CFMutableSetRef s, CFIndex cap) { if (cap > 0) ht_grow(s, (size_t)cap); }

CFIndex CFWriteStreamWrite(CFWriteStreamRef s, const UInt8 *b, CFIndex n) { (void)s; (void)b; return n; }
CFErrorRef CFWriteStreamCopyError(CFWriteStreamRef s) { (void)s; return NULL; }
CFErrorRef __CFPropertyListCreateError(CFIndex code, CFStringRef desc, ...) {
    (void)code; (void)desc; return (CFErrorRef)mock_obj_new(TY_ERR, false);
}
void __CFPropertyListCreateSplitKeypaths(CFAllocatorRef a, CFSetRef cur, CFSetRef *t, CFSetRef *n) {
    (void)a; (void)cur; *t = NULL; *n = NULL;
}
