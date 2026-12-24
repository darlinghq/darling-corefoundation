/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Minimal host ObjC mock header for testing real NSCache.m. */
#ifndef NSCACHE_LRU_HOST_MOCK_H
#define NSCACHE_LRU_HOST_MOCK_H

#include <limits.h>
#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef signed char BOOL;
typedef unsigned char Boolean;
#define YES ((BOOL)1)
#define NO ((BOOL)0)
#define nil ((void *)0)
#define Nil ((Class)0)
typedef uintptr_t NSUInteger;
typedef intptr_t NSInteger;
typedef intptr_t CFIndex;
typedef void NSZone;
typedef const void *CFAllocatorRef;
typedef const void *CFStringRef;
typedef const void *CFDictionaryRef;
typedef const void *CFBooleanRef;
typedef void *CFNotificationCenterRef;
typedef NSUInteger CFNotificationSuspensionBehavior;
#define kCFAllocatorDefault NULL
#define CFNotificationSuspensionBehaviorDeliverImmediately ((CFNotificationSuspensionBehavior)4)
#define OBJC_ASSOCIATION_ASSIGN 0
#define CFSTR(s) ((CFStringRef)@"" s)
#define NSUIntegerMax ((NSUInteger)-1)
#define NSIntegerMax INTPTR_MAX

extern id class_createInstance(Class cls, size_t extra);
extern void object_dispose(id obj);
extern Class objc_lookUpClass(const char *name);
static inline Class object_getClass(id obj) { return obj ? *(Class *)(void *)obj : Nil; }
extern BOOL class_respondsToSelector(Class cls, SEL sel);
extern void *class_getMethodImplementation(Class cls, SEL sel);

typedef struct {
    int initialized;
    pthread_mutex_t m;
    int locked;
    pthread_t owner;
} OSSpinLock;
#define OS_SPINLOCK_INIT ((OSSpinLock){ 1, PTHREAD_MUTEX_INITIALIZER, 0, 0 })

static long g_mallocs = 0;
static long g_frees = 0;
static long g_live_mallocs = 0;
static long g_get_keys_values_calls = 0;
static long g_spinlock_locks = 0;
static long g_deadlocks = 0;
static long g_dead_messages = 0;
static long g_exception_raises = 0;
static long g_live_objs = 0;
static long g_live_copies = 0;
static int g_abort_on_deadlock = 1;
static pthread_mutex_t g_rt_lock = PTHREAD_MUTEX_INITIALIZER;

static void reset_counters(void)
{
    g_mallocs = 0;
    g_frees = 0;
    g_get_keys_values_calls = 0;
    g_spinlock_locks = 0;
    g_deadlocks = 0;
    g_dead_messages = 0;
    g_exception_raises = 0;
}

static void *raw_malloc(size_t sz) { return malloc(sz); }
static void *raw_calloc(size_t c, size_t sz) { return calloc(c, sz); }
static void raw_free(void *p) { free(p); }

static void *track_malloc(size_t sz)
{
    g_mallocs++;
    g_live_mallocs++;
    return malloc(sz);
}

static void *track_calloc(size_t c, size_t sz)
{
    g_mallocs++;
    g_live_mallocs++;
    return calloc(c, sz);
}

static void track_free(void *p)
{
    if (p)
    {
        g_frees++;
        g_live_mallocs--;
    }
    free(p);
}

static void OSSpinLockLock(OSSpinLock *lock)
{
    pthread_t self = pthread_self();
    pthread_mutex_lock(&g_rt_lock);
    if (!lock->initialized)
    {
        lock->initialized = 1;
        pthread_mutex_init(&lock->m, NULL);
        lock->locked = 0;
    }
    if (lock->locked && pthread_equal(lock->owner, self))
    {
        g_deadlocks++;
        pthread_mutex_unlock(&g_rt_lock);
        if (g_abort_on_deadlock)
        {
            fprintf(stderr, "DEADLOCK: OSSpinLock re-entered on same thread\n");
            abort();
        }
        return;
    }
    pthread_mutex_unlock(&g_rt_lock);
    pthread_mutex_lock(&lock->m);
    pthread_mutex_lock(&g_rt_lock);
    lock->locked = 1;
    lock->owner = self;
    g_spinlock_locks++;
    pthread_mutex_unlock(&g_rt_lock);
}

static void OSSpinLockUnlock(OSSpinLock *lock)
{
    pthread_mutex_lock(&g_rt_lock);
    lock->locked = 0;
    pthread_mutex_unlock(&g_rt_lock);
    pthread_mutex_unlock(&lock->m);
}

typedef struct {
    CFIndex version;
    const void *(*retain)(CFAllocatorRef, const void *);
    void (*release)(CFAllocatorRef, const void *);
    CFStringRef (*copyDescription)(const void *);
    Boolean (*equal)(const void *, const void *);
    uintptr_t (*hash)(const void *);
} CFDictionaryKeyCallBacks;

typedef struct {
    CFIndex version;
    const void *(*retain)(CFAllocatorRef, const void *);
    void (*release)(CFAllocatorRef, const void *);
    CFStringRef (*copyDescription)(const void *);
    Boolean (*equal)(const void *, const void *);
} CFDictionaryValueCallBacks;

