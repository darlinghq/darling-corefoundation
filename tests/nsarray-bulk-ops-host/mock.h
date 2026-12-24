/* Host unit-test mock header for NSArray.m stack buffers, O(N) removals, and __NSCFArray bulk ops. */
#pragma once
#include <assert.h>
#include <limits.h>
#include <stdarg.h>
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
typedef unsigned long CFOptionFlags;
typedef unsigned char Boolean;
typedef void *NSZone;
typedef void *CFAllocatorRef;
typedef const void *CFTypeRef;
typedef const void *CFArrayRef;
typedef void *CFMutableArrayRef;
typedef const void *CFStringRef;
typedef struct { NSUInteger location; NSUInteger length; } NSRange;
typedef struct { CFIndex location; CFIndex length; } CFRange;
static inline NSRange NSMakeRange(NSUInteger loc, NSUInteger len) { return (NSRange){loc, len}; }
static inline NSUInteger NSMaxRange(NSRange r) { return r.location + r.length; }
static inline CFRange CFRangeMake(CFIndex loc, CFIndex len) { return (CFRange){loc, len}; }
#define NSNotFound ((NSUInteger)LONG_MAX)
#define NSUIntegerMax ((NSUInteger)-1)
#define UNLIKELY(x) __builtin_expect(!!(x), 0)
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
@class NSString;

/* Minimal block runtime stubs for non-escaping stack blocks under -fobjc-runtime=gcc. */
void *_NSConcreteStackBlock[32];
void *_NSConcreteGlobalBlock[32];
void _Block_object_assign(void *dst, const void *src, const int flags) {
    (void)flags;
    *(void **)dst = (void *)src;
}
void _Block_object_dispose(const void *src, const int flags) { (void)src; (void)flags; }

/* Tracked heap allocations (real malloc/realloc/free captured before macro overrides). */
static size_t g_mallocs = 0, g_frees = 0, g_live_allocs = 0, g_reallocs = 0;
static int g_fail_malloc = 0;
static int g_fail_malloc_after = -1;
static int should_fail_alloc(void) {
    if (g_fail_malloc) return 1;
    if (g_fail_malloc_after == 0) return 1;
    if (g_fail_malloc_after > 0) g_fail_malloc_after--;
    return 0;
}
static void *raw_malloc(size_t n) { return malloc(n); }
static void *raw_calloc(size_t c, size_t n) { return calloc(c, n); }
static void *raw_realloc(void *p, size_t n) { return realloc(p, n); }
static void raw_free(void *p) { free(p); }
static void *track_malloc(size_t n) { if (should_fail_alloc()) return NULL; void *p = raw_malloc(n); if (p) { g_mallocs++; g_live_allocs++; } return p; }
static void *track_calloc(size_t c, size_t n) { if (should_fail_alloc()) return NULL; void *p = raw_calloc(c, n); if (p) { g_mallocs++; g_live_allocs++; } return p; }
static void *track_realloc(void *p, size_t n) { if (should_fail_alloc()) return NULL; void *q = raw_realloc(p, n); if (q) { g_reallocs++; if (!p) { g_mallocs++; g_live_allocs++; } } return q; }
static void track_free(void *p) { if (!p) return; g_frees++; if (g_live_allocs > 0) g_live_allocs--; raw_free(p); }

/* Counters for behavior and complexity verification. */
static NSUInteger g_obj_at_index_calls, g_remove_at_calls, g_cf_replace_calls;
static NSUInteger g_cf_remove_all_calls, g_cf_append_calls, g_nsset_inits;
static NSUInteger g_invalid_mutation_calls, g_live_copy_items, g_dead_messages, g_total_deallocs;

/* Object side table for retain/release/dealloc tracking. */
#define MAX_OBJ 8192
typedef struct { id obj; int rc; int dead; } ObjRec;
static ObjRec g_objs[MAX_OBJ];
static NSUInteger g_nobj = 0;
static int g_table_overflow = 0;
static ObjRec *find_rec(id o) {
    if (!o) return NULL;
    for (NSUInteger i = 0; i < g_nobj; i++) if (g_objs[i].obj == o) return &g_objs[i];
    return NULL;
}
static void track_obj(id o) {
    if (!o) return;
    ObjRec *r = find_rec(o);
    if (r) { r->rc = 1; r->dead = 0; return; }
    if (g_nobj >= MAX_OBJ) { g_table_overflow = 1; return; }
    g_objs[g_nobj++] = (ObjRec){o, 1, 0};
}
static int is_dead(id o) { ObjRec *r = find_rec(o); return r ? r->dead : 0; }
static void check_alive(id o) { if (is_dead(o)) g_dead_messages++; }

