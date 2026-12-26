//
//  NSCache.m
//  CoreFoundation
//
//  Copyright (c) 2014 Apportable. All rights reserved.
//

#import <CoreFoundation/CoreFoundation.h>
#include "CFOnce.h"
#import <CoreFoundation/CFNotificationCenter.h>
#import <Foundation/Foundation.h>
#import <libkern/OSAtomic.h>
#import <objc/runtime.h>
#include <pthread.h>
#include <stdlib.h>
#import <Foundation/NSLegacyIvarAccess.h>

extern id objc_storeWeak(id *location, id newObj);
extern void objc_destroyWeak(id *location);
extern id objc_loadWeakRetained(id *location);

@interface _NSCacheObject : NSObject {
@public
    id _object;
    NSUInteger _cost;
    BOOL _discardable;
    id _key;
    _NSCacheObject *_prev;
    _NSCacheObject *_next;
}

- (id)initWithObject:(id)object key:(id)key cost:(NSUInteger)cost discardable:(BOOL)discardable;

@end

@implementation _NSCacheObject

- (id)initWithObject:(id)object key:(id)key cost:(NSUInteger)cost discardable:(BOOL)discardable
{
    self = [super init];
    if (self)
    {
        _object = [object retain];
        _key = [key retain];
        _cost = cost;
        _discardable = discardable;
        _prev = nil;
        _next = nil;
    }
    return self;
}

- (void)dealloc
{
    [_key release];
    _key = nil;
    [_object release];
    _object = nil;
    [super dealloc];
}

@end

@interface _NSCacheLRU : NSObject {
@public
    _NSCacheObject *_head;
    _NSCacheObject *_tail;
    NSUInteger _costHigh;
}
@end

@implementation _NSCacheLRU
@end

static inline void _lruPushFront(_NSCacheLRU *lru, _NSCacheObject *node)
{
    node->_prev = nil;
    node->_next = lru->_head;
    if (lru->_head != nil)
    {
        lru->_head->_prev = node;
    }
    else
    {
        lru->_tail = node;
    }
    lru->_head = node;
}

static inline void _lruRemove(_NSCacheLRU *lru, _NSCacheObject *node)
{
    if (node->_prev != nil)
    {
        node->_prev->_next = node->_next;
    }
    else
    {
        lru->_head = node->_next;
    }
    if (node->_next != nil)
    {
        node->_next->_prev = node->_prev;
    }
    else
    {
        lru->_tail = node->_prev;
    }
    node->_prev = nil;
    node->_next = nil;
}

static inline void _lruMoveToFront(_NSCacheLRU *lru, _NSCacheObject *node)
{
    if (lru->_head == node)
    {
        return;
    }
    _lruRemove(lru, node);
    _lruPushFront(lru, node);
}

static void didReceiveMemoryWarning(CFNotificationCenterRef center, void *observer, CFStringRef name, const void *object, CFDictionaryRef userInfo);
static void didEnterBackground(CFNotificationCenterRef center, void *observer, CFStringRef name, const void *object, CFDictionaryRef userInfo);

static pthread_mutex_t sLiveCachesLock = PTHREAD_MUTEX_INITIALIZER;
static CFMutableDictionaryRef sLiveCaches = NULL;

static NSCache *_loadLiveCache(void *observer)
{
    NSCache *cache = nil;
    pthread_mutex_lock(&sLiveCachesLock);
    id *weakSlot = (sLiveCaches != NULL) ? (id *)CFDictionaryGetValue(sLiveCaches, observer) : NULL;
    if (weakSlot != NULL)
    {
        cache = (NSCache *)objc_loadWeakRetained(weakSlot);
    }
    pthread_mutex_unlock(&sLiveCachesLock);
    return cache;
}

@interface NSCache ()
- (BOOL)evictsObjectsWhenApplicationEntersBackground;
- (void)setEvictsObjectsWhenApplicationEntersBackground:(BOOL)evicts;
- (void)_didEnterBackgroundNotification:(NSNotification *)note;
- (id)_retainedEvictDelegate:(id)initial initialFlag:(BOOL)initialFlag first:(BOOL)first;
@end

@implementation NSCache

static inline void _addCost(NSCache *self, _NSCacheLRU *lru, NSUInteger cost)
{
    NSUInteger lo = (NSUInteger)NS_EXTRA(NSCache, self)->_currentCost;
    NSUInteger newLo = lo + cost;
    if (newLo < lo)
    {
        lru->_costHigh++;
    }
    NS_EXTRA(NSCache, self)->_currentCost = (NSInteger)newLo;
}

