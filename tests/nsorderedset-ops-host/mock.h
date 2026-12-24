/* Host unit-test mock header for NSOrderedSet.m hashing, stack buffers, bulk ops, and bug fixes. */
#pragma once
#include <assert.h>
#include <limits.h>
#include <stdarg.h>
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
typedef unsigned long NSUInteger;
typedef long NSInteger;
typedef long CFIndex;
typedef unsigned long CFHashCode;
typedef unsigned long CFOptionFlags;
typedef unsigned char Boolean;
typedef void *NSZone;
typedef void *CFAllocatorRef;
typedef const void *CFTypeRef;
typedef const void *CFStringRef;
typedef struct { NSUInteger location; NSUInteger length; } NSRange;
static inline NSRange NSMakeRange(NSUInteger loc, NSUInteger len) { return (NSRange){loc, len}; }
static inline NSUInteger NSMaxRange(NSRange r) { return r.location + r.length; }
static inline BOOL NSLocationInRange(NSUInteger loc, NSRange r) { return loc >= r.location && (loc - r.location) < r.length; }
#define NSNotFound ((NSUInteger)LONG_MAX)
#define NSUIntegerMax ((NSUInteger)-1)
#define NSIntegerMin LONG_MIN
#define CF_PRIVATE
#define kCFAllocatorDefault NULL
#define CFSTR(x) ((CFStringRef)(@x))
#define NSSortStable 1
typedef NSUInteger NSSortOptions;
typedef NSUInteger NSEnumerationOptions;
#define NSEnumerationConcurrent (1UL << 0)
#define NSEnumerationReverse (1UL << 1)
typedef NSInteger NSComparisonResult;
typedef CFIndex CFComparisonResult;
#define NSOrderedAscending (-1L)
#define NSOrderedSame 0L
#define NSOrderedDescending 1L
typedef NSComparisonResult (^NSComparator)(id obj1, id obj2);
typedef struct { unsigned long state; id __unsafe_unretained *itemsPtr; unsigned long *mutationsPtr; unsigned long extra[5]; } NSFastEnumerationState;
typedef unsigned long __CFOnceToken;
#define CF_ONCE_BEGIN(once) do { if (!(once)) { (once) = 1;
#define CF_ONCE_END(once) } } while (0)
#define SINGLETON_RR() - (id)retain { return self; } - (oneway void)release {} - (id)autorelease { return self; } - (NSUInteger)retainCount { return NSUIntegerMax; }
#define DEBUG_BREAK() do {} while (0)
#define NSRequestConcreteImplementation() [NSException raise:NSInvalidArgumentException format:@"abstract"]
#define NSCapacityCheck(cap, limit, fmt, ...) do { (void)(cap); (void)(limit); } while (0)
#define NS_REQUIRES_NIL_TERMINATION
#define __BLOCKS__ 1
#define NS_BLOCKS_AVAILABLE 1
@class NSString;

/* Minimal block runtime stubs for non-escaping stack blocks under -fobjc-runtime=gcc. */
void *_NSConcreteStackBlock[32];
void *_NSConcreteGlobalBlock[32];
void _Block_object_assign(void *dst, const void *src, const int flags) { (void)flags; *(void **)dst = (void *)src; }
void _Block_object_dispose(const void *src, const int flags) { (void)src; (void)flags; }

/* Tracked heap allocations. */
static size_t g_mallocs = 0, g_frees = 0, g_live_allocs = 0;
static int g_fail_alloc = 0, g_fail_alloc_after = -1, g_fail_cf_alloc = 0;
static int should_fail_alloc(void) {
    if (g_fail_alloc) return 1;
    if (g_fail_alloc_after == 0) return 1;
    if (g_fail_alloc_after > 0) g_fail_alloc_after--;
    return 0;
}
static void *raw_malloc(size_t n) { return malloc(n); }
static void *raw_calloc(size_t c, size_t n) { return calloc(c, n); }
static void *raw_free_wrap(void *p) { free(p); return NULL; }
static void *track_malloc(size_t n) { if (should_fail_alloc()) return NULL; void *p = raw_malloc(n); if (p) { g_mallocs++; g_live_allocs++; } return p; }
static void *track_calloc(size_t c, size_t n) { if (should_fail_alloc()) return NULL; void *p = raw_calloc(c, n); if (p) { g_mallocs++; g_live_allocs++; } return p; }
static void track_free(void *p) { if (!p) return; g_frees++; if (g_live_allocs > 0) g_live_allocs--; raw_free_wrap(p); }