@interface NSObject { Class isa; }
+ (id)alloc;
+ (id)allocWithZone:(NSZone *)z;
+ (id)new;
+ (Class)class;
- (Class)class;
- (id)init;
- (id)retain;
- (oneway void)release;
- (id)autorelease;
- (void)dealloc;
- (BOOL)isEqual:(id)other;
- (id)copy;
- (id)copyWithZone:(NSZone *)z;
- (id)performSelector:(SEL)sel withObject:(id)obj;
- (NSUInteger)retainCount;
@end
extern id class_createInstance(Class cls, size_t extra);
extern void object_dispose(id obj);
typedef id (*IMP)(id, SEL, ...);
extern IMP class_getMethodImplementation(Class cls, SEL sel);
@implementation NSObject
+ (id)alloc { return [self allocWithZone:NULL]; }
+ (id)allocWithZone:(NSZone *)z { (void)z; id o = class_createInstance(self, 0); track_obj(o); return o; }
+ (id)new { return [[self alloc] init]; }
+ (Class)class { return self; }
- (Class)class { return *(Class *)(void *)self; }
- (id)init { return self; }
- (id)retain {
    ObjRec *r = find_rec(self);
    if (r) { if (r->dead) g_dead_messages++; r->rc++; }
    return self;
}
- (oneway void)release {
    ObjRec *r = find_rec(self);
    if (!r) return;
    if (r->dead) { g_dead_messages++; return; }
    if (--r->rc == 0) { r->dead = 1; [self dealloc]; }
}
- (id)autorelease { return self; }
- (void)dealloc { g_total_deallocs++; }
- (BOOL)isEqual:(id)other { return self == other; }
- (id)copy { return [self copyWithZone:NULL]; }
- (id)copyWithZone:(NSZone *)z { (void)z; return [self retain]; }
- (id)performSelector:(SEL)sel withObject:(id)obj {
    IMP imp = class_getMethodImplementation(*(Class *)(void *)self, sel);
    return imp(self, sel, obj);
}
- (NSUInteger)retainCount { ObjRec *r = find_rec(self); return r ? (NSUInteger)r->rc : 1; }
@end

/* Root constant string class for @"..." literals (avoids libobjc NXConstantString collision). */
@interface MockConstString { Class isa; char *c_string; unsigned int len; }
- (id)retain;
- (oneway void)release;
- (id)autorelease;
- (BOOL)isEqual:(id)other;
- (const char *)UTF8String;
@end
@implementation MockConstString
- (id)retain { return self; }
- (oneway void)release {}
- (id)autorelease { return self; }
- (BOOL)isEqual:(id)other { return self == other; }
- (const char *)UTF8String { return c_string; }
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
static id NSRangeException = @"NSRangeException", NSInvalidArgumentException = @"NSInvalidArgumentException";
static id NSMallocException = @"NSMallocException", NSInvalidMutationException = @"NSInvalidMutationException";
static void NSInvalidMutation(void) { g_invalid_mutation_calls++; [NSException raise:NSInvalidMutationException format:@"immutable"]; }
static CFStringRef CFStringCreateWithFormat(CFAllocatorRef a, void *opts, CFStringRef fmt, ...) { (void)a; (void)opts; (void)fmt; return (CFStringRef)@"err"; }
static void CFRelease(CFTypeRef p) { (void)p; }
static id mock_objc_getClass(const char *name) { (void)name; return nil; }
static void mock_objc_msgSend_u(id self, SEL sel, NSUInteger arg) { IMP imp = class_getMethodImplementation(*(Class *)(void *)self, sel); ((void (*)(id, SEL, NSUInteger))imp)(self, sel, arg); }
#define objc_msgSend mock_objc_msgSend_u

/* Mock dispatch_apply (synchronous) for NSEnumerationConcurrent verification. */
typedef void *dispatch_queue_t;
#define DISPATCH_QUEUE_PRIORITY_DEFAULT 0
static dispatch_queue_t dispatch_get_global_queue(long prio, unsigned long flags) {
    (void)prio; (void)flags; return NULL;
}
static void dispatch_apply(size_t count, dispatch_queue_t q, void (^block)(size_t)) {
    (void)q;
    for (size_t i = 0; i < count; i++) block(i);
}

