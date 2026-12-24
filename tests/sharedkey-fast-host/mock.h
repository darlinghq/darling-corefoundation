/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Minimal host ObjC mock header for testing real NSSharedKeySet.m and NSSharedKeyDictionary.m. */
#ifndef SHAREDKEY_FAST_HOST_MOCK_H
#define SHAREDKEY_FAST_HOST_MOCK_H

#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef signed char BOOL;
#define YES ((BOOL)1)
#define NO ((BOOL)0)
#define nil ((void *)0)
#define Nil ((Class)0)
typedef uintptr_t NSUInteger;
typedef intptr_t NSInteger;
typedef void NSZone;
typedef const void *CFStringRef;
typedef struct { NSUInteger location; NSUInteger length; } NSRange;
static inline NSRange NSMakeRange(NSUInteger l, NSUInteger n) { return (NSRange){l, n}; }
#define NSNotFound ((NSUInteger)INTPTR_MAX)
#define NSUIntegerMax ((NSUInteger)-1)
#define MIN(a, b) ((a) < (b) ? (a) : (b))

extern id class_createInstance(Class cls, size_t extra);
extern void object_dispose(id obj);
static inline Class object_getClass(id obj) { return obj ? *(Class *)(void *)obj : Nil; }
extern void *class_getMethodImplementation(Class cls, SEL sel);

typedef struct { unsigned long state; id *itemsPtr; unsigned long *mutationsPtr; unsigned long extra[5]; } NSFastEnumerationState;

static long g_mallocs = 0, g_frees = 0, g_live_mallocs = 0;
static long g_live_objs = 0, g_isequal_calls = 0, g_dead_messages = 0;
static long g_exception_raises = 0, g_kvo_calls = 0, g_key_live = 0, g_val_live = 0;

static void reset_counters(void) {
    g_mallocs = 0; g_frees = 0; g_isequal_calls = 0;
    g_dead_messages = 0; g_exception_raises = 0; g_kvo_calls = 0;
}

static void *raw_malloc(size_t n) { return malloc(n); }
static void *raw_calloc(size_t c, size_t n) { return calloc(c, n); }
static void raw_free(void *p) { free(p); }
static void *track_malloc(size_t n) { g_mallocs++; g_live_mallocs++; return malloc(n); }
static void *track_calloc(size_t c, size_t n) { g_mallocs++; g_live_mallocs++; return calloc(c, n); }
static void track_free(void *p) { if (p) { g_frees++; g_live_mallocs--; } free(p); }

@interface NSObject {
@public
    Class isa;
    int _rc;
    int _tracked;
}
+ (id)alloc; + (id)allocWithZone:(NSZone *)z; + (Class)class;
- (id)init; - (id)retain; - (oneway void)release; - (id)autorelease; - (void)dealloc;
- (NSUInteger)hash; - (BOOL)isEqual:(id)other;
- (void *)methodForSelector:(SEL)sel;
- (void)willChangeValueForKey:(id)key;
- (void)didChangeValueForKey:(id)key;
@end

@interface NSObject (MockUnrec)
- (void)doesNotRecognizeSelector:(SEL)cmd;
@end

@interface NSException : NSObject
+ (void)raise:(id)name format:(id)fmt, ...;
@end
static id NSInvalidArgumentException = nil;

@interface NSEnumerator : NSObject
- (id)nextObject;
@end

@interface NSArray : NSObject { @public id *_items; NSUInteger _count; NSUInteger _cap; }
+ (NSArray *)array;
+ (NSArray *)arrayWithObjects:(const id *)objs count:(NSUInteger)cnt;
- (NSUInteger)count;
- (id)objectAtIndex:(NSUInteger)i;
- (void)getObjects:(id *)buf range:(NSRange)r;
- (NSArray *)arrayByAddingObjectsFromArray:(NSArray *)other;
- (NSEnumerator *)objectEnumerator;
@end

@interface NSMutableArray : NSArray
+ (NSMutableArray *)arrayWithCapacity:(NSUInteger)cap;
- (void)addObject:(id)o;
- (void)addObjectsFromArray:(NSArray *)other;
@end

@interface NSDictionary : NSObject { @public id *_keys; id *_vals; NSUInteger _dictCount; NSUInteger _cap; NSUInteger _dictMutations; }
- (NSUInteger)count;
- (id)objectForKey:(id)k;
- (NSArray *)allKeys;
- (NSEnumerator *)keyEnumerator;
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id __unsafe_unretained [])buffer count:(NSUInteger)len;
- (void)getObjects:(id *)objs andKeys:(id *)ks count:(NSUInteger)cnt;
@end

@interface NSMutableDictionary : NSDictionary
- (void)setObject:(id)v forKey:(id)k;
- (void)removeObjectForKey:(id)k;
@end

@interface MockConstString { Class isa; const char *c_string; unsigned int c_len; }
- (id)retain; - (oneway void)release; - (id)autorelease;
- (NSUInteger)hash; - (BOOL)isEqual:(id)other; - (const char *)UTF8String;
@end

@interface TrackedObj : NSObject { @public int _tag; int _isKey; int _forceHash; int _throwOnHash; int _throwOnInsert; char _name[32]; }
+ (TrackedObj *)keyWithName:(const char *)s;
+ (TrackedObj *)valueWithTag:(int)tag;
@end

@protocol NSFastEnumeration
@end
@protocol NSCopying
@end
@protocol NSCoding
@end
@class NSCoder, NSString;

@interface NSSharedKeySet : NSObject <NSFastEnumeration, NSCopying, NSCoding> {
    NSUInteger _numKey;
    id *_keys;
    NSSharedKeySet *_subSharedKeySet;
}
+ (id)keySetWithKeys:(NSArray *)keys;
- (NSUInteger)keySetCount;
- (void)dealloc;
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id __unsafe_unretained [])buffer count:(NSUInteger)len;
- (id)keyAtIndex:(NSUInteger)index;
- (NSUInteger)indexForKey:(id)key;
- (NSArray *)allKeys;
- (NSUInteger)maximumIndex;
- (BOOL)isEmpty;
- (NSUInteger)count;
- (id)copyWithZone:(NSZone *)zone;
- (id)init;
- (id)initWithKeys:(id *)keys count:(NSUInteger)count;
@end

@interface NSSharedKeyDictionary : NSMutableDictionary {
    NSSharedKeySet *_keyMap;
    NSUInteger _count;
    id *_values;
    NSUInteger (*_ifkIMP)(id, SEL, id);
    NSMutableDictionary *_sideDic;
    NSUInteger _mutations;
}
+ (id)sharedKeyDictionaryWithKeySet:(NSSharedKeySet *)keySet;
- (id)initWithKeySet:(NSSharedKeySet *)keySet;
- (void)dealloc;
- (NSSharedKeySet *)keySet;
- (void)removeObjectForKey:(id)key;
- (void)setObject:(id)object forKey:(id)key;
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id __unsafe_unretained [])buffer count:(NSUInteger)len;
- (NSEnumerator *)keyEnumerator;
- (void)getObjects:(id *)objects andKeys:(id *)keys count:(NSUInteger)count;
- (id)objectForKey:(id)key;
- (NSUInteger)count;
@end

#include "mock-impl.inc"

#define malloc track_malloc
#define calloc track_calloc
#define free track_free

#endif