/* Counters. */
static NSUInteger g_hash_calls, g_eq_calls, g_copy_calls, g_live_copies, g_dead_messages, g_total_deallocs;
static int g_copy_throw_after = -1;
static int g_hash_throw_after = -1;
static NSUInteger g_set_capacity_calls, g_last_set_capacity, g_find_calls, g_add_calls, g_remove_calls, g_remove_all_calls;
static NSUInteger g_array_remove_at_calls, g_array_remove_range_calls, g_array_remove_all_calls, g_array_idx_ident_calls;

/* Side table for object RC + indexed ivars. */
#define MAX_OBJ 8192
typedef struct { id obj; int rc; int dead; void *ivars; int cf_alloc; } ObjRec;
static ObjRec g_objs[MAX_OBJ];
static NSUInteger g_nobj = 0;
static ObjRec *find_rec(id o) {
    if (!o) return NULL;
    for (NSUInteger i = 0; i < g_nobj; i++) if (g_objs[i].obj == o) return &g_objs[i];
    return NULL;
}
static void track_obj_iv(id o, void *ivars, int cf_alloc) {
    if (!o) return;
    ObjRec *r = find_rec(o);
    if (r) { r->rc = 1; r->dead = 0; r->ivars = ivars; r->cf_alloc = cf_alloc; return; }
    assert(g_nobj < MAX_OBJ);
    g_objs[g_nobj++] = (ObjRec){o, 1, 0, ivars, cf_alloc};
}
static void *object_getIndexedIvars(id o) { ObjRec *r = find_rec(o); assert(r && r->ivars); return r->ivars; }

extern id class_createInstance(Class cls, size_t extra);
extern size_t class_getInstanceSize(Class cls);
typedef id (*IMP)(id, SEL, ...);
extern IMP class_getMethodImplementation(Class cls, SEL sel);

static id ___CFAllocateObject2(Class cls, size_t extra) {
    if (g_fail_cf_alloc) return nil;
    size_t sz = class_getInstanceSize(cls);
    size_t total = sz + extra;
    unsigned char *mem = (unsigned char *)raw_calloc(1, total);
    if (!mem) return nil;
    id o = (id)(void *)mem;
    *(Class *)(void *)o = cls;
    track_obj_iv(o, extra ? (void *)(mem + sz) : NULL, 1);
    return o;
}

@interface NSObject { Class isa; }
+ (id)alloc; + (id)allocWithZone:(NSZone *)z; + (id)new; + (Class)class;
- (Class)class; - (id)init; - (id)retain; - (oneway void)release; - (id)autorelease; - (void)dealloc;
- (BOOL)isEqual:(id)other; - (NSUInteger)hash; - (id)copy; - (id)copyWithZone:(NSZone *)z;
- (NSUInteger)retainCount; - (BOOL)isNSOrderedSet__;
@end
@implementation NSObject
+ (id)alloc { return [self allocWithZone:NULL]; }
+ (id)allocWithZone:(NSZone *)z { (void)z; id o = class_createInstance(self, 0); track_obj_iv(o, NULL, 0); return o; }
+ (id)new { return [[self alloc] init]; }
+ (Class)class { return self; }
- (Class)class { return *(Class *)(void *)self; }
- (id)init { return self; }
- (id)retain { ObjRec *r = find_rec(self); if (r) { if (r->dead) g_dead_messages++; r->rc++; } return self; }
- (oneway void)release { ObjRec *r = find_rec(self); if (!r) return; if (r->dead) { g_dead_messages++; return; } if (--r->rc == 0) { r->dead = 1; [self dealloc]; } }
- (id)autorelease { return self; }
- (void)dealloc { g_total_deallocs++; }
- (BOOL)isEqual:(id)other { return self == other; }
- (NSUInteger)hash { return (NSUInteger)(uintptr_t)self; }
- (id)copy { return [self copyWithZone:NULL]; }
- (id)copyWithZone:(NSZone *)z { (void)z; return [self retain]; }
- (NSUInteger)retainCount { ObjRec *r = find_rec(self); return r ? (NSUInteger)r->rc : 1; }
- (BOOL)isNSOrderedSet__ { return NO; }
@end
static const char *object_getClassName(id o) { (void)o; return "Mock"; }