static inline void _subCost(NSCache *self, _NSCacheLRU *lru, NSUInteger cost)
{
    NSUInteger lo = (NSUInteger)NS_EXTRA(NSCache, self)->_currentCost;
    if (lo < cost)
    {
        if (lru->_costHigh > 0)
        {
            lru->_costHigh--;
        }
        else
        {
            NS_EXTRA(NSCache, self)->_currentCost = 0;
            return;
        }
    }
    NS_EXTRA(NSCache, self)->_currentCost = (NSInteger)(lo - cost);
}

- (id)init
{
    self = [super init];

    if (self)
    {
        NS_EXTRA(NSCache, self)->_cacheName = [@"" copy];
        NS_EXTRA(NSCache, self)->_countLimit = 0;
        NS_EXTRA(NSCache, self)->_costLimit = 0;
        NS_EXTRA(NSCache, self)->_currentCost = 0;
        NS_EXTRA(NSCache, self)->_evictsContent = YES;
        NS_EXTRA(NSCache, self)->_accessLock = OS_SPINLOCK_INIT;
        _delegate = nil;
        // Reuse existing _discardableObjects ivar slot to keep NSCache.h ABI unchanged.
        NS_EXTRA(NSCache, self)->_discardableObjects = (id)[[_NSCacheLRU alloc] init];
        NS_EXTRA(NSCache, self)->_objects = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        NS_EXTRA(NSCache, self)->_delegateHas.willEvictObject = 0;
        id *weakSlot = (id *)calloc(1, sizeof(id));
        if (weakSlot != NULL) {
            objc_storeWeak(weakSlot, self);
            BOOL inserted = NO;
            pthread_mutex_lock(&sLiveCachesLock);
            if (sLiveCaches == NULL) {
                CFDictionaryKeyCallBacks keyCB = {0, NULL, NULL, NULL, NULL, NULL};
                CFDictionaryValueCallBacks valCB = {0, NULL, NULL, NULL, NULL};
                sLiveCaches = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &keyCB, &valCB);
            }
            if (sLiveCaches != NULL) {
                CFDictionarySetValue(sLiveCaches, self, weakSlot);
                inserted = YES;
            }
            pthread_mutex_unlock(&sLiveCachesLock);
            if (!inserted) {
                objc_destroyWeak(weakSlot);
                free(weakSlot);
            }
        }
        CFNotificationCenterAddObserver(CFNotificationCenterGetLocalCenter(), self, &didReceiveMemoryWarning, CFSTR("UIApplicationDidReceiveMemoryWarningNotification"), NULL, CFNotificationSuspensionBehaviorDeliverImmediately);
        CFNotificationCenterAddObserver(CFNotificationCenterGetLocalCenter(), self, &didEnterBackground, CFSTR("UIApplicationDidEnterBackgroundNotification"), NULL, CFNotificationSuspensionBehaviorDeliverImmediately);
        Class ncClass = objc_lookUpClass("NSNotificationCenter");
        if (ncClass != Nil) {
            id defaultCenter = [ncClass performSelector:@selector(defaultCenter)];
            [defaultCenter addObserver:self
                              selector:@selector(_didEnterBackgroundNotification:)
                                  name:@"UIApplicationDidEnterBackgroundNotification"
                                object:nil];
        }
    }

    return self;
}

- (void)dealloc
{
    id *weakSlot = NULL;
    pthread_mutex_lock(&sLiveCachesLock);
    if (sLiveCaches != NULL) {
        weakSlot = (id *)CFDictionaryGetValue(sLiveCaches, self);
        if (weakSlot != NULL) {
            CFDictionaryRemoveValue(sLiveCaches, self);
        }
    }
    pthread_mutex_unlock(&sLiveCachesLock);
    if (weakSlot != NULL) {
        objc_destroyWeak(weakSlot);
        free(weakSlot);
    }
    Class ncClass = objc_lookUpClass("NSNotificationCenter");
    if (ncClass != Nil) {
        id defaultCenter = [ncClass performSelector:@selector(defaultCenter)];
        [defaultCenter removeObserver:self
                                 name:@"UIApplicationDidEnterBackgroundNotification"
                               object:nil];
    }
    CFNotificationCenterRemoveObserver(CFNotificationCenterGetLocalCenter(), self, CFSTR("UIApplicationDidReceiveMemoryWarningNotification"), NULL);
    CFNotificationCenterRemoveObserver(CFNotificationCenterGetLocalCenter(), self, CFSTR("UIApplicationDidEnterBackgroundNotification"), NULL);
    [NS_EXTRA(NSCache, self)->_cacheName release];
    NS_EXTRA(NSCache, self)->_cacheName = nil;
    if (NS_EXTRA(NSCache, self)->_discardableObjects != nil) {
        _NSCacheLRU *lru = (_NSCacheLRU *)NS_EXTRA(NSCache, self)->_discardableObjects;
        lru->_head = nil;
        lru->_tail = nil;
        [NS_EXTRA(NSCache, self)->_discardableObjects release];
        NS_EXTRA(NSCache, self)->_discardableObjects = nil;
    }
    if (NS_EXTRA(NSCache, self)->_objects != NULL) {
        CFRelease(NS_EXTRA(NSCache, self)->_objects);
        NS_EXTRA(NSCache, self)->_objects = NULL;
    }
    _delegate = nil;
    NS_EXTRA_FREE(NSCache, self);
    [super dealloc];
}

