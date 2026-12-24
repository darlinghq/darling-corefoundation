/*
 * Copyright (C) 2026 Cristian Magherusan-Stanciu
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Minimal ObjC/CFDictionary/CFBasicHash mocks for collection-enum-host.
#ifndef COLLECTION_ENUM_HOST_MOCK_H
#define COLLECTION_ENUM_HOST_MOCK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void *_NSConcreteStackBlock[32];
void *_NSConcreteGlobalBlock[32];
void _Block_object_assign(void *dst, const void *src, const int flags) { (void)dst; (void)src; (void)flags; }
void _Block_object_dispose(const void *obj, const int flags) { (void)obj; (void)flags; }
void *dispatch_get_global_queue(long ident, unsigned long flags) { (void)ident; (void)flags; return NULL; }
void dispatch_apply(size_t n, void *q, void (^block)(size_t)) { (void)q; for (size_t i = 0; i < n; i++) block(i); }
#define DISPATCH_QUEUE_PRIORITY_DEFAULT 0

extern id class_createInstance(Class cls, size_t extra);
extern Class class_getSuperclass(Class cls);
static inline Class object_getClass(id obj) { return obj ? *(Class *)(void *)obj : (Class)0; }

typedef unsigned long NSUInteger;
typedef long NSInteger;
typedef signed char BOOL;
typedef unsigned char Boolean;
typedef long CFIndex;
typedef const void *CFDictionaryRef;
typedef const void *CFConstBasicHashRef;
typedef unsigned long NSEnumerationOptions;
enum { NSEnumerationConcurrent = (1UL << 0), NSEnumerationReverse = (1UL << 1) };
#define YES ((BOOL)1)
#define NO  ((BOOL)0)
#define nil ((id)0)

typedef struct {
    unsigned long state;
    id *itemsPtr;
    unsigned long *mutationsPtr;
    unsigned long extra[5];
} NSFastEnumerationState;

typedef struct {
    CFIndex idx;
    uintptr_t weak_key;
    uintptr_t weak_value;
    uintptr_t count;
} CFBasicHashBucket;

static int g_failures, g_marray_allocs, g_enum_allocs, g_set_allobjects_calls;
static int g_dict_objforkey_calls, g_cf_kv_calls;
static int g_cf_apply_calls, g_cf_kv_null_ok, g_exceptions, g_enum_mutations;
static int g_fail_malloc_at, g_fail_realloc_at, g_test_allocs, g_test_frees;
static int g_malloc_calls, g_realloc_calls;

static void *test_malloc(size_t sz)
{
    g_malloc_calls++;
    if (g_fail_malloc_at > 0 && g_malloc_calls == g_fail_malloc_at) return NULL;
    void *p = malloc(sz);
    if (p) g_test_allocs++;
    return p;
}

static void *test_realloc(void *ptr, size_t sz)
{
    g_realloc_calls++;
    if (g_fail_realloc_at > 0 && g_realloc_calls == g_fail_realloc_at) return NULL;
    void *p = realloc(ptr, sz);
    if (p && !ptr) g_test_allocs++;
    return p;
}

static void test_free(void *ptr)
{
    if (ptr) g_test_frees++;
    free(ptr);
}

void objc_enumerationMutation(id obj) { (void)obj; g_enum_mutations++; }

static void check(const char *label, int ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    if (!ok) g_failures++;
}

@interface NSObject { @public Class isa; }
+ (id)alloc;
+ (Class)class;
- (id)init;
- (id)retain;
- (oneway void)release;
- (id)autorelease;
- (id)copy;
- (BOOL)isKindOfClass:(Class)cls;
@end
@implementation NSObject
+ (id)alloc { return class_createInstance(self, 0); }
+ (Class)class { return self; }
- (id)init { return self; }
- (id)retain { return self; }
- (oneway void)release {}
- (id)autorelease { return self; }
- (id)copy { return self; }
- (BOOL)isKindOfClass:(Class)cls
{
    for (Class c = object_getClass(self); c != (Class)0; c = class_getSuperclass(c)) {
        if (c == cls) return YES;
    }
    return NO;
}
@end

@interface NSString : NSObject @end
@implementation NSString @end
@interface NXConstantString : NSObject { char *c_string; unsigned int len; } @end
@implementation NXConstantString @end

@interface NSException : NSObject
+ (void)raise:(id)name format:(id)fmt, ...;
@end
@implementation NSException
+ (void)raise:(id)name format:(id)fmt, ... { (void)name; (void)fmt; g_exceptions++; }
@end
static id NSMallocException = nil;
static id NSInvalidArgumentException = nil;

@interface NSEnumerator : NSObject { @public id *_items; NSUInteger _count, _idx; }
- (id)nextObject;
- (id)allObjects;
@end

@interface NSArray : NSObject { @public id *_items; NSUInteger _count; }
+ (id)array;
- (id)initWithObjects:(const id [])objs count:(NSUInteger)cnt;
- (NSUInteger)count;
- (id)objectAtIndex:(NSUInteger)idx;
- (id)reverseObjectEnumerator;
- (id)copy;
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)buf count:(NSUInteger)len;
- (void)enumerateObjectsWithOptions:(NSEnumerationOptions)opts usingBlock:(void (^)(id obj, NSUInteger idx, BOOL *stop))block;
@end

@implementation NSEnumerator
- (id)nextObject { return _idx < _count ? _items[_idx++] : nil; }
- (id)allObjects
{
    NSUInteger rem = _count - _idx;
    return [[[NSArray alloc] initWithObjects:_items + _idx count:rem] autorelease];
}
@end

@implementation NSArray
+ (id)array { return [[[self alloc] initWithObjects:NULL count:0] autorelease]; }
- (id)initWithObjects:(const id [])objs count:(NSUInteger)cnt
{
    _count = cnt;
    _items = cnt ? malloc(sizeof(id) * cnt) : NULL;
    if (cnt) memcpy(_items, objs, sizeof(id) * cnt);
    return self;
}
- (NSUInteger)count { return _count; }
- (id)objectAtIndex:(NSUInteger)idx { return _items[idx]; }
- (id)reverseObjectEnumerator
{
    g_enum_allocs++;
    NSEnumerator *e = [[NSEnumerator alloc] init];
    e->_count = _count;
    e->_idx = 0;
    e->_items = _count ? malloc(sizeof(id) * _count) : NULL;
    for (NSUInteger i = 0; i < _count; i++) e->_items[i] = _items[_count - 1 - i];
    return e;
}
- (id)copy { return [[NSArray alloc] initWithObjects:_items count:_count]; }
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)buf count:(NSUInteger)len
{
    (void)buf; (void)len;
    if (state->state != 0) return 0;
    state->state = 1;
    state->itemsPtr = _items;
    state->mutationsPtr = &state->extra[0];
    return _count;
}
- (void)enumerateObjectsWithOptions:(NSEnumerationOptions)opts usingBlock:(void (^)(id obj, NSUInteger idx, BOOL *stop))block
{
    BOOL stop = NO;
    if (opts & NSEnumerationReverse) {
        for (NSUInteger i = _count; i > 0 && !stop; i--) block(_items[i - 1], i - 1, &stop);
    } else {
        for (NSUInteger i = 0; i < _count && !stop; i++) block(_items[i], i, &stop);
    }
}
@end

@interface NSMutableArray : NSArray { @public NSUInteger _cap; }
- (id)initWithCapacity:(NSUInteger)cap;
- (void)addObject:(id)obj;
@end
@implementation NSMutableArray
- (id)initWithCapacity:(NSUInteger)cap
{
    g_marray_allocs++;
    _cap = cap > 16 ? cap : 16;
    _items = malloc(sizeof(id) * _cap);
    _count = 0;
    return self;
}
- (void)addObject:(id)obj
{
    if (_count == _cap) { _cap *= 2; _items = realloc(_items, sizeof(id) * _cap); }
    _items[_count++] = obj;
}
@end

@interface NSSet : NSObject { @public id *_items; NSUInteger _count; unsigned long _mut; }
+ (id)setWithItems:(id *)arr count:(NSUInteger)n;
- (NSUInteger)count;
- (NSArray *)allObjects;
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)buf count:(NSUInteger)len;
- (void)enumerateObjectsWithOptions:(NSEnumerationOptions)opts usingBlock:(void (^)(id obj, BOOL *stop))block;
@end
@interface NSMutableSet : NSSet
- (void)removeAllObjects;
@end
@implementation NSSet
+ (id)setWithItems:(id *)arr count:(NSUInteger)n
{
    NSSet *s = [[self alloc] init];
    s->_items = arr;
    s->_count = n;
    return s;
}
- (NSUInteger)count { return _count; }
- (NSArray *)allObjects
{
    g_set_allobjects_calls++;
    return [[[NSArray alloc] initWithObjects:_items count:_count] autorelease];
}
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)buf count:(NSUInteger)len
{
    (void)buf; (void)len;
    if (state->state != 0) return 0;
    state->state = 1;
    state->itemsPtr = _items;
    state->mutationsPtr = &_mut;
    return _count;
}
#include "set-methods.inc"
@end

@implementation NSMutableSet
- (void)removeAllObjects
{
    _items = NULL;
    _count = 0;
    _mut++;
}
@end

@interface NSDictionary : NSObject { @public id *_keys; id *_vals; NSUInteger _count; uint16_t _mutations; BOOL _isMutable; }
+ (id)dictWithKeys:(id *)ks vals:(id *)vs count:(NSUInteger)n;
- (NSUInteger)count;
- (id)objectForKey:(id)key;
- (NSEnumerator *)keyEnumerator;
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)buf count:(NSUInteger)len;
- (NSArray *)allKeys;
- (NSArray *)allValues;
- (void)enumerateKeysAndObjectsWithOptions:(NSEnumerationOptions)opts usingBlock:(void (^)(id key, id obj, BOOL *stop))block;
@end
@interface NSMutableDictionary : NSDictionary
- (void)removeAllObjects;
@end

static Boolean _CFDictionaryIsMutable(CFDictionaryRef ref) { return (Boolean)((NSDictionary *)ref)->_isMutable; }
static CFIndex CFDictionaryGetCount(CFDictionaryRef ref) { return (CFIndex)((NSDictionary *)ref)->_count; }
static void CFDictionaryGetKeysAndValues(CFDictionaryRef ref, const void **keys, const void **vals)
{
    g_cf_kv_calls++;
    if ((keys != NULL) == (vals != NULL)) g_cf_kv_null_ok = 0;
    NSDictionary *d = (NSDictionary *)ref;
    for (NSUInteger i = 0; i < d->_count; i++) {
        if (keys) keys[i] = d->_keys[i];
        if (vals) vals[i] = d->_vals[i];
    }
}
static void CFBasicHashApply(CFConstBasicHashRef ht, Boolean (^block)(CFBasicHashBucket))
{
    g_cf_apply_calls++;
    NSDictionary *d = (NSDictionary *)ht;
    NSUInteger used = d->_count;
    id *ks = d->_keys, *vs = d->_vals;
    for (NSUInteger i = 0; i < used; i++) {
        CFBasicHashBucket bkt = { (CFIndex)i, (uintptr_t)ks[i], (uintptr_t)vs[i], 1 };
        if (!block(bkt)) return;
    }
}

#define malloc(sz)     test_malloc(sz)
#define realloc(p, sz) test_realloc(p, sz)
#define free(p)        test_free(p)
#include "dict-consts.inc"

@implementation NSDictionary
+ (id)dictWithKeys:(id *)ks vals:(id *)vs count:(NSUInteger)n
{
    NSDictionary *d = [[self alloc] init];
    d->_keys = ks; d->_vals = vs; d->_count = n;
    return d;
}
- (NSUInteger)count { return _count; }
- (id)objectForKey:(id)key
{
    g_dict_objforkey_calls++;
    for (NSUInteger i = 0; i < _count; i++) if (_keys[i] == key) return _vals[i];
    return nil;
}
- (NSEnumerator *)keyEnumerator
{
    g_enum_allocs++;
    NSEnumerator *e = [[NSEnumerator alloc] init];
    e->_items = _keys; e->_count = _count; e->_idx = 0;
    return e;
}
#include "dict-base-methods.inc"
#include "dict-methods.inc"
@end
#undef malloc
#undef realloc
#undef free

// Primitive subclass implementing only count, objectForKey:, keyEnumerator.
@interface PrimitiveDict : NSDictionary @end
@implementation PrimitiveDict
- (NSUInteger)count { return _count; }
- (id)objectForKey:(id)key { return [super objectForKey:key]; }
- (NSEnumerator *)keyEnumerator { return [super keyEnumerator]; }
@end

@implementation NSMutableDictionary
- (void)removeAllObjects
{
    _keys = NULL;
    _vals = NULL;
    _count = 0;
    _mutations++;
}
@end

@interface __NSCFDictionary : NSMutableDictionary
@end
@implementation __NSCFDictionary
#include "cfdict-methods.inc"
@end

#endif
