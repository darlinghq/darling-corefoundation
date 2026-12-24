/*
 * Copyright (C) 2026 Cristian Magherusan-Stanciu
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Minimal ObjC/CFDictionary/KVO mocks for nsmutabledictionary-kvo-host.
#ifndef NSMUTABLEDICTIONARY_KVO_HOST_MOCK_H
#define NSMUTABLEDICTIONARY_KVO_HOST_MOCK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern id class_createInstance(Class cls, size_t extra);

typedef unsigned long NSUInteger;
typedef long NSInteger;
typedef signed char BOOL;
typedef long CFIndex;
typedef const void *CFDictionaryRef;
typedef void *CFMutableDictionaryRef;
typedef CFDictionaryRef CFHashRef;
typedef struct {
    uintptr_t _cfisa;
    uint8_t _cfinfo[4];
} CFRuntimeBase;
#define CF_INFO_BITS 0
#define CF_INLINE static inline
#define CF_EXPORT static
#define UNLIKELY(x) __builtin_expect(!!(x), 0)
#define __CFBitfieldMask(N1, N2) ((((unsigned int)~0u) << (31u - (N1) + (N2))) >> (31u - (N1)))
#define __CFBitfieldGetValue(V, N1, N2) (((V) & __CFBitfieldMask((N1), (N2))) >> (N2))
#define __CFBitfieldSetValue(V, N1, N2, X) \
    ((V) = ((V) & ~__CFBitfieldMask((N1), (N2))) | (((X) << (N2)) & __CFBitfieldMask((N1), (N2))))
#define YES ((BOOL)1)
#define NO  ((BOOL)0)
#define nil ((id)0)

typedef struct {
    unsigned long state;
    id *itemsPtr;
    unsigned long *mutationsPtr;
    unsigned long extra[5];
} NSFastEnumerationState;

static int g_failures, g_will_calls, g_did_calls, g_set_calls;
static int g_remove_calls, g_remove_obj_method_calls, g_remove_all_calls;
static int g_invalid_mutations, g_capacity_calls, g_last_capacity;
static int g_copy_retains, g_copy_releases, g_throw_on_set;
static int g_event_seq, g_will_seq, g_set_seq, g_did_seq;
static int g_obs_info_set_calls, g_kvo_bit_during_super_set;
static int g_kvo_bit_during_super_clear, g_uaf_hits;
static id g_last_will_key, g_last_did_key;
static id g_reinsert_target, g_reinsert_k, g_reinsert_v;

static void check(const char *label, int ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    if (!ok) g_failures++;
}

static void NSInvalidMutation(void) { g_invalid_mutations++; }

#include "cfdict-kvo.inc"

@interface NSObject { @public Class isa; }
+ (id)alloc;
- (id)init;
- (id)retain;
- (oneway void)release;
- (id)autorelease;
- (void)setObservationInfo:(void *)info;
- (void)willChangeValueForKey:(id)key;
- (void)didChangeValueForKey:(id)key;
@end
@implementation NSObject
+ (id)alloc { return class_createInstance(self, 0); }
- (id)init { return self; }
- (id)retain { return self; }
- (oneway void)release {}
- (id)autorelease { return self; }
- (void)setObservationInfo:(void *)info
{
    g_obs_info_set_calls++;
    CFIndex bit = _CFDictionaryGetKVOBit((CFDictionaryRef)self);
    if (info != NULL) g_kvo_bit_during_super_set = (int)bit;
    else g_kvo_bit_during_super_clear = (int)bit;
}
- (void)willChangeValueForKey:(id)key { g_last_will_key = key; g_will_calls++; g_will_seq = ++g_event_seq; }
- (void)didChangeValueForKey:(id)key { g_last_did_key = key; g_did_calls++; g_did_seq = ++g_event_seq; }
@end

@interface NSString : NSObject { @public int _is_copy; }
- (id)copy;
@end
@implementation NSString
- (id)copy
{
    NSString *c = [[NSString alloc] init];
    c->_is_copy = 1;
    g_copy_retains++;
    return c;
}
- (oneway void)release
{
    if (_is_copy) g_copy_releases++;
}
@end

@interface NXConstantString : NSObject { char *c_string; unsigned int len; } @end
@implementation NXConstantString @end

@interface NSException : NSObject { @public id _name; }
+ (id)exceptionWithName:(id)name reason:(id)reason userInfo:(id)info;
@end
@implementation NSException
+ (id)exceptionWithName:(id)name reason:(id)reason userInfo:(id)info
{
    (void)reason; (void)info;
    NSException *e = [[self alloc] init];
    e->_name = name;
    return e;
}
@end
static id NSInvalidArgumentException = nil;

static id sNSDictionaryCopyKey(id key, SEL cmd)
{
    (void)cmd;
    return [key copy];
}

@interface NSArray : NSObject { @public id *_items; NSUInteger _count; unsigned long _mut; }
+ (id)arrayWithItems:(id *)arr count:(NSUInteger)n;
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)buf count:(NSUInteger)len;
@end
@implementation NSArray
+ (id)arrayWithItems:(id *)arr count:(NSUInteger)n
{
    NSArray *a = [[self alloc] init];
    a->_items = arr; a->_count = n;
    return a;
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
@end

@interface NSEnumerator : NSObject { @public id *_items; NSUInteger _count, _idx; }
- (id)nextObject;
@end
@implementation NSEnumerator
- (id)nextObject { return _idx < _count ? _items[_idx++] : nil; }
@end

@interface NSDictionary : NSObject {
@public
    uint8_t _cfinfo[4];
    id *_keys;
    id *_vals;
    NSUInteger _count, _cap;
    BOOL _is_mutable;
    BOOL _release_on_clear;
    int _rc, _deallocd;
    unsigned long _mut;
}
+ (id)dictWithKeys:(id *)ks vals:(id *)vs count:(NSUInteger)n mutable:(BOOL)m;
- (NSUInteger)count;
- (id)objectForKey:(id)key;
- (NSEnumerator *)keyEnumerator;
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)buf count:(NSUInteger)len;
@end
@implementation NSDictionary
+ (id)dictWithKeys:(id *)ks vals:(id *)vs count:(NSUInteger)n mutable:(BOOL)m
{
    NSDictionary *d = [[self alloc] init];
    d->_cap = n > 16 ? n : 16;
    d->_keys = calloc(d->_cap, sizeof(id));
    d->_vals = calloc(d->_cap, sizeof(id));
    d->_is_mutable = m;
    d->_rc = 1;
    d->_deallocd = 0;
    for (NSUInteger i = 0; i < n; i++) { d->_keys[i] = ks[i]; d->_vals[i] = vs[i]; }
    d->_count = n;
    return d;
}
- (id)retain { if (_deallocd) g_uaf_hits++; _rc++; return self; }
- (oneway void)release
{
    if (_deallocd) { g_uaf_hits++; return; }
    if (--_rc == 0) _deallocd = 1;
}
- (NSUInteger)count { if (_deallocd) g_uaf_hits++; return _count; }
- (id)objectForKey:(id)key
{
    if (_deallocd) g_uaf_hits++;
    for (NSUInteger i = 0; i < _count; i++) {
        if (_keys[i] == key) return _vals[i];
    }
    return nil;
}
- (NSEnumerator *)keyEnumerator
{
    if (_deallocd) g_uaf_hits++;
    NSEnumerator *e = [[NSEnumerator alloc] init];
    e->_items = _keys; e->_count = _count; e->_idx = 0;
    return e;
}
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)buf count:(NSUInteger)len
{
    (void)buf; (void)len;
    if (_deallocd) g_uaf_hits++;
    if (state->state != 0) return 0;
    state->state = 1;
    state->itemsPtr = _keys;
    state->mutationsPtr = &_mut;
    return _count;
}
@end

static BOOL _CFDictionaryIsMutable(CFDictionaryRef ref) { return ((NSDictionary *)ref)->_is_mutable; }
static CFIndex CFDictionaryGetCount(CFDictionaryRef ref) { return (CFIndex)((NSDictionary *)ref)->_count; }
static void _CFDictionarySetCapacity(CFMutableDictionaryRef ref, CFIndex cap)
{
    (void)ref;
    g_capacity_calls++;
    g_last_capacity = (int)cap;
}
static void CFDictionarySetValue(CFMutableDictionaryRef ref, const void *key, const void *val);
static void CFDictionaryRemoveAllValues(CFMutableDictionaryRef ref)
{
    NSDictionary *d = (NSDictionary *)ref;
    g_remove_all_calls++;
    if (d->_release_on_clear) {
        for (NSUInteger i = 0; i < d->_count; i++) [d->_vals[i] release];
    }
    d->_count = 0;
    d->_mut++;
    if (g_reinsert_target == (id)d && g_reinsert_k != nil) {
        id rk = g_reinsert_k, rv = g_reinsert_v;
        g_reinsert_target = nil; g_reinsert_k = nil; g_reinsert_v = nil;
        CFDictionarySetValue(ref, rk, rv);
    }
}
static void CFDictionaryRemoveValue(CFMutableDictionaryRef ref, const void *key)
{
    NSDictionary *d = (NSDictionary *)ref;
    g_remove_calls++;
    for (NSUInteger i = 0; i < d->_count; i++) {
        if (d->_keys[i] == (id)key) {
            d->_keys[i] = d->_keys[d->_count - 1];
            d->_vals[i] = d->_vals[d->_count - 1];
            d->_count--;
            d->_mut++;
            return;
        }
    }
}
static void CFDictionarySetValue(CFMutableDictionaryRef ref, const void *key, const void *val)
{
    g_set_calls++;
    g_set_seq = ++g_event_seq;
    if (g_throw_on_set) {
        @throw [NSException exceptionWithName:NSInvalidArgumentException reason:@"boom" userInfo:nil];
    }
    NSDictionary *d = (NSDictionary *)ref;
    for (NSUInteger i = 0; i < d->_count; i++) {
        if (d->_keys[i] == (id)key) { d->_vals[i] = (id)val; return; }
    }
    if (d->_count == d->_cap) {
        d->_cap *= 2;
        d->_keys = realloc(d->_keys, sizeof(id) * d->_cap);
        d->_vals = realloc(d->_vals, sizeof(id) * d->_cap);
    }
    d->_keys[d->_count] = (id)key;
    d->_vals[d->_count] = (id)val;
    d->_count++;
    d->_mut++;
}

@interface NSMutableDictionary : NSDictionary
- (void)setObject:(id)obj forKey:(id)key;
- (void)removeObjectForKey:(id)key;
- (void)removeAllObjects;
- (void)addEntriesFromDictionary:(NSDictionary *)otherDictionary;
- (void)setDictionary:(NSDictionary *)otherDictionary;
- (void)removeObjectsForKeys:(NSArray *)keyArray;
@end
@implementation NSMutableDictionary
- (void)setObject:(id)obj forKey:(id)key { CFDictionarySetValue((CFMutableDictionaryRef)self, key, obj); }
- (void)removeObjectForKey:(id)key { g_remove_obj_method_calls++; CFDictionaryRemoveValue((CFMutableDictionaryRef)self, key); }
- (void)removeAllObjects { CFDictionaryRemoveAllValues((CFMutableDictionaryRef)self); }
- (void)removeObjectsForKeys:(NSArray *)keyArray { for (id k in keyArray) [self removeObjectForKey:k]; }
#include "dict-cat-methods.inc"
@end

@class __NSCFDictionary;
@interface __NSCFDictionary : NSMutableDictionary
@end

#include "dict-helpers.inc"

@implementation __NSCFDictionary
#include "cfdict-methods.inc"
@end

#endif