- (id)_retainedEvictDelegate:(id)initial initialFlag:(BOOL)initialFlag first:(BOOL)first
{
    if (!initialFlag)
    {
        return nil;
    }
    if (first)
    {
        return initial;
    }
    OSSpinLockLock(&NS_EXTRA(NSCache, self)->_accessLock);
    id d = (_delegate != nil && NS_EXTRA(NSCache, self)->_delegateHas.willEvictObject) ? [_delegate retain] : nil;
    OSSpinLockUnlock(&NS_EXTRA(NSCache, self)->_accessLock);
    return d;
}

/** properties */

- (NSString *)name
{
    OSSpinLockLock(&NS_EXTRA(NSCache, self)->_accessLock);
    NSString *result = [NS_EXTRA(NSCache, self)->_cacheName retain];
    OSSpinLockUnlock(&NS_EXTRA(NSCache, self)->_accessLock);
    return [result autorelease];
}

- (void)setName:(NSString *)name
{
    if (!name)
    {
        return;
    }
    OSSpinLockLock(&NS_EXTRA(NSCache, self)->_accessLock);
    BOOL samePtr = (NS_EXTRA(NSCache, self)->_cacheName == name);
    OSSpinLockUnlock(&NS_EXTRA(NSCache, self)->_accessLock);
    if (samePtr)
    {
        return;
    }
    NSString *newCopy = [name copy];
    OSSpinLockLock(&NS_EXTRA(NSCache, self)->_accessLock);
    NSString *oldName = NS_EXTRA(NSCache, self)->_cacheName;
    NS_EXTRA(NSCache, self)->_cacheName = newCopy;
    OSSpinLockUnlock(&NS_EXTRA(NSCache, self)->_accessLock);
    [oldName release];
}

- (void)setEvictsObjectsWithDiscardedContent:(BOOL)b
{
    OSSpinLockLock(&NS_EXTRA(NSCache, self)->_accessLock);
    NS_EXTRA(NSCache, self)->_evictsContent = b;
    OSSpinLockUnlock(&NS_EXTRA(NSCache, self)->_accessLock);
}

- (BOOL)evictsObjectsWithDiscardedContent
{
    OSSpinLockLock(&NS_EXTRA(NSCache, self)->_accessLock);
    BOOL result = NS_EXTRA(NSCache, self)->_evictsContent;
    OSSpinLockUnlock(&NS_EXTRA(NSCache, self)->_accessLock);
    return result;
}

static const char kNSCacheEvictsOnBackgroundKey;

- (void)setEvictsObjectsWhenApplicationEntersBackground:(BOOL)evicts
{
    objc_setAssociatedObject(self, &kNSCacheEvictsOnBackgroundKey,
        (id)(evicts ? kCFBooleanTrue : kCFBooleanFalse), OBJC_ASSOCIATION_ASSIGN);
}

- (BOOL)evictsObjectsWhenApplicationEntersBackground
{
    CFBooleanRef value = (CFBooleanRef)objc_getAssociatedObject(self, &kNSCacheEvictsOnBackgroundKey);
    if (value == NULL) {
        // Unset reads as NO on macOS 10.14.4 and 26.7.3.
        return NO;
    }
    return CFBooleanGetValue(value) ? YES : NO;
}

