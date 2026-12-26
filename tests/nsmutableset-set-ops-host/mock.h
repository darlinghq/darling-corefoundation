/*
 * Copyright (C) 2026 Cristian Magherusan-Stanciu
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Minimal ObjC/CFSet/NSCountedSet models for nsmutableset-set-ops-host.
#ifndef NSMUTABLESET_SET_OPS_MOCK_H
#define NSMUTABLESET_SET_OPS_MOCK_H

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
#define YES ((BOOL)1)
#define NO  ((BOOL)0)
#define nil ((id)0)
typedef const void *CFSetRef;
typedef void *CFMutableSetRef;
typedef long CFIndex;
typedef struct {
    unsigned long state;
    id *itemsPtr;
    unsigned long *mutationsPtr;
    unsigned long extra[5];
} NSFastEnumerationState;

static int g_mutable_array_allocs;
static int g_invalid_mutations;
static int g_exceptions_raised;
static int g_set_capacity_calls;
static CFIndex g_last_capacity;
static int g_failures;

static void check(const char *label, int ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    if (!ok) g_failures++;
}

static int g_retain_calls;
static int g_release_calls;
static int g_remove_releases;
static int g_uaf_hits;

@interface NSObject
{
@public
    Class isa;
    int _rc;
    int _deallocd;
}
+ (id)alloc;
- (id)init;
- (id)retain;
- (oneway void)release;
- (void)dealloc;
@end

@implementation NSObject
+ (id)alloc
{
    NSObject *o = class_createInstance(self, 0);
    o->_rc = 1;
    o->_deallocd = 0;
    return o;
}
- (id)init { return self; }
- (id)retain
{
    if (_deallocd) g_uaf_hits++;
    _rc++;
    g_retain_calls++;
    return self;
}
- (oneway void)release
{
    if (_deallocd) { g_uaf_hits++; return; }
    g_release_calls++;
    _rc--;
    if (_rc == 0) {
        _deallocd = 1;
        [self dealloc];
    }
}
- (void)dealloc
{
}
@end

@interface ReentrantVictim : NSObject
{
@public
    id _targetSet;
    id _otherToRemove;
}
@end

@interface NSString : NSObject
@end
@implementation NSString
@end

@interface NXConstantString : NSObject
{
    char *c_string;
    unsigned int len;
}
@end
@implementation NXConstantString
@end

@interface NSException : NSObject
+ (void)raise:(id)name format:(id)fmt, ...;
@end
@implementation NSException
+ (void)raise:(id)name format:(id)fmt, ...
{
    (void)name;
    (void)fmt;
    g_exceptions_raised++;
}
@end

static id NSMallocException = nil;
static id NSInvalidArgumentException = nil;

static void NSInvalidMutation(void)
{
    g_invalid_mutations++;
}

@interface NSMutableArray : NSObject
{
    id *items;
    NSUInteger count;
    NSUInteger cap;
}
+ (id)array;
- (void)addObject:(id)obj;
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)buf count:(NSUInteger)len;
@end

@implementation NSMutableArray
+ (id)array
{
    g_mutable_array_allocs++;
    NSMutableArray *a = [[NSMutableArray alloc] init];
    a->cap = 16;
    a->items = malloc(sizeof(id) * a->cap);
    a->count = 0;
    return a;
}
- (void)addObject:(id)obj
{
    if (count == cap) {
        cap *= 2;
        items = realloc(items, sizeof(id) * cap);
    }
    items[count++] = obj;
}
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)buf count:(NSUInteger)len
{
    (void)buf;
    (void)len;
    if (state->state != 0) return 0;
    state->state = 1;
    state->itemsPtr = items;
    state->mutationsPtr = &state->extra[0];
    return count;
}
@end

static int g_enum_mutations;
void objc_enumerationMutation(id obj)
{
    (void)obj;
    g_enum_mutations++;
}

@interface NSSet : NSObject
{
@public
    id *_items;
    NSUInteger *_counts;
    NSUInteger _count;
    NSUInteger _cap;
    BOOL _is_mutable;
    BOOL _release_on_remove;
    unsigned long _mut_gen;
}
+ (id)setWithItems:(id *)arr count:(NSUInteger)n mutable:(BOOL)m;
- (NSUInteger)count;
- (NSUInteger)countForObject:(id)obj;
- (id)member:(id)obj;
- (void)addObject:(id)obj;
- (void)removeObject:(id)obj;
- (void)removeAllObjects;
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)buf count:(NSUInteger)len;
@end

static long find_idx(NSSet *s, id obj)
{
    for (NSUInteger i = 0; i < s->_count; i++) {
        if (s->_items[i] == obj) return (long)i;
    }
    return -1;
}

@implementation NSSet
+ (id)setWithItems:(id *)arr count:(NSUInteger)n mutable:(BOOL)m
{
    NSSet *s = [[self alloc] init];
    s->_cap = n > 16 ? n : 16;
    s->_items = calloc(s->_cap, sizeof(id));
    s->_counts = calloc(s->_cap, sizeof(NSUInteger));
    s->_count = 0;
    s->_is_mutable = m;
    for (NSUInteger i = 0; i < n; i++) {
        long idx = find_idx(s, arr[i]);
        if (idx >= 0) {
            s->_counts[idx]++;
        } else {
            s->_items[s->_count] = arr[i];
            s->_counts[s->_count] = 1;
            s->_count++;
        }
    }
    return s;
}
- (NSUInteger)count { return _count; }
- (NSUInteger)countForObject:(id)obj
{
    long idx = find_idx(self, obj);
    return idx >= 0 ? 1 : 0;
}
- (id)member:(id)obj
{
    long idx = find_idx(self, obj);
    return idx >= 0 ? _items[idx] : nil;
}
- (void)addObject:(id)obj
{
    long idx = find_idx(self, obj);
    if (idx >= 0) return;
    if (_count == _cap) {
        _cap *= 2;
        _items = realloc(_items, sizeof(id) * _cap);
        _counts = realloc(_counts, sizeof(NSUInteger) * _cap);
    }
    _items[_count] = obj;
    _counts[_count] = 1;
    _count++;
    _mut_gen++;
}
- (void)removeObject:(id)obj
{
    if (obj != nil && ((NSObject *)obj)->_deallocd) g_uaf_hits++;
    long idx = find_idx(self, obj);
    if (idx < 0) return;
    id removed = _items[idx];
    _items[idx] = _items[_count - 1];
    _counts[idx] = _counts[_count - 1];
    _count--;
    _mut_gen++;
    if (_release_on_remove) {
        g_remove_releases++;
        [removed release];
    }
}
- (void)removeAllObjects
{
    _count = 0;
    _mut_gen++;
}
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)buf count:(NSUInteger)len
{
    (void)buf;
    (void)len;
    if (state->state != 0) return 0;
    state->state = 1;
    state->itemsPtr = _items;
    state->mutationsPtr = &_mut_gen;
    return _count;
}
@end

#include "consts.inc"

@interface NSMutableSet : NSSet
- (void)addObjectsFromArray:(id)arr;
- (void)minusSet:(NSSet *)other;
- (void)intersectSet:(NSSet *)other;
- (void)unionSet:(NSSet *)other;
- (void)setSet:(NSSet *)other;
@end

@implementation NSMutableSet
- (void)addObjectsFromArray:(id)arr
{
    for (id obj in arr) {
        [self addObject:obj];
    }
}
#include "cat-methods.inc"
@end

@interface MockCountedSet : NSMutableSet
@end
@implementation MockCountedSet
- (NSUInteger)countForObject:(id)obj
{
    long idx = find_idx(self, obj);
    return idx >= 0 ? _counts[idx] : 0;
}
- (void)addObject:(id)obj
{
    long idx = find_idx(self, obj);
    if (idx >= 0) {
        _counts[idx]++;
        _mut_gen++;
        return;
    }
    [super addObject:obj];
}
- (void)removeObject:(id)obj
{
    if (obj != nil && ((NSObject *)obj)->_deallocd) g_uaf_hits++;
    long idx = find_idx(self, obj);
    if (idx < 0) return;
    if (_counts[idx] > 1) {
        _counts[idx]--;
        _mut_gen++;
        return;
    }
    [super removeObject:obj];
}
@end

static BOOL _CFSetIsMutable(CFSetRef ref) { return ((NSSet *)ref)->_is_mutable; }
static CFIndex CFSetGetCount(CFSetRef ref) { return (CFIndex)((NSSet *)ref)->_count; }
static void CFSetGetValues(CFSetRef ref, const void **vals)
{
    NSSet *s = (NSSet *)ref;
    for (NSUInteger i = 0; i < s->_count; i++) vals[i] = s->_items[i];
}
static void CFSetRemoveAllValues(CFMutableSetRef ref) { [(NSSet *)ref removeAllObjects]; }
static void CFSetRemoveValue(CFMutableSetRef ref, const void *val) { [(NSSet *)ref removeObject:(id)val]; }
static void CFSetAddValue(CFMutableSetRef ref, const void *val) { [(NSSet *)ref addObject:(id)val]; }
static void _CFSetSetCapacity(CFMutableSetRef ref, CFIndex cap)
{
    (void)ref;
    g_set_capacity_calls++;
    g_last_capacity = cap;
}

#endif