/* Mock NSIndexSet (simple sorted list). */
@interface NSIndexSet : NSObject {
@public
    NSUInteger *_idxs;
    NSUInteger _cnt, _cap;
}
+ (id)indexSet;
- (NSUInteger)count;
- (NSUInteger)firstIndex;
- (NSUInteger)indexGreaterThanIndex:(NSUInteger)idx;
- (BOOL)containsIndex:(NSUInteger)idx;
- (void)addIndex:(NSUInteger)idx;
@end
@implementation NSIndexSet
+ (id)indexSet { return [[self alloc] init]; }
- (id)init { self = [super init]; _cap = 16; _idxs = raw_calloc(_cap, sizeof(NSUInteger)); return self; }
- (void)dealloc { raw_free(_idxs); [super dealloc]; }
- (NSUInteger)count { return _cnt; }
- (NSUInteger)firstIndex { return _cnt ? _idxs[0] : NSNotFound; }
- (NSUInteger)indexGreaterThanIndex:(NSUInteger)idx {
    for (NSUInteger i = 0; i < _cnt; i++) if (_idxs[i] > idx) return _idxs[i];
    return NSNotFound;
}
- (BOOL)containsIndex:(NSUInteger)idx {
    for (NSUInteger i = 0; i < _cnt; i++) if (_idxs[i] == idx) return YES;
    return NO;
}
- (void)addIndex:(NSUInteger)idx {
    if ([self containsIndex:idx]) return;
    if (_cnt == _cap) { _cap *= 2; _idxs = raw_realloc(_idxs, _cap * sizeof(NSUInteger)); }
    NSUInteger pos = _cnt;
    while (pos > 0 && _idxs[pos - 1] > idx) { _idxs[pos] = _idxs[pos - 1]; pos--; }
    _idxs[pos] = idx;
    _cnt++;
}
@end
static Class g_mutable_index_set_cls = Nil;
#define objc_getClass(n) ((strcmp((n), "NSMutableIndexSet") == 0) ? g_mutable_index_set_cls : mock_objc_getClass(n))

/* Minimal insertion-sort CFSortIndexes for sortRange: tests. */
static void CFSortIndexes(CFIndex *idxs, CFIndex count, CFOptionFlags opts, CFComparisonResult (^cmp)(CFIndex, CFIndex)) {
    (void)opts;
    for (CFIndex i = 0; i < count; i++) idxs[i] = i;
    for (CFIndex i = 1; i < count; i++) {
        CFIndex key = idxs[i], j = i - 1;
        while (j >= 0 && cmp(idxs[j], key) == NSOrderedDescending) { idxs[j + 1] = idxs[j]; j--; }
        idxs[j + 1] = key;
    }
}

/* Base mock arrays (NSArray, NSMutableArray, __NSCFArray) and NSSet. */
@interface NSArray : NSObject {
@public
    id *_items;
    NSUInteger _cnt, _cap;
}
+ (id)array;
+ (id)arrayWithObjects:(id)firstObj, ...;
+ (id)arrayWithArray:(NSArray *)other;
- (id)initWithObjects:(const id *)objs count:(NSUInteger)cnt;
- (id)initWithObjects:(id)firstObj, ...;
- (id)initWithArray:(NSArray *)other;
- (id)initWithArray:(NSArray *)other range:(NSRange)r copyItems:(BOOL)flag;
- (NSUInteger)count;
- (id)objectAtIndex:(NSUInteger)idx;
- (void)getObjects:(id __unsafe_unretained [])objs range:(NSRange)r;
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)s objects:(id __unsafe_unretained [])buf count:(NSUInteger)len;
- (NSArray *)arrayByAddingObject:(id)obj;
- (NSArray *)arrayByAddingObjectsFromArray:(NSArray *)other;
- (NSArray *)subarrayWithRange:(NSRange)r;
- (void)makeObjectsPerformSelector:(SEL)sel withObject:(id)obj;
- (NSArray *)objectsAtIndexes:(NSIndexSet *)indices;
- (NSUInteger)indexOfObject:(id)obj inRange:(NSRange)r;
- (NSUInteger)indexOfObjectIdenticalTo:(id)obj inRange:(NSRange)r;
- (NSUInteger)indexOfObject:(id)obj;
- (NSUInteger)indexOfObjectIdenticalTo:(id)obj;
- (void)enumerateObjectsWithOptions:(NSEnumerationOptions)opts usingBlock:(void (^)(id, NSUInteger, BOOL *))block;
- (NSUInteger)indexOfObjectWithOptions:(NSEnumerationOptions)opts passingTest:(BOOL (^)(id, NSUInteger, BOOL *))pred;
- (NSIndexSet *)indexesOfObjectsWithOptions:(NSEnumerationOptions)opts passingTest:(BOOL (^)(id, NSUInteger, BOOL *))pred;
@end