- (void)setDelegate:(id)delegate
{
    unsigned willEvict = (delegate != nil && [delegate respondsToSelector:@selector(cache:willEvictObject:)]) ? 1u : 0u;
    OSSpinLockLock(&NS_EXTRA(NSCache, self)->_accessLock);
    _delegate = delegate;
    NS_EXTRA(NSCache, self)->_delegateHas.willEvictObject = willEvict;
    OSSpinLockUnlock(&NS_EXTRA(NSCache, self)->_accessLock);
}

- (id)delegate
{
    OSSpinLockLock(&NS_EXTRA(NSCache, self)->_accessLock);
    id result = _delegate;
    OSSpinLockUnlock(&NS_EXTRA(NSCache, self)->_accessLock);
    return result;
}

- (void)setCountLimit:(NSUInteger)limit
{
    OSSpinLockLock(&NS_EXTRA(NSCache, self)->_accessLock);
    NS_EXTRA(NSCache, self)->_countLimit = (NSInteger)limit;
    OSSpinLockUnlock(&NS_EXTRA(NSCache, self)->_accessLock);
}

- (NSUInteger)countLimit
{
    OSSpinLockLock(&NS_EXTRA(NSCache, self)->_accessLock);
    NSUInteger result = (NSUInteger)NS_EXTRA(NSCache, self)->_countLimit;
    OSSpinLockUnlock(&NS_EXTRA(NSCache, self)->_accessLock);
    return result;
}

- (void)setTotalCostLimit:(NSUInteger)lim
{
    OSSpinLockLock(&NS_EXTRA(NSCache, self)->_accessLock);
    NS_EXTRA(NSCache, self)->_costLimit = (NSInteger)lim;
    OSSpinLockUnlock(&NS_EXTRA(NSCache, self)->_accessLock);
}

- (NSUInteger)totalCostLimit
{
    OSSpinLockLock(&NS_EXTRA(NSCache, self)->_accessLock);
    NSUInteger result = (NSUInteger)NS_EXTRA(NSCache, self)->_costLimit;
    OSSpinLockUnlock(&NS_EXTRA(NSCache, self)->_accessLock);
    return result;
}

/** guts */

static void didReceiveMemoryWarning(CFNotificationCenterRef center, void *observer, CFStringRef name, const void *object, CFDictionaryRef userInfo)
{
    (void)center;
    (void)name;
    (void)object;
    (void)userInfo;
    NSCache *cache = _loadLiveCache(observer);
    if (cache != nil) {
        [cache removeAllObjects];
        [cache release];
    }
}

static void didEnterBackground(CFNotificationCenterRef center, void *observer, CFStringRef name, const void *object, CFDictionaryRef userInfo)
{
    (void)center;
    (void)name;
    (void)object;
    (void)userInfo;
    NSCache *cache = _loadLiveCache(observer);
    if (cache != nil) {
        if ([cache evictsObjectsWhenApplicationEntersBackground]) {
            [cache removeAllObjects];
        }
        [cache release];
    }
}

- (void)_didEnterBackgroundNotification:(NSNotification *)note
{
    (void)note;
    if ([self evictsObjectsWhenApplicationEntersBackground]) {
        [self removeAllObjects];
    }
}