typedef struct MockCFDict {
    const void **keys;
    const void **vals;
    CFIndex count;
    CFIndex cap;
    CFDictionaryKeyCallBacks kcb;
    CFDictionaryValueCallBacks vcb;
} MockCFDict;
typedef MockCFDict *CFMutableDictionaryRef;

typedef void (*CFNotificationCallback)(CFNotificationCenterRef center, void *observer,
    CFStringRef name, const void *object, CFDictionaryRef userInfo);

@interface NSObject {
@public
    Class isa;
    int _rc;
    int _tracked;
}
+ (id)alloc;
+ (id)allocWithZone:(NSZone *)zone;
+ (Class)class;
- (id)init;
- (id)retain;
- (oneway void)release;
- (id)autorelease;
- (void)dealloc;
- (id)copy;
- (BOOL)isEqual:(id)other;
- (BOOL)respondsToSelector:(SEL)sel;
- (BOOL)conformsToProtocol:(Protocol *)proto;
- (id)performSelector:(SEL)sel;
@end

@interface NSObject (MockUnrec)
- (void)doesNotRecognizeSelector:(SEL)cmd;
@end

@protocol NSDiscardableContent
- (BOOL)beginContentAccess;
- (void)endContentAccess;
- (void)discardContentIfPossible;
- (BOOL)isContentDiscarded;
@end

@interface NSString : NSObject
- (BOOL)isEqualToString:(NSString *)other;
- (const char *)UTF8String;
@end

@interface MockConstString {
    Class isa;
    const char *c_string;
    unsigned int c_len;
}
- (id)retain;
- (oneway void)release;
- (id)autorelease;
- (id)copy;
- (BOOL)isEqual:(id)other;
- (BOOL)isEqualToString:(NSString *)other;
- (BOOL)conformsToProtocol:(Protocol *)proto;
- (const char *)UTF8String;
@end

@interface MockHeapString : NSString {
    char *_buf;
}
+ (MockHeapString *)stringWithCString:(const char *)s;
@end

@interface NSMutableSet : NSObject {
    id *_items;
    NSUInteger _count;
    NSUInteger _cap;
}
- (void)addObject:(id)obj;
- (void)removeObject:(id)obj;
- (void)removeAllObjects;
@end

@interface NSMutableArray : NSObject {
    id *_items;
    NSUInteger _count;
    NSUInteger _cap;
}
- (id)initWithCapacity:(NSUInteger)cap;
- (void)addObject:(id)obj;
- (id)objectAtIndex:(NSUInteger)idx;
- (NSUInteger)count;
- (NSUInteger)countByEnumeratingWithState:(void *)state objects:(id *)stackbuf count:(NSUInteger)len;
@end

@interface NSException : NSObject
+ (void)raise:(id)name format:(id)fmt, ...;
@end
static id NSInvalidArgumentException = nil;

@interface NSNotification : NSObject
@end

@interface NSNotificationCenter : NSObject
+ (NSNotificationCenter *)defaultCenter;
- (void)addObserver:(id)obs selector:(SEL)sel name:(NSString *)name object:(id)obj;
- (void)removeObserver:(id)obs name:(NSString *)name object:(id)obj;
- (void)postNotificationName:(NSString *)name object:(id)obj;
@end

@class NSCache;
@protocol NSObject
@end
@protocol NSCacheDelegate <NSObject>
@optional
- (void)cache:(NSCache *)cache willEvictObject:(id)obj;
@end

@interface NSCache : NSObject {
    CFMutableDictionaryRef _objects;
    NSMutableSet *_discardableObjects;
    NSString *_cacheName;
    NSInteger _countLimit;
    NSInteger _costLimit;
    NSInteger _currentCost;
    BOOL _evictsContent;
    OSSpinLock _accessLock;
    id _delegate;
    struct {
        unsigned willEvictObject : 1;
    } _delegateHas;
}
- (void)setName:(NSString *)n;
- (NSString *)name;
- (void)setDelegate:(id<NSCacheDelegate>)delegate;
- (id<NSCacheDelegate>)delegate;
- (id)objectForKey:(id)key;
- (void)setObject:(id)obj forKey:(id)key;
- (void)setObject:(id)obj forKey:(id)key cost:(NSUInteger)cost;
- (void)removeObjectForKey:(id)key;
- (void)removeAllObjects;
- (void)setTotalCostLimit:(NSUInteger)limit;
- (NSUInteger)totalCostLimit;
- (void)setCountLimit:(NSUInteger)limit;
- (NSUInteger)countLimit;
- (BOOL)evictsObjectsWithDiscardedContent;
- (void)setEvictsObjectsWithDiscardedContent:(BOOL)evicts;
@end

typedef struct { unsigned long state; id *itemsPtr; unsigned long *mutationsPtr; unsigned long extra[5]; } NSFastEnumerationState;

#include "mock-impl.inc"

#define malloc track_malloc
#define calloc track_calloc
#define free track_free

#endif
