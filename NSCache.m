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
    NSUInteger lo = (NSUInteger)self->_currentCost;
    NSUInteger newLo = lo + cost;
    if (newLo < lo)
    {
        lru->_costHigh++;
    }
    self->_currentCost = (NSInteger)newLo;
}

static inline void _subCost(NSCache *self, _NSCacheLRU *lru, NSUInteger cost)
{
    NSUInteger lo = (NSUInteger)self->_currentCost;
    if (lo < cost)
    {
        if (lru->_costHigh > 0)
        {
            lru->_costHigh--;
        }
        else
        {
            self->_currentCost = 0;
            return;
        }
    }
    self->_currentCost = (NSInteger)(lo - cost);
}

- (id)init
{
    self = [super init];

    if (self)
    {
        _cacheName = [@"" copy];
        _countLimit = 0;
        _costLimit = 0;
        _currentCost = 0;
        _evictsContent = YES;
        _accessLock = OS_SPINLOCK_INIT;
        _delegate = nil;
        // Reuse existing _discardableObjects ivar slot to keep NSCache.h ABI unchanged.
        _discardableObjects = (id)[[_NSCacheLRU alloc] init];
        _objects = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        _delegateHas.willEvictObject = 0;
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

- (void)dealloc {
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
    [_cacheName release];
    _cacheName = nil;
    if (_discardableObjects != nil) {
        _NSCacheLRU *lru = (_NSCacheLRU *)_discardableObjects;
        lru->_head = nil;
        lru->_tail = nil;
        [_discardableObjects release];
        _discardableObjects = nil;
    }
    if (_objects != NULL) {
        CFRelease(_objects);
        _objects = NULL;
    }
    _delegate = nil;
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
    OSSpinLockLock(&_accessLock);
    id d = (_delegate != nil && _delegateHas.willEvictObject) ? [_delegate retain] : nil;
    OSSpinLockUnlock(&_accessLock);
    return d;
}


/** properties */

- (NSString *)name
{
    OSSpinLockLock(&_accessLock);
    NSString *result = [_cacheName retain];
    OSSpinLockUnlock(&_accessLock);
    return [result autorelease];
}

- (void)setName:(NSString *)name
{
    if (!name)
    {
        return;
    }
    OSSpinLockLock(&_accessLock);
    BOOL samePtr = (_cacheName == name);
    OSSpinLockUnlock(&_accessLock);
    if (samePtr)
    {
        return;
    }
    NSString *newCopy = [name copy];
    OSSpinLockLock(&_accessLock);
    NSString *oldName = _cacheName;
    _cacheName = newCopy;
    OSSpinLockUnlock(&_accessLock);
    [oldName release];
}

- (void)setEvictsObjectsWithDiscardedContent:(BOOL)b
{
    OSSpinLockLock(&_accessLock);
    _evictsContent = b;
    OSSpinLockUnlock(&_accessLock);
}

- (BOOL)evictsObjectsWithDiscardedContent
{
    OSSpinLockLock(&_accessLock);
    BOOL result = _evictsContent;
    OSSpinLockUnlock(&_accessLock);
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
    OSSpinLockLock(&_accessLock);
    _delegate = delegate;
    _delegateHas.willEvictObject = willEvict;
    OSSpinLockUnlock(&_accessLock);
}

- (id)delegate
{
    OSSpinLockLock(&_accessLock);
    id result = _delegate;
    OSSpinLockUnlock(&_accessLock);
    return result;
}

- (void)setCountLimit:(NSUInteger)limit
{
    OSSpinLockLock(&_accessLock);
    _countLimit = (NSInteger)limit;
    OSSpinLockUnlock(&_accessLock);
}

- (NSUInteger)countLimit
{
    OSSpinLockLock(&_accessLock);
    NSUInteger result = (NSUInteger)_countLimit;
    OSSpinLockUnlock(&_accessLock);
    return result;
}

- (void)setTotalCostLimit:(NSUInteger)lim
{
    OSSpinLockLock(&_accessLock);
    _costLimit = (NSInteger)lim;
    OSSpinLockUnlock(&_accessLock);
}

- (NSUInteger)totalCostLimit
{
    OSSpinLockLock(&_accessLock);
    NSUInteger result = (NSUInteger)_costLimit;
    OSSpinLockUnlock(&_accessLock);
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

- (void)_sendWillEvictObject:(id)key
{
    if (_delegate && _delegateHas.willEvictObject)
    {
        _NSCacheObject *cacheObject = nil;
        OSSpinLockLock(&_accessLock);
        
        if (CFDictionaryGetValueIfPresent(_objects,key,(const void **)&cacheObject))
        {
            cacheObject = [cacheObject retain]; //prevent a little race in case setObject is called on two threads.
        }
        
        OSSpinLockUnlock(&_accessLock);
        if (cacheObject)
        {
            [_delegate cache:self willEvictObject:cacheObject->_object];
            [cacheObject release];
        }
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
    _NSCacheLRU *lru = (_NSCacheLRU *)_discardableObjects;
    _NSCacheObject *replaced = nil;
    _NSCacheObject *evictedHead = nil;
    _NSCacheObject *evictedTail = nil;
    BOOL tooDear = NO;

    OSSpinLockLock(&_accessLock);

    BOOL replacing = CFDictionaryGetValueIfPresent(_objects, key, (const void **)&replaced);
    if (replacing)
    {
        [replaced retain];
        _lruRemove(lru, replaced);
        _subCost(self, lru, replaced->_cost);
        CFDictionaryRemoveValue(_objects, key);
    }

    NSUInteger countLimit = (NSUInteger)_countLimit;
    NSUInteger costLimit = (NSUInteger)_costLimit;
    tooDear = (costLimit != 0 && num > costLimit);
    NSUInteger projectedCount = (NSUInteger)CFDictionaryGetCount(_objects) + 1u;

    _NSCacheObject *cursor = lru->_tail;
    while (cursor != nil &&
           (tooDear ||
            (countLimit != 0 && projectedCount > countLimit) ||
            (costLimit != 0 && (lru->_costHigh != 0 || (NSUInteger)_currentCost > costLimit - num))))
    {
        _NSCacheObject *prev = cursor->_prev;
        [cursor retain];
        _lruRemove(lru, cursor);
        _subCost(self, lru, cursor->_cost);
        projectedCount--;
        CFDictionaryRemoveValue(_objects, cursor->_key);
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
        CFDictionarySetValue(_objects, key, newObject);
        _lruPushFront(lru, newObject);
        _addCost(self, lru, num);
    }

    BOOL callWillEvict = (_delegate != nil && _delegateHas.willEvictObject);
    BOOL hasCallbacks = (evictedHead != nil || replacing || tooDear);
    id delegate = (callWillEvict && hasCallbacks) ? [_delegate retain] : nil;

    OSSpinLockUnlock(&_accessLock);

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

    _NSCacheLRU *lru = (_NSCacheLRU *)_discardableObjects;
    _NSCacheObject *cacheObject = nil;
    id returnValue = nil;
    BOOL checkDiscarded = NO;

    OSSpinLockLock(&_accessLock);

    if (CFDictionaryGetValueIfPresent(_objects, key, (const void **)&cacheObject))
    {
        _lruMoveToFront(lru, cacheObject);
        returnValue = [cacheObject->_object retain];
        if (_evictsContent && cacheObject->_discardable)
        {
            checkDiscarded = YES;
            [cacheObject retain];
            [self retain];
        }
    }

    OSSpinLockUnlock(&_accessLock);

    // isContentDiscarded is user code that may use the cache, so it runs unlocked; the entry is only dropped if it is
    // still the one that was asked.
    if (checkDiscarded)
    {
        if ([returnValue isContentDiscarded])
        {
            _NSCacheObject *current = nil;
            OSSpinLockLock(&_accessLock);
            if (CFDictionaryGetValueIfPresent(_objects, key, (const void **)&current) && current == cacheObject)
            {
                _lruRemove(lru, cacheObject);
                _subCost(self, lru, cacheObject->_cost);
                CFDictionaryRemoveValue(_objects, key);
            }
            OSSpinLockUnlock(&_accessLock);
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

    [self _sendWillEvictObject:key];
    BOOL sendDiscard = NO;
    OSSpinLockLock(&_accessLock);
    _NSCacheObject *cacheObject = nil;

    if (CFDictionaryGetValueIfPresent(_objects,key,(const void **)&cacheObject))
    {
        if (cacheObject->_discardable)
        {
            sendDiscard = YES;
            cacheObject = [cacheObject retain];
            [_discardableObjects removeObject:cacheObject];
        }

        _currentCost -= cacheObject->_cost;
        CFDictionaryRemoveValue(_objects, key);
    }

    OSSpinLockUnlock(&_accessLock);

    if (sendDiscard)
    {
        // Do this work out side the lock (no idea how long it will take so don't hold up the cache)
        [((id<NSDiscardableContent>)cacheObject->_object) discardContentIfPossible];
        [cacheObject release];
    }
}

- (void)removeAllObjects
{
    if (_delegate && _delegateHas.willEvictObject)
    {
        int i = 0;
        OSSpinLockLock(&_accessLock);
        CFIndex count = CFDictionaryGetCount(_objects);

        if (count == 0)
        {
            [_discardableObjects removeAllObjects];
            _currentCost = 0;
            OSSpinLockUnlock(&_accessLock);
            return;
        }

        id *keys = malloc(sizeof(id) * count);
        _NSCacheObject **caches = malloc(sizeof(_NSCacheObject *) * count);
        CFDictionaryGetKeysAndValues(_objects, (const void **)keys, (const void **)caches);
        
        for(i = 0; i < count; i++)
        {
            //BEING REALLY SAFE for re-entrancy or people calling remove as we are editing.
            //apple claims you shouldn't modify but no reason we can't be careful.
            [keys[i] retain];
            [caches[i] retain];
        }

        OSSpinLockUnlock(&_accessLock);
        
        for(i = 0; i < count; i++)
        {
            [self _sendWillEvictObject:keys[i]];
            if (caches[i]->_discardable)
            {
                [((id<NSDiscardableContent>)caches[i]->_object) discardContentIfPossible];
            }
        }
        
        for(i = 0; i < count; i++)
        {
            //BEING REALLY SAFE for re-entrancy or people calling remove as we are editing.
            [keys[i] release];
            [caches[i] release];
        }
        free(keys);
        free(caches);
    }
    
    OSSpinLockLock(&_accessLock);
    CFDictionaryRemoveAllValues(_objects);
    [_discardableObjects removeAllObjects];
    _currentCost = 0;
    OSSpinLockUnlock(&_accessLock);
}

@end