- (void)setObject:(id)obj forKey:(id)key cost:(NSUInteger)num
{
    if (key == nil)
    {
        return;
    }

    if (obj == nil)
    {
        [NSException raise:NSInvalidArgumentException format:@"Cannot add nil to cache %@ for key: %@", self, key];
        return;
    }

    BOOL isDiscardable = [obj conformsToProtocol:@protocol(NSDiscardableContent)];
    _NSCacheObject *newObject = [[_NSCacheObject alloc] initWithObject:obj key:key cost:num discardable:isDiscardable];
    _NSCacheLRU *lru = (_NSCacheLRU *)NS_EXTRA(NSCache, self)->_discardableObjects;
    _NSCacheObject *replaced = nil;
    _NSCacheObject *evictedHead = nil;
    _NSCacheObject *evictedTail = nil;
    BOOL tooDear = NO;

    OSSpinLockLock(&NS_EXTRA(NSCache, self)->_accessLock);

    BOOL replacing = CFDictionaryGetValueIfPresent(NS_EXTRA(NSCache, self)->_objects, key, (const void **)&replaced);
    if (replacing)
    {
        [replaced retain];
        _lruRemove(lru, replaced);
        _subCost(self, lru, replaced->_cost);
        CFDictionaryRemoveValue(NS_EXTRA(NSCache, self)->_objects, key);
    }

    NSUInteger countLimit = (NSUInteger)NS_EXTRA(NSCache, self)->_countLimit;
    NSUInteger costLimit = (NSUInteger)NS_EXTRA(NSCache, self)->_costLimit;
    tooDear = (costLimit != 0 && num > costLimit);
    NSUInteger projectedCount = (NSUInteger)CFDictionaryGetCount(NS_EXTRA(NSCache, self)->_objects) + 1u;

    _NSCacheObject *cursor = lru->_tail;
    while (cursor != nil &&
           (tooDear ||
            (countLimit != 0 && projectedCount > countLimit) ||
            (costLimit != 0 && (lru->_costHigh != 0 || (NSUInteger)NS_EXTRA(NSCache, self)->_currentCost > costLimit - num))))
    {
        _NSCacheObject *prev = cursor->_prev;
        [cursor retain];
        _lruRemove(lru, cursor);
        _subCost(self, lru, cursor->_cost);
        projectedCount--;
        CFDictionaryRemoveValue(NS_EXTRA(NSCache, self)->_objects, cursor->_key);
        if (evictedTail != nil)
        {
            evictedTail->_next = cursor;
        }
        else
        {
            evictedHead = cursor;
        }
        evictedTail = cursor;
        cursor = prev;
    }

    if (!tooDear)
    {
        CFDictionarySetValue(NS_EXTRA(NSCache, self)->_objects, key, newObject);
        _lruPushFront(lru, newObject);
        _addCost(self, lru, num);
    }

    BOOL callWillEvict = (_delegate != nil && NS_EXTRA(NSCache, self)->_delegateHas.willEvictObject);
    BOOL hasCallbacks = (evictedHead != nil || replacing || tooDear);
    id delegate = (callWillEvict && hasCallbacks) ? [_delegate retain] : nil;

    OSSpinLockUnlock(&NS_EXTRA(NSCache, self)->_accessLock);

    if (hasCallbacks)
    {
        [self retain];
    }

    // User callbacks and potential final -dealloc run outside _accessLock so they may re-enter the cache.
    BOOL firstCallback = YES;
    _NSCacheObject *node = evictedHead;
    while (node != nil)
    {
        _NSCacheObject *next = node->_next;
        node->_next = nil;
        id d = [self _retainedEvictDelegate:delegate initialFlag:callWillEvict first:firstCallback];
        firstCallback = NO;
        if (d != nil)
        {
            [d cache:self willEvictObject:node->_object];
            [d release];
        }
        if (node->_discardable)
        {
            [((id<NSDiscardableContent>)node->_object) discardContentIfPossible];
        }
        [node release];
        node = next;
    }

    if (replacing)
    {
        id d = [self _retainedEvictDelegate:delegate initialFlag:callWillEvict first:firstCallback];
        firstCallback = NO;
        if (d != nil)
        {
            [d cache:self willEvictObject:replaced->_object];
            [d release];
        }
        if (replaced->_discardable && replaced->_object != obj)
        {
            [((id<NSDiscardableContent>)replaced->_object) discardContentIfPossible];
        }
        [replaced release];
    }

    if (tooDear)
    {
        id d = [self _retainedEvictDelegate:delegate initialFlag:callWillEvict first:firstCallback];
        firstCallback = NO;
        if (d != nil)
        {
            [d cache:self willEvictObject:obj];
            [d release];
        }
        if (isDiscardable)
        {
            [obj discardContentIfPossible];
        }
    }

    if (firstCallback)
    {
        [delegate release];
    }
    if (hasCallbacks)
    {
        [self release];
    }
    [newObject release];
}

- (void)setObject:(id)obj forKey:(id)key
{
    [self setObject:obj forKey:key cost:0];
}