static id CFRetain(CFTypeRef p) { return [(id)p retain]; }
static void CFRelease(CFTypeRef p) { [(id)p release]; }

@interface MockConstString { Class isa; char *c_string; unsigned int len; }
- (id)retain; - (oneway void)release; - (id)autorelease; - (BOOL)isEqual:(id)other; - (const char *)UTF8String;
@end
@implementation MockConstString
- (id)retain { return self; } - (oneway void)release {} - (id)autorelease { return self; }
- (BOOL)isEqual:(id)other { return self == other; } - (const char *)UTF8String { return c_string; }
@end

@interface NSException : NSObject { id _name; }
+ (void)raise:(id)name format:(id)fmt, ...;
+ (id)exceptionWithName:(id)name reason:(id)reason userInfo:(id)info;
- (id)name;
@end
@implementation NSException
+ (void)raise:(id)name format:(id)fmt, ... { (void)fmt; NSException *e = [self alloc]; e->_name = name; @throw e; }
+ (id)exceptionWithName:(id)name reason:(id)reason userInfo:(id)info { (void)reason; (void)info; NSException *e = [self alloc]; e->_name = name; return e; }
- (id)name { return _name; }
@end
static id NSRangeException = @"NSRangeException", NSInvalidArgumentException = @"NSInvalidArgumentException", NSMallocException = @"NSMallocException";
static CFStringRef CFStringCreateWithFormat(CFAllocatorRef a, void *opts, CFStringRef fmt, ...) { (void)a; (void)opts; (void)fmt; return (CFStringRef)@"err"; }
@interface NSObject (MockUnrec)
- (void)doesNotRecognizeSelector:(SEL)cmd;
@end
@implementation NSObject (MockUnrec)
- (void)doesNotRecognizeSelector:(SEL)cmd { (void)cmd; [NSException raise:NSInvalidArgumentException format:@"unrecognized"]; }
@end

@interface MockObj : NSObject { @public NSInteger _val; NSUInteger _h; BOOL _isCopy; }
+ (instancetype)val:(NSInteger)v hash:(NSUInteger)h;
- (NSInteger)val;
@end
@implementation MockObj
+ (instancetype)val:(NSInteger)v hash:(NSUInteger)h { MockObj *o = [self new]; o->_val = v; o->_h = h; return o; }
- (NSInteger)val { return _val; }
- (NSUInteger)hash {
    g_hash_calls++;
    if (g_hash_throw_after == 0) { g_hash_throw_after = -1; [NSException raise:@"MockHashThrow" format:@"boom"]; }
    if (g_hash_throw_after > 0) g_hash_throw_after--;
    return _h;
}
- (BOOL)isEqual:(id)other {
    g_eq_calls++;
    if (!other || *(Class *)(void *)other != [MockObj class]) return NO;
    return _val == ((MockObj *)other)->_val;
}
- (id)copyWithZone:(NSZone *)z {
    (void)z;
    g_copy_calls++;
    if (g_copy_throw_after == 0) [NSException raise:@"MockCopyThrow" format:@"boom"];
    if (g_copy_throw_after > 0) g_copy_throw_after--;
    MockObj *c = [MockObj val:_val hash:_h];
    c->_isCopy = YES;
    g_live_copies++;
    return c;
}
- (void)dealloc { if (_isCopy) g_live_copies--; [super dealloc]; }
@end