@interface NSMutableArray : NSArray {
@public
    BOOL _mutable;
}
- (void)_mutate;
- (void)addObject:(id)obj;
- (void)addObjectsFromArray:(NSArray *)other;
- (void)removeObjectAtIndex:(NSUInteger)idx;
- (void)replaceObjectAtIndex:(NSUInteger)idx withObject:(id)obj;
- (void)insertObject:(id)obj atIndex:(NSUInteger)idx;
- (void)replaceObjectsInRange:(NSRange)range withObjects:(const id *)objects count:(NSUInteger)count;
- (void)setArray:(NSArray *)array;
- (void)removeObject:(id)obj inRange:(NSRange)range;
- (void)removeObject:(id)obj;
- (void)removeObjectIdenticalTo:(id)obj inRange:(NSRange)range;
- (void)removeObjectIdenticalTo:(id)obj;
- (void)removeObjectsInArray:(NSArray *)other;
- (void)sortRange:(NSRange)range options:(NSSortOptions)opts usingComparator:(NSComparator)cmp;
@end

@interface __NSCFArray : NSMutableArray
@end

@interface NSSet : NSObject {
@public
    id *_items;
    NSUInteger _cnt;
}
- (id)initWithArray:(NSArray *)arr;
- (BOOL)containsObject:(id)obj;
@end
@implementation NSSet
- (id)initWithArray:(NSArray *)arr {
    self = [super init];
    g_nsset_inits++;
    NSUInteger n = [arr count];
    _items = n ? raw_malloc(n * sizeof(id)) : NULL;
    _cnt = n;
    for (NSUInteger i = 0; i < n; i++) _items[i] = [[arr objectAtIndex:i] retain];
    return self;
}
- (BOOL)containsObject:(id)obj {
    for (NSUInteger i = 0; i < _cnt; i++)
        if (_items[i] == obj || [_items[i] isEqual:obj]) return YES;
    return NO;
}
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)s objects:(id __unsafe_unretained [])buf count:(NSUInteger)len {
    (void)buf; (void)len;
    if (s->state != 0) return 0;
    s->state = 1;
    s->itemsPtr = _items;
    s->mutationsPtr = &s->extra[0];
    return _cnt;
}
- (void)dealloc {
    for (NSUInteger i = 0; i < _cnt; i++) [_items[i] release];
    raw_free(_items);
    [super dealloc];
}
@end

/* CFArray backing functions operating directly on __NSCFArray. */
static Boolean _CFArrayIsMutable(CFArrayRef a) { return ((__NSCFArray *)a)->_mutable; }
static CFIndex CFArrayGetCount(CFArrayRef a) { return (CFIndex)((NSArray *)a)->_cnt; }
static void CFArrayRemoveAllValues(CFMutableArrayRef a) {
    g_cf_remove_all_calls++;
    NSArray *arr = (NSArray *)a;
    for (NSUInteger i = 0; i < arr->_cnt; i++) [arr->_items[i] release];
    arr->_cnt = 0;
}
static void CFArrayAppendValue(CFMutableArrayRef a, const void *v) {
    g_cf_append_calls++;
    NSArray *arr = (NSArray *)a;
    if (arr->_cnt == arr->_cap) {
        arr->_cap = arr->_cap ? arr->_cap * 2 : 16;
        arr->_items = raw_realloc(arr->_items, arr->_cap * sizeof(id));
    }
    arr->_items[arr->_cnt++] = [(id)v retain];
}
static void CFArrayReplaceValues(CFMutableArrayRef a, CFRange r, const void **vals, CFIndex newCnt) {
    g_cf_replace_calls++;
    NSArray *arr = (NSArray *)a;
    assert(r.location >= 0 && r.length >= 0 && (NSUInteger)r.location <= arr->_cnt && (NSUInteger)r.length <= arr->_cnt - (NSUInteger)r.location);
    assert(newCnt >= 0);
    id *tmp = newCnt ? raw_malloc((size_t)newCnt * sizeof(id)) : NULL;
    for (CFIndex i = 0; i < newCnt; i++) tmp[i] = [(id)vals[i] retain];
    for (CFIndex i = r.location; i < r.location + r.length; i++) [arr->_items[i] release];
    NSUInteger future = arr->_cnt - (NSUInteger)r.length + (NSUInteger)newCnt;
    if (future > arr->_cap) {
        arr->_cap = future * 2;
        arr->_items = raw_realloc(arr->_items, arr->_cap * sizeof(id));
    }
    memmove(arr->_items + r.location + newCnt,
            arr->_items + r.location + r.length,
            (arr->_cnt - (NSUInteger)(r.location + r.length)) * sizeof(id));
    if (newCnt) memcpy(arr->_items + r.location, tmp, (size_t)newCnt * sizeof(id));
    raw_free(tmp);
    arr->_cnt = future;
}