- (id)objectForKey:(id)key
{
    if (key == nil)
    {
        return nil;
    }

    _NSCacheLRU *lru = (_NSCacheLRU *)NS_EXTRA(NSCache, self)->_discardableObjects;
    _NSCacheObject *cacheObject = nil;
    id returnValue = nil;
    BOOL checkDiscarded = NO;

    OSSpinLockLock(&NS_EXTRA(NSCache, self)->_accessLock);

    if (CFDictionaryGetValueIfPresent(NS_EXTRA(NSCache, self)->_objects, key, (const void **)&cacheObject))
    {
        _lruMoveToFront(lru, cacheObject);
        returnValue = [cacheObject->_object retain];
        if (NS_EXTRA(NSCache, self)->_evictsContent && cacheObject->_discardable)
        {
            checkDiscarded = YES;
            [cacheObject retain];
            [self retain];
        }
    }

    OSSpinLockUnlock(&NS_EXTRA(NSCache, self)->_accessLock);

    // isContentDiscarded is user code that may use the cache, so it runs unlocked; the entry is only dropped if it is
    // still the one that was asked.
    if (checkDiscarded)
    {
        if ([returnValue isContentDiscarded])
        {
            _NSCacheObject *current = nil;
            OSSpinLockLock(&NS_EXTRA(NSCache, self)->_accessLock);
            if (CFDictionaryGetValueIfPresent(NS_EXTRA(NSCache, self)->_objects, key, (const void **)&current) && current == cacheObject)
            {
                _lruRemove(lru, cacheObject);
                _subCost(self, lru, cacheObject->_cost);
                CFDictionaryRemoveValue(NS_EXTRA(NSCache, self)->_objects, key);
            }
            OSSpinLockUnlock(&NS_EXTRA(NSCache, self)->_accessLock);
            [returnValue release];
            [cacheObject release];
            [self release];
            return nil;
        }
        [cacheObject release];
        [self release];
    }

    return [returnValue autorelease];
}

- (void)removeObjectForKey:(id)key
{
    if (key == nil)
    {
        return;
    }

    _NSCacheLRU *lru = (_NSCacheLRU *)NS_EXTRA(NSCache, self)->_discardableObjects;
    _NSCacheObject *cacheObject = nil;
    id delegate = nil;
    BOOL callWillEvict = NO;

    OSSpinLockLock(&NS_EXTRA(NSCache, self)->_accessLock);

    if (CFDictionaryGetValueIfPresent(NS_EXTRA(NSCache, self)->_objects, key, (const void **)&cacheObject))
    {
        [cacheObject retain];
        _lruRemove(lru, cacheObject);
        _subCost(self, lru, cacheObject->_cost);
        CFDictionaryRemoveValue(NS_EXTRA(NSCache, self)->_objects, key);
        callWillEvict = (_delegate != nil && NS_EXTRA(NSCache, self)->_delegateHas.willEvictObject);
        delegate = callWillEvict ? [_delegate retain] : nil;
    }

    OSSpinLockUnlock(&NS_EXTRA(NSCache, self)->_accessLock);

    if (cacheObject != nil)
    {
        [self retain];
        if (callWillEvict)
        {
            [delegate cache:self willEvictObject:cacheObject->_object];
            [delegate release];
        }
        if (cacheObject->_discardable)
        {
            [((id<NSDiscardableContent>)cacheObject->_object) discardContentIfPossible];
        }
        [cacheObject release];
        [self release];
    }
}

- (void)removeAllObjects
{
    _NSCacheLRU *lru = (_NSCacheLRU *)NS_EXTRA(NSCache, self)->_discardableObjects;
    _NSCacheObject *drainedHead = nil;
    id delegate = nil;
    BOOL callWillEvict = NO;

    OSSpinLockLock(&NS_EXTRA(NSCache, self)->_accessLock);

    drainedHead = lru->_head;
    _NSCacheObject *node = drainedHead;
    while (node != nil)
    {
        [node retain];
        node->_prev = nil;
        node = node->_next;
    }
    lru->_head = nil;
    lru->_tail = nil;
    lru->_costHigh = 0;
    CFDictionaryRemoveAllValues(NS_EXTRA(NSCache, self)->_objects);
    NS_EXTRA(NSCache, self)->_currentCost = 0;
    callWillEvict = (_delegate != nil && NS_EXTRA(NSCache, self)->_delegateHas.willEvictObject);
    delegate = (callWillEvict && drainedHead != nil) ? [_delegate retain] : nil;

    OSSpinLockUnlock(&NS_EXTRA(NSCache, self)->_accessLock);

    if (drainedHead != nil)
    {
        [self retain];
    }

    BOOL firstCallback = YES;
    node = drainedHead;
    while (node != nil)
    {
        _NSCacheObject *next = node->_next;
        node->_next = nil;
        id d = [self _retainedEvictDelegate:delegate initialFlag:callWillEvict first:firstCallback];
        firstCallback = NO;
        if (d != nil)
        {
            [d cache:self willEvictObject:node->_object];
            [d release];
        }
        if (node->_discardable)
        {
            [((id<NSDiscardableContent>)node->_object) discardContentIfPossible];
        }
        [node release];
        node = next;
    }

    if (drainedHead != nil)
    {
        [self release];
    }
}

@end