/* Minimal CFBasicHash mock matching indirect-key semantics used by __NSOrderedSetM. */
#define kCFBasicHashIndirectKeys (1UL << 12)
#define kCFBasicHashExponentialHashing (3UL << 13)
typedef struct { CFIndex idx; uintptr_t weak_key; uintptr_t weak_value; uintptr_t count; } CFBasicHashBucket;
typedef struct {
    uintptr_t (*retainValue)(CFAllocatorRef, uintptr_t);
    void (*releaseValue)(CFAllocatorRef, uintptr_t);
    Boolean (*equateKeys)(uintptr_t, uintptr_t);
    CFHashCode (*hashKey)(uintptr_t);
    uintptr_t (*getIndirectKey)(uintptr_t);
} CFBasicHashCallbacks;
@interface MockBasicHash : NSObject {
    @public CFBasicHashCallbacks _cb; uintptr_t *_vals; size_t _cap, _cnt;
}
@end
@implementation MockBasicHash
- (void)dealloc { raw_free_wrap(_vals); [super dealloc]; }
@end
typedef MockBasicHash *CFBasicHashRef;
typedef const MockBasicHash *CFConstBasicHashRef;
static CFBasicHashRef CFBasicHashCreate(CFAllocatorRef a, CFOptionFlags f, const CFBasicHashCallbacks *cb) {
    (void)a; (void)f;
    MockBasicHash *ht = [MockBasicHash new];
    ht->_cb = *cb; ht->_cap = 16; ht->_vals = (uintptr_t *)raw_calloc(16, sizeof(uintptr_t));
    return ht;
}
static void CFBasicHashSetCapacity(CFBasicHashRef ht, CFIndex cap) {
    g_set_capacity_calls++; g_last_set_capacity = (NSUInteger)cap;
    if ((size_t)cap > ht->_cap) {
        ht->_vals = (uintptr_t *)realloc(ht->_vals, (size_t)cap * sizeof(uintptr_t));
        memset(ht->_vals + ht->_cap, 0, ((size_t)cap - ht->_cap) * sizeof(uintptr_t));
        ht->_cap = (size_t)cap;
    }
}
static CFBasicHashBucket CFBasicHashFindBucket(CFConstBasicHashRef ht, uintptr_t key) {
    g_find_calls++;
    CFHashCode h = ht->_cb.hashKey ? ht->_cb.hashKey(key) : 0;
    for (size_t i = 0; i < ht->_cnt; i++) {
        uintptr_t v = ht->_vals[i];
        uintptr_t k = ht->_cb.getIndirectKey ? ht->_cb.getIndirectKey(v) : v;
        if (k == key || ((!ht->_cb.hashKey || ht->_cb.hashKey(k) == h) && ht->_cb.equateKeys(k, key)))
            return (CFBasicHashBucket){(CFIndex)i, k, v, 1};
    }
    return (CFBasicHashBucket){-1, 0, 0, 0};
}
static Boolean CFBasicHashAddValue(CFBasicHashRef ht, uintptr_t key, uintptr_t val) {
    g_add_calls++;
    if (CFBasicHashFindBucket(ht, key).count != 0) return 0;
    if (ht->_cnt == ht->_cap) CFBasicHashSetCapacity(ht, (CFIndex)(ht->_cap * 2));
    ht->_vals[ht->_cnt++] = val;
    return 1;
}
static CFIndex CFBasicHashRemoveValue(CFBasicHashRef ht, uintptr_t key) {
    g_remove_calls++;
    CFBasicHashBucket b = CFBasicHashFindBucket(ht, key); if (b.count == 0) return 0;
    memmove(&ht->_vals[b.idx], &ht->_vals[b.idx + 1], (ht->_cnt - (size_t)b.idx - 1) * sizeof(uintptr_t));
    ht->_cnt--; return 1;
}
static void CFBasicHashRemoveAllValues(CFBasicHashRef ht) { g_remove_all_calls++; ht->_cnt = 0; }

/* Minimal dispatch_apply + sort mocks. */
typedef void *dispatch_queue_t;
#define DISPATCH_QUEUE_PRIORITY_DEFAULT 0
static dispatch_queue_t dispatch_get_global_queue(long p, unsigned long f) { (void)p; (void)f; return NULL; }
static void dispatch_apply(size_t n, dispatch_queue_t q, void (^b)(size_t)) { (void)q; for (size_t i = 0; i < n; i++) b(i); }
static void CFSortIndexes(CFIndex *indexes, CFIndex count, CFOptionFlags opts, CFComparisonResult (^cmp)(CFIndex, CFIndex)) {
    (void)opts;
    for (CFIndex i = 0; i < count; i++) indexes[i] = i;
    for (CFIndex i = 1; i < count; i++) {
        CFIndex key = indexes[i], j = i - 1;
        while (j >= 0 && cmp(indexes[j], key) > 0) { indexes[j + 1] = indexes[j]; j--; }
        indexes[j + 1] = key;
    }
}

