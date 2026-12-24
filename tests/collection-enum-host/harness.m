/*
 * Copyright (C) 2026 Cristian Magherusan-Stanciu
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Host unit tests for NSSet/NSDictionary/__NSCFDictionary enumeration and allKeys/allValues.
#include "mock.h"

struct enum_ctx {
    NSUInteger seen, stop_at;
    id first;
    id *expect_k, *expect_v;
    int mismatch;
    id mutate_target;
    BOOL stop_on_mutate;
};

static int arrays_match(NSArray *a, id *expect, NSUInteger n)
{
    if ([a count] != n) return 0;
    for (NSUInteger i = 0; i < n; i++) {
        if ([a objectAtIndex:i] != expect[i]) return 0;
    }
    return 1;
}

int main(void)
{
    (void)NSMallocException;
    (void)NSInvalidArgumentException;
    enum { MAXN = 150 };
    id keys[MAXN], vals[MAXN];
    for (int i = 0; i < MAXN; i++) {
        keys[i] = [[NSString alloc] init];
        vals[i] = [[NSString alloc] init];
    }

    // NSSet enumeration fast path + reverse + concurrent
    NSSet *empty_s = [NSSet setWithItems:NULL count:0];
    NSSet *big_s = [NSSet setWithItems:keys count:MAXN];
    struct enum_ctx c = { 0, 0, nil, keys, vals, 0, nil, NO }, *cp = &c;
    g_set_allobjects_calls = 0;
    [empty_s enumerateObjectsWithOptions:0 usingBlock:^(id o, BOOL *s) { (void)o; (void)s; cp->seen++; }];
    [big_s enumerateObjectsWithOptions:0 usingBlock:^(id o, BOOL *s) {
        (void)s;
        if (o != cp->expect_k[cp->seen]) cp->mismatch = 1;
        cp->seen++;
    }];
    check("NSSet enum 0+150 exact no allObjects", c.seen == MAXN && !c.mismatch && g_set_allobjects_calls == 0);
    c.seen = 0; c.stop_at = 7;
    [big_s enumerateObjectsWithOptions:0 usingBlock:^(id o, BOOL *s) {
        (void)o; cp->seen++; if (cp->seen == cp->stop_at) *s = YES;
    }];
    check("NSSet enum stop early", c.seen == 7 && g_set_allobjects_calls == 0);
    c.seen = 0; c.first = nil; g_set_allobjects_calls = 0;
    [big_s enumerateObjectsWithOptions:NSEnumerationReverse usingBlock:^(id o, BOOL *s) {
        (void)s; if (cp->seen == 0) cp->first = o; cp->seen++;
    }];
    check("NSSet enum reverse fallback", c.seen == MAXN && c.first == keys[MAXN - 1] && g_set_allobjects_calls == 1);
    c.seen = 0; g_set_allobjects_calls = 0;
    [big_s enumerateObjectsWithOptions:NSEnumerationConcurrent usingBlock:^(id o, BOOL *s) {
        (void)o; (void)s; cp->seen++;
    }];
    check("NSSet enum concurrent fallback", c.seen == MAXN && g_set_allobjects_calls == 1);

    // PrimitiveDict inherits real NSDictionary countByEnumeratingWithState: (no recursion cycle)
    const NSUInteger bounds[] = { 0, 1, 63, 64, 65, 127, 128, 129, 150 };
    int prim_ok = 1, prim_alloc_ok = 1, cf_ok = 1, cf_alloc_ok = 1;
    for (size_t bi = 0; bi < sizeof(bounds) / sizeof(bounds[0]); bi++) {
        NSUInteger n = bounds[bi];
        PrimitiveDict *pd = (PrimitiveDict *)[PrimitiveDict dictWithKeys:keys vals:vals count:n];
        g_marray_allocs = 0;
        NSArray *pk = [pd allKeys];
        NSArray *pv = [pd allValues];
        if (!arrays_match(pk, keys, n) || !arrays_match(pv, vals, n)) prim_ok = 0;
        if (g_marray_allocs != 0) prim_alloc_ok = 0;

        c.seen = 0; c.mismatch = 0; g_marray_allocs = 0;
        [pd enumerateKeysAndObjectsWithOptions:0 usingBlock:^(id k, id v, BOOL *s) {
            (void)s;
            if (k != cp->expect_k[cp->seen] || v != cp->expect_v[cp->seen]) cp->mismatch = 1;
            cp->seen++;
        }];
        if (c.seen != n || c.mismatch || g_marray_allocs != 0) prim_ok = 0;

        __NSCFDictionary *cf = (__NSCFDictionary *)[__NSCFDictionary dictWithKeys:keys vals:vals count:n];
        g_marray_allocs = g_enum_allocs = g_cf_kv_calls = 0; g_cf_kv_null_ok = 1;
        NSArray *ck = [cf allKeys];
        NSArray *cv = [cf allValues];
        if (!arrays_match(ck, keys, n) || !arrays_match(cv, vals, n)) cf_ok = 0;
        NSUInteger expect_kv = (n == 0) ? 0 : 2;
        if (g_marray_allocs != 0 || g_enum_allocs != 0 || g_cf_kv_calls != (int)expect_kv || !g_cf_kv_null_ok) cf_alloc_ok = 0;
    }
    check("PrimitiveDict allKeys/allValues/enum exact across boundaries", prim_ok);
    check("PrimitiveDict zero NSMutableArray allocs", prim_alloc_ok);
    check("CFDict allKeys/allValues exact across boundaries", cf_ok);
    check("CFDict zero MArray/Enum + NULL buffer", cf_alloc_ok);

    // PrimitiveDict for-in, stop-early, reverse, concurrent
    PrimitiveDict *p10 = (PrimitiveDict *)[PrimitiveDict dictWithKeys:keys vals:vals count:10];
    NSUInteger fi = 0;
    for (id k in p10) { if (k != keys[fi]) prim_ok = 0; fi++; }
    check("PrimitiveDict for-in exact", fi == 10 && prim_ok);
    c.seen = 0; c.first = nil;
    [p10 enumerateKeysAndObjectsWithOptions:NSEnumerationReverse usingBlock:^(id k, id v, BOOL *s) {
        (void)v; (void)s; if (cp->seen == 0) cp->first = k; cp->seen++;
    }];
    check("PrimitiveDict enum reverse order", c.seen == 10 && c.first == keys[9]);
    c.seen = 0;
    [p10 enumerateKeysAndObjectsWithOptions:NSEnumerationConcurrent usingBlock:^(id k, id v, BOOL *s) {
        (void)k; (void)v; (void)s; cp->seen++;
    }];
    check("PrimitiveDict enum concurrent", c.seen == 10);

    // __NSCFDictionary enumerate fast path, stop early, reverse, concurrent, mutation checks
    __NSCFDictionary *cf_empty = (__NSCFDictionary *)[__NSCFDictionary dictWithKeys:NULL vals:NULL count:0];
    __NSCFDictionary *cf_big = (__NSCFDictionary *)[__NSCFDictionary dictWithKeys:keys vals:vals count:MAXN];
    g_cf_apply_calls = g_dict_objforkey_calls = g_marray_allocs = 0;
    c.seen = 0;
    [cf_empty enumerateKeysAndObjectsWithOptions:0 usingBlock:^(id k, id v, BOOL *s) { (void)k; (void)v; (void)s; cp->seen++; }];
    check("CFDict enum empty skips apply", c.seen == 0 && g_cf_apply_calls == 0);
    c.seen = 0; c.stop_at = 9; c.mismatch = 0;
    [cf_big enumerateKeysAndObjectsWithOptions:0 usingBlock:^(id k, id v, BOOL *s) {
        if (k != cp->expect_k[cp->seen] || v != cp->expect_v[cp->seen]) cp->mismatch = 1;
        cp->seen++; if (cp->seen == cp->stop_at) *s = YES;
    }];
    check("CFDict enum uses CFBasicHashApply exact", c.seen == 9 && !c.mismatch && g_cf_apply_calls == 1 && g_dict_objforkey_calls == 0 && g_marray_allocs == 0);
    c.seen = 0; c.first = nil;
    [cf_big enumerateKeysAndObjectsWithOptions:NSEnumerationReverse usingBlock:^(id k, id v, BOOL *s) {
        (void)v; (void)s; if (cp->seen == 0) cp->first = k; cp->seen++;
    }];
    check("CFDict enum reverse fallback", c.seen == MAXN && c.first == keys[MAXN - 1]);
    c.seen = 0;
    [cf_big enumerateKeysAndObjectsWithOptions:NSEnumerationConcurrent usingBlock:^(id k, id v, BOOL *s) {
        (void)k; (void)v; (void)s; cp->seen++;
    }];
    check("CFDict enum concurrent fallback", c.seen == MAXN);

    __NSCFDictionary *cf_mut1 = (__NSCFDictionary *)[__NSCFDictionary dictWithKeys:keys vals:vals count:5];
    cf_mut1->_isMutable = YES;
    g_enum_mutations = 0; g_cf_apply_calls = 0; g_cf_kv_calls = 0; c.seen = 0; c.mutate_target = cf_mut1; c.stop_on_mutate = NO;
    [cf_mut1 enumerateKeysAndObjectsWithOptions:0 usingBlock:^(id k, id v, BOOL *s) {
        (void)k; (void)v; (void)s; cp->seen++;
        [(id)cp->mutate_target removeAllObjects];
    }];
    check("mutable CFDict enum snapshots via allKeys and allows mutation", c.seen == 5 && g_cf_apply_calls == 0 && g_cf_kv_calls == 1 && g_enum_mutations == 0);

    NSMutableDictionary *md_mut = (NSMutableDictionary *)[NSMutableDictionary dictWithKeys:keys vals:vals count:5];
    md_mut->_isMutable = YES;
    g_enum_mutations = 0; g_enum_allocs = 0; c.seen = 0; c.mutate_target = md_mut;
    [md_mut enumerateKeysAndObjectsWithOptions:0 usingBlock:^(id k, id v, BOOL *s) {
        (void)k; (void)v; (void)s; cp->seen++;
        [(id)cp->mutate_target removeAllObjects];
    }];
    check("NSMutableDictionary enum snapshots and allows mutation", c.seen == 5 && g_enum_allocs == 1 && g_enum_mutations == 0);

    NSMutableSet *ms_mut = (NSMutableSet *)[NSMutableSet setWithItems:keys count:5];
    g_enum_mutations = 0; g_set_allobjects_calls = 0; c.seen = 0; c.mutate_target = ms_mut;
    [ms_mut enumerateObjectsWithOptions:0 usingBlock:^(id o, BOOL *s) {
        (void)o; (void)s; cp->seen++;
        [(id)cp->mutate_target removeAllObjects];
    }];
    check("NSMutableSet enum snapshots and allows mutation", c.seen == 5 && g_set_allobjects_calls == 1 && g_enum_mutations == 0);

    // OOM paths in grow_dict_buf (malloc + realloc) and copy_cfdict_elements
    g_exceptions = 0; g_test_allocs = g_test_frees = g_malloc_calls = g_realloc_calls = 0;
    g_fail_malloc_at = 1; g_fail_realloc_at = 0;
    PrimitiveDict *p_big = (PrimitiveDict *)[PrimitiveDict dictWithKeys:keys vals:vals count:MAXN];
    check("grow_dict_buf malloc OOM raises cleanly", [p_big allKeys] == nil && g_exceptions == 1 && g_test_allocs == g_test_frees);

    g_exceptions = 0; g_test_allocs = g_test_frees = g_malloc_calls = g_realloc_calls = 0;
    g_fail_malloc_at = 0; g_fail_realloc_at = 1;
    check("grow_dict_buf realloc OOM raises and frees prior buf", [p_big allValues] == nil && g_exceptions == 1 && g_test_allocs == g_test_frees && g_test_frees == 1);

    g_exceptions = 0; g_test_allocs = g_test_frees = g_malloc_calls = g_realloc_calls = 0;
    g_fail_malloc_at = 1; g_fail_realloc_at = 0;
    check("copy_cfdict_elements malloc OOM raises cleanly", [cf_big allKeys] == nil && g_exceptions == 1 && g_test_allocs == g_test_frees);
    g_fail_malloc_at = 0; g_fail_realloc_at = 0;

    return g_failures ? 1 : 0;
}