/* Minimal NSArray, NSMutableArray, NSSet, NSEnumerator, NSIndexSet. */
@interface NSArray : NSObject { @public id *_items; NSUInteger _cnt, _cap; }
+ (instancetype)array; + (instancetype)arrayWithObjects:(const id *)objs count:(NSUInteger)cnt;
- (instancetype)initWithObjects:(const id *)objs count:(NSUInteger)cnt;
- (NSUInteger)count; - (id)objectAtIndex:(NSUInteger)i; - (void)getObjects:(id *)buf range:(NSRange)r;
- (NSUInteger)indexOfObjectIdenticalTo:(id)obj;
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)st objects:(id *)buf count:(NSUInteger)len;
@end
@implementation NSArray
+ (instancetype)array { return [[self alloc] initWithObjects:NULL count:0]; }
+ (instancetype)arrayWithObjects:(const id *)objs count:(NSUInteger)cnt { return [[self alloc] initWithObjects:objs count:cnt]; }
- (instancetype)initWithObjects:(const id *)objs count:(NSUInteger)cnt {
    _cnt = cnt; _cap = cnt ? cnt : 4;
    _items = (id *)raw_calloc(_cap, sizeof(id));
    for (NSUInteger i = 0; i < cnt; i++) _items[i] = [objs[i] retain];
    return self;
}
- (void)dealloc { for (NSUInteger i = 0; i < _cnt; i++) [_items[i] release]; raw_free_wrap(_items); [super dealloc]; }
- (NSUInteger)count { return _cnt; }
- (id)objectAtIndex:(NSUInteger)i { return _items[i]; }
- (void)getObjects:(id *)buf range:(NSRange)r { if (r.length) memcpy(buf, _items + r.location, r.length * sizeof(id)); }
- (NSUInteger)indexOfObjectIdenticalTo:(id)obj {
    g_array_idx_ident_calls++;
    for (NSUInteger i = 0; i < _cnt; i++) if (_items[i] == obj) return i;
    return NSNotFound;
}
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)st objects:(id *)buf count:(NSUInteger)len {
    (void)buf; (void)len; if (st->state) return 0; st->state = -1; st->itemsPtr = _items; st->mutationsPtr = &st->extra[0]; return _cnt;
}
@end
@interface NSMutableArray : NSArray
- (instancetype)initWithCapacity:(NSUInteger)cap; - (void)_mutate; - (void)addObject:(id)obj;
- (void)insertObject:(id)obj atIndex:(NSUInteger)i; - (void)replaceObjectAtIndex:(NSUInteger)i withObject:(id)obj;
- (void)removeObjectAtIndex:(NSUInteger)i; - (void)removeObjectsInRange:(NSRange)r; - (void)removeAllObjects;
@end
@implementation NSMutableArray
- (instancetype)initWithCapacity:(NSUInteger)cap { _cnt = 0; _cap = cap ? cap : 4; _items = (id *)raw_calloc(_cap, sizeof(id)); return self; }
- (void)_mutate {}
- (void)insertObject:(id)obj atIndex:(NSUInteger)i {
    if (_cnt == _cap) { _cap *= 2; _items = (id *)realloc(_items, _cap * sizeof(id)); }
    if (i < _cnt) memmove(_items + i + 1, _items + i, (_cnt - i) * sizeof(id));
    _items[i] = [obj retain]; _cnt++;
}
- (void)addObject:(id)obj { [self insertObject:obj atIndex:_cnt]; }
- (void)replaceObjectAtIndex:(NSUInteger)i withObject:(id)obj { id old = _items[i]; _items[i] = [obj retain]; [old release]; }
- (void)removeObjectAtIndex:(NSUInteger)i {
    g_array_remove_at_calls++; id old = _items[i];
    if (i + 1 < _cnt) memmove(_items + i, _items + i + 1, (_cnt - i - 1) * sizeof(id));
    _cnt--; [old release];
}
- (void)removeObjectsInRange:(NSRange)r {
    g_array_remove_range_calls++;
    for (NSUInteger i = 0; i < r.length; i++) [_items[r.location + i] release];
    if (r.location + r.length < _cnt) memmove(_items + r.location, _items + r.location + r.length, (_cnt - r.location - r.length) * sizeof(id));
    _cnt -= r.length;
}
- (void)removeAllObjects { g_array_remove_all_calls++; for (NSUInteger i = 0; i < _cnt; i++) [_items[i] release]; _cnt = 0; }
@end
@interface NSSet : NSObject { @public id *_items; NSUInteger _cnt; }
+ (instancetype)setWithObjects:(const id *)objs count:(NSUInteger)cnt;
- (NSUInteger)count; - (BOOL)containsObject:(id)obj; - (void)getObjects:(id *)buf count:(NSUInteger)cnt;
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)st objects:(id *)buf count:(NSUInteger)len;
@end
@implementation NSSet
+ (instancetype)setWithObjects:(const id *)objs count:(NSUInteger)cnt {
    NSSet *s = [self new]; s->_cnt = cnt; s->_items = (id *)raw_calloc(cnt ? cnt : 1, sizeof(id));
    for (NSUInteger i = 0; i < cnt; i++) s->_items[i] = [objs[i] retain];
    return s;
}
- (void)dealloc { for (NSUInteger i = 0; i < _cnt; i++) [_items[i] release]; raw_free_wrap(_items); [super dealloc]; }
- (NSUInteger)count { return _cnt; }
- (BOOL)containsObject:(id)obj { for (NSUInteger i = 0; i < _cnt; i++) if (_items[i] == obj || [_items[i] isEqual:obj]) return YES; return NO; }
- (void)getObjects:(id *)buf count:(NSUInteger)cnt { if (cnt) memcpy(buf, _items, cnt * sizeof(id)); }
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)st objects:(id *)buf count:(NSUInteger)len {
    (void)buf; (void)len; if (st->state) return 0; st->state = -1; st->itemsPtr = _items; st->mutationsPtr = &st->extra[0]; return _cnt;
}
@end
@interface NSEnumerator : NSObject
- (id)nextObject;
@end
@implementation NSEnumerator
- (id)nextObject { return nil; }
@end

@interface NSMutableIndexSet : NSObject { @public NSUInteger _idxs[512]; NSUInteger _cnt; }
- (void)addIndex:(NSUInteger)i; - (NSUInteger)count; - (BOOL)containsIndex:(NSUInteger)i; - (NSUInteger)lastIndex;
- (void)enumerateRangesUsingBlock:(void (^)(NSRange, BOOL *))blk;
- (void)enumerateRangesWithOptions:(NSEnumerationOptions)opts usingBlock:(void (^)(NSRange, BOOL *))blk;
@end
@implementation NSMutableIndexSet
- (void)addIndex:(NSUInteger)i { if (![self containsIndex:i]) _idxs[_cnt++] = i; }
- (NSUInteger)count { return _cnt; }
- (BOOL)containsIndex:(NSUInteger)i { for (NSUInteger k = 0; k < _cnt; k++) if (_idxs[k] == i) return YES; return NO; }
- (NSUInteger)lastIndex { NSUInteger m = 0; for (NSUInteger k = 0; k < _cnt; k++) if (_idxs[k] > m) m = _idxs[k]; return _cnt ? m : NSNotFound; }
- (void)enumerateRangesUsingBlock:(void (^)(NSRange, BOOL *))blk {
    BOOL stop = NO;
    for (NSUInteger k = 0; k < _cnt && !stop; k++) blk(NSMakeRange(_idxs[k], 1), &stop);
}
- (void)enumerateRangesWithOptions:(NSEnumerationOptions)opts usingBlock:(void (^)(NSRange, BOOL *))blk {
    BOOL stop = NO;
    if (opts & NSEnumerationReverse) { for (NSUInteger k = _cnt; k > 0 && !stop; k--) blk(NSMakeRange(_idxs[k - 1], 1), &stop); }
    else [self enumerateRangesUsingBlock:blk];
}
@end
@class NSIndexSet;
static id mock_objc_getClass(const char *name) { (void)name; return [NSMutableIndexSet class]; }
static void mock_objc_msgSend_u(id self, SEL sel, NSUInteger arg) { void *fn = (void *)class_getMethodImplementation(*(Class *)(void *)self, sel); ((void (*)(id, SEL, NSUInteger))fn)(self, sel, arg); }
#define objc_getClass mock_objc_getClass
#define objc_msgSend mock_objc_msgSend_u
#define NSIndexSet NSMutableIndexSet
