//
//  NSDictionary.m
//  CoreFoundation
//
//  Copyright (c) 2014 Apportable. All rights reserved.
//

#import <Foundation/NSDictionary.h>

#import <CoreFoundation/CFData.h>
#import <CoreFoundation/CFPropertyList.h>
#import <Foundation/NSArray.h>
#import <Foundation/NSSet.h>
#import <Foundation/NSURL.h>
#include <Foundation/NSError.h>
#include <stdint.h>

#import "CFBasicHash.h"
#import "CFInternal.h"
#import "ForFoundationOnly.h"
#import "CFSortFunctions.h"
#import "NSFastEnumerationEnumerator.h"
#import <Foundation/NSKeyValueObserving.h>
#import "NSObjectInternal.h"
#import "NSStringInternal.h"

CF_EXPORT Boolean _CFDictionaryIsMutable(CFDictionaryRef ref);
CF_EXPORT void _CFDictionarySetKVOBit(CFDictionaryRef hc, CFIndex bit);
CF_EXPORT CFIndex _CFDictionaryGetKVOBit(CFDictionaryRef hc);
CF_EXPORT NSUInteger _CFDictionaryFastEnumeration(CFDictionaryRef hc, NSFastEnumerationState *state, id __unsafe_unretained stackbuffer[], NSUInteger count);
CF_EXPORT CFDataRef _CFPropertyListCreateXMLData(CFAllocatorRef allocator, CFPropertyListRef propertyList, Boolean checkValidPlist);

static const NSUInteger kDictStackObjectsSize = 64;

static id *grow_dict_buf(id *buf, id *stack_buf, NSUInteger count, NSUInteger *cap_io)
{
    if (*cap_io > SIZE_MAX / 2 / sizeof(id))
    {
        return NULL;
    }
    NSUInteger newCap = (*cap_io) * 2;
    id *tmp = (buf == stack_buf)
        ? malloc(sizeof(id) * newCap)
        : realloc(buf, sizeof(id) * newCap);
    if (tmp == NULL)
    {
        return NULL;
    }
    if (buf == stack_buf)
    {
        memcpy(tmp, stack_buf, sizeof(id) * count);
    }
    *cap_io = newCap;
    return tmp;
}

static NSArray *copy_cfdict_elements(CFDictionaryRef dict, BOOL wantKeys)
{
    NSUInteger count = CFDictionaryGetCount(dict);
    if (count == 0)
    {
        return [NSArray array];
    }
    if (count > SIZE_MAX / sizeof(id))
    {
        [NSException raise:NSMallocException format:@"unable to allocate space to store %lu objects", (unsigned long)count];
        return nil;
    }
    id stack_objects[kDictStackObjectsSize];
    id *buf = stack_objects;
    if (count > kDictStackObjectsSize)
    {
        buf = malloc(sizeof(id) * count);
        if (buf == NULL)
        {
            [NSException raise:NSMallocException format:@"unable to allocate space to store %lu objects", (unsigned long)count];
            return nil;
        }
    }

    NSArray *array = nil;
    @try
    {
        if (wantKeys)
        {
            CFDictionaryGetKeysAndValues(dict, (const void **)buf, NULL);
        }
        else
        {
            CFDictionaryGetKeysAndValues(dict, NULL, (const void **)buf);
        }
        array = [[NSArray alloc] initWithObjects:buf count:count];
    }
    @finally
    {
        if (buf != stack_objects)
        {
            free(buf);
        }
    }
    return [array autorelease];
}

@interface NSDictionary (Internal)
+ (id)newWithContentsOf:(id)source immutable:(BOOL)immutable;
+ (id)newWithContentsOf:(id)source immutable:(BOOL)immutable error:(NSError **)error;
@end

CF_PRIVATE
@interface __NSPlaceholderDictionary : NSMutableDictionary
+ (id)mutablePlaceholder;
+ (id)immutablePlaceholder;
@end

CF_PRIVATE
@interface __NSDictionaryObjectEnumerator : __NSFastEnumerationEnumerator
@end

CF_PRIVATE
@interface __NSCFDictionary : NSMutableDictionary {
    unsigned char _cfinfo[4];
    unsigned int _bits[4];
    void *_callbacks;
    id *_values;
    id *_keys;
}
@end

CF_PRIVATE
@interface __NSDictionaryI : NSDictionary {
    unsigned int _used:26;
    unsigned int _szidx:6;
}
@end

#if !__BLOCKS__
// Sorting without Blocks: the comparison is a function and a context.
static CFComparisonResult __NSCompareKeys(CFIndex i1, CFIndex i2, void *context)
{
    id *keys = (id *)context;
    return (CFComparisonResult)[keys[i1] compare: keys[i2]];
}

typedef struct {
    NSDictionary *dictionary;
    id *keys;
    SEL selector;
} __NSValueSortContext;

static CFComparisonResult __NSCompareValuesUsingSelector(CFIndex i1, CFIndex i2, void *context)
{
    __NSValueSortContext *c = (__NSValueSortContext *)context;
    id val1 = [c->dictionary objectForKey:c->keys[i1]];
    id val2 = [c->dictionary objectForKey:c->keys[i2]];
    return (CFComparisonResult)[val1 performSelector:c->selector withObject:val2];
}
#endif /* !__BLOCKS__ */

@implementation __NSDictionaryObjectEnumerator : __NSFastEnumerationEnumerator

- (id)nextObject
{
    return [(NSDictionary *)_obj objectForKey:[super nextObject]];
}

@end

@implementation NSDictionary

+ (id)allocWithZone:(NSZone *)zone
{
    NSDictionary *dictionary = nil;

    if (self == [NSDictionary class])
    {
        dictionary = [__NSPlaceholderDictionary immutablePlaceholder];
    }
    else if (self == [NSMutableDictionary class] || self == [__NSCFDictionary class])
    {
        // we check for `[__NSCFDictionary class]` because Xcode has a convenience class method defined on NSMutableDictionary
        // that returns `self` as the mutable version of the class (as it should). however, since our `__NSCFDictionary` inherits
        // from NSMutableDictionary, it also inherits this cateogry class method. `__NSCFDictionary` itself can be either,
        // but we err on the side of caution and return a mutable placeholder.
        dictionary = [__NSPlaceholderDictionary mutablePlaceholder];
    }
    else
    {
        dictionary = [super allocWithZone:zone];
    }

    return dictionary;
}

- (NSUInteger)count
{
    NSRequestConcreteImplementation();
    return 0;
}

- (id)objectForKey:(id)aKey
{
    NSRequestConcreteImplementation();
    return nil;
}

- (NSEnumerator *)keyEnumerator
{
    NSRequestConcreteImplementation();
    return nil;
}

- (NSEnumerator *)objectEnumerator
{
    return [[[__NSDictionaryObjectEnumerator alloc] initWithObject:self] autorelease];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [[NSDictionary allocWithZone:zone] initWithDictionary:self copyItems:NO];
}

- (id)mutableCopyWithZone:(NSZone *)zone
{
    return [[NSMutableDictionary allocWithZone:zone] initWithDictionary:self copyItems:NO];
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id __unsafe_unretained [])buffer count:(NSUInteger)len
{
    if (buffer == NULL && len != 0)
    {
        [NSException raise:NSInvalidArgumentException format:@"Cannot enumerate into NULL buffer"];
        return 0;
    }
    if (state->state == 1)
    {
        return 0;
    }

    NSEnumerator *enumerator;
    if (state->state == 0)
    {
        state->mutationsPtr = &state->extra[0];
        enumerator = [self keyEnumerator];
        if (enumerator == nil)
        {
            state->state = 1;
            return 0;
        }
        memcpy(&state->extra[1], &enumerator, sizeof(enumerator));
        state->state = 2;
    }
    else
    {
        memcpy(&enumerator, &state->extra[1], sizeof(enumerator));
    }

    state->itemsPtr = buffer;
    NSUInteger returnedLength = 0;
    while (returnedLength < len)
    {
        id key = [enumerator nextObject];
        if (key == nil)
        {
            state->state = 1;
            break;
        }
        buffer[returnedLength++] = key;
    }
    return returnedLength;
}

- (CFTypeID)_cfTypeID
{
    return CFDictionaryGetTypeID();
}

- (BOOL)isNSDictionary__
{
    return YES;
}

@end

@implementation NSMutableDictionary

+ (id)dictionaryWithCapacity:(NSUInteger)numItems
{
    return [[(NSMutableDictionary *)[self alloc] initWithCapacity:numItems] autorelease];
}

- (id)initWithObjects:(const id [])objects forKeys:(const id <NSCopying> [])keys count:(NSUInteger)cnt
{
    if ((self = [self initWithCapacity:cnt]))
    {
        for (NSUInteger i=0; i<cnt; ++i)
        {
            [self setObject:objects[i] forKey:keys[i]];
        }
    }
    return self;
}

- (id)initWithCapacity:(NSUInteger)capacity
{
    NSRequestConcreteImplementation();
    [self release];
    return nil;
}

- (void)removeObjectForKey:(id)aKey
{
    NSRequestConcreteImplementation();
}

- (void)setObject:(id)anObject forKey:(id <NSCopying>)aKey
{
    NSRequestConcreteImplementation();
}

@end

static CFDictionaryKeyCallBacks sNSCFDictionaryKeyCallBacks = {
    0,
    &_NSCFRetain2,
    &_NSCFRelease2,
    &_NSCFCopyDescription,
    &_NSCFEqual,
    &_NSCFHash
};

static CFDictionaryValueCallBacks sNSCFDictionaryValueCallBacks = {
    0,
    &_NSCFRetain2,
    &_NSCFRelease2,
    &_NSCFCopyDescription,
    &_NSCFEqual
};

static id sNSDictionaryCopyKey(id key, SEL entryPoint)
{
    if (![key respondsToSelector:@selector(copyWithZone:)])
    {
        [NSException raise:NSInvalidArgumentException format:@"-[NSDictionary %s]: key of class %s does not conform to NSCopying", sel_getName(entryPoint), class_getName([key class])];
    }
    return [key copy];
}

static __NSPlaceholderDictionary *mutablePlaceholder = nil;
static __NSPlaceholderDictionary *immutablePlaceholder = nil;

@implementation __NSPlaceholderDictionary

+ (void)initialize
{

}

- (void)removeObjectForKey:(id)key
{
    NSRequestConcreteImplementation();
}

- (void)setObject:(id)obj forKey:(id)key
{
    NSRequestConcreteImplementation();
}

- (NSEnumerator *)keyEnumerator
{
    NSRequestConcreteImplementation();
    return nil;
}

- (id)objectForKey:(id)key
{
    NSRequestConcreteImplementation();
    return nil;
}

- (NSUInteger)count
{
    NSRequestConcreteImplementation();
    return 0;
}

+ (id)immutablePlaceholder
{
    static __CFOnceToken once = 0L;
    CF_ONCE_BEGIN(once)
        immutablePlaceholder = [__NSPlaceholderDictionary allocWithZone:nil];
    CF_ONCE_END(once);
    return immutablePlaceholder;
}

+ (id)mutablePlaceholder
{
    static __CFOnceToken once = 0L;
    CF_ONCE_BEGIN(once)
        mutablePlaceholder = [__NSPlaceholderDictionary allocWithZone:nil];
    CF_ONCE_END(once);
    return mutablePlaceholder;
}

SINGLETON_RR()

- (id)initWithContentsOfURL:(NSURL *)url
{
    if (url != nil && [url isNSString__])
    {
        @throw [NSException exceptionWithName:NSInvalidArgumentException reason:@"sent NSString to initWithContentsOfURL - please send a URL" userInfo:nil];
        return nil;
    }

    return (id)[NSDictionary newWithContentsOf:url immutable:(self == immutablePlaceholder)];
}

- (id)initWithContentsOfFile:(NSString *)path
{
    return (id)[NSDictionary newWithContentsOf:path immutable:(self == immutablePlaceholder)];
}

- (id)initWithContentsOfURL:(NSURL *)url error:(NSError **)error
{
    if (url != nil && [url isNSString__])
    {
        @throw [NSException exceptionWithName:NSInvalidArgumentException reason:@"sent NSString to initWithContentsOfURL - please send a URL" userInfo:nil];
        return nil;
    }

    return (id)[NSDictionary newWithContentsOf:url immutable:(self == immutablePlaceholder) error:error];
}

- (id)init
{
    if (self == mutablePlaceholder)
    {
        return [self initWithCapacity:0];
    }
    else
    {
        return [self initWithObjects:NULL forKeys:NULL count:0];
    }
}

- (id)initWithCapacity:(NSUInteger)capacity
{
    if (self == mutablePlaceholder)
    {
        NSCapacityCheck(capacity, 0x40000000, @"Please rethink the size of the capacity of the dictionary you are creating: %d seems a bit exessive", capacity);
        return (id)CFDictionaryCreateMutable(kCFAllocatorDefault, capacity, &sNSCFDictionaryKeyCallBacks, &sNSCFDictionaryValueCallBacks);
    }
    else
    {
        [self doesNotRecognizeSelector:_cmd];
        return nil;
    }
}

- (id)initWithObjects:(const id [])objects forKeys:(const id <NSCopying> [])keys count:(NSUInteger)cnt
{
    if (cnt != 0)
    {
        if (objects == NULL)
        {
            [self release];
            [NSException raise:NSInvalidArgumentException format:@"Tried to init dictionary with nonzero count but NULL object array"];
            return nil;
        }
        if (keys == NULL)
        {
            [self release];
            [NSException raise:NSInvalidArgumentException format:@"Tried to init dictionary with nonzero count but NULL key array"];
            return nil;
        }
    }

    for (NSUInteger idx = 0; idx < cnt; idx++)
    {
        if (objects[idx] == nil)
        {
            [self release];
            [NSException raise:NSInvalidArgumentException format:@"Tried to init dictionary with nil object"];
            return nil;
        }
        if (keys[idx] == nil)
        {
            [self release];
            [NSException raise:NSInvalidArgumentException format:@"Tried to init dictionary with nil key"];
            return nil;
        }
    }

    id *copies = cnt ? malloc(sizeof(id) * cnt) : NULL;
    if (cnt != 0 && copies == NULL)
    {
        [self release];
        [NSException raise:NSMallocException format:@"Unable to allocate %lu keys for dictionary", (unsigned long)cnt];
        return nil;
    }
    NSUInteger copied = 0;
    @try
    {
        for (; copied < cnt; copied++)
        {
            copies[copied] = sNSDictionaryCopyKey(keys[copied], _cmd);
        }
    }
    @catch (id e)
    {
        while (copied > 0)
        {
            [copies[--copied] release];
        }
        free(copies);
        [self release];
        @throw;
    }

    CFDictionaryRef dict;
    if (self == mutablePlaceholder)
    {
        CFMutableDictionaryRef mdict = CFDictionaryCreateMutable(kCFAllocatorDefault, cnt, &sNSCFDictionaryKeyCallBacks, &sNSCFDictionaryValueCallBacks);
        if (cnt > 0)
        {
            // CFDictionaryCreateMutable ignores its capacity argument.
            _CFDictionarySetCapacity(mdict, cnt);
        }
        for (NSUInteger idx = 0; idx < cnt; idx++)
        {
            CFDictionarySetValue(mdict, copies[idx], objects[idx]);
        }
        dict = mdict;
    }
    else
    {
        dict = CFDictionaryCreate(kCFAllocatorDefault, (const void **)copies, (const void **)objects, cnt, &sNSCFDictionaryKeyCallBacks, &sNSCFDictionaryValueCallBacks);
    }

    while (copied > 0)
    {
        [copies[--copied] release];
    }
    free(copies);
    return (id)dict;
}

@end

// CFDictionaryContainsValue and CFDictionaryGetCountOfValue send these to a dictionary that is not CoreFoundation's
// own, such as @{}. Test: tests/cfdictionary-values.m
@implementation NSDictionary (CFDictionaryValues)

- (NSUInteger)countForObject:(id)object
{
    return [[self allKeysForObject:object] count];
}

- (BOOL)containsObject:(id)object
{
    return [self countForObject:object] != 0;
}

@end

@implementation NSDictionary (NSDictionaryCreation)

+ (id)dictionary
{
#if __OBJC2__
    // The Swift runtime keeps this one without retaining it, for errors without a user info.
    if (self == [NSDictionary class])
    {
        extern struct { Class isa; } __NSDictionary0__struct;
        return (id)&__NSDictionary0__struct;
    }
#endif
    return [[[self alloc] initWithObjects:NULL forKeys:NULL count:0] autorelease];
}

+ (id)dictionaryWithObject:(id)object forKey:(id <NSCopying>)key
{
    return [[[self alloc] initWithObjects:&object forKeys:&key count:1] autorelease];
}

+ (id)dictionaryWithObjects:(const id [])objects forKeys:(const id <NSCopying> [])keys count:(NSUInteger)count
{
    return [[[self alloc] initWithObjects:objects forKeys:keys count:count] autorelease];
}

+ (id)dictionaryWithObjectsAndKeys:(id)firstObject, ...
{
    va_list args;
    va_start(args, firstObject);
    id value = firstObject;
    id key = va_arg(args, id);
    size_t size = 32;
    size_t count = 0;
    id *objects = malloc(sizeof(id) * size);

    if (UNLIKELY(objects == NULL))
    {
        return nil;
    }

    id *keys = malloc(sizeof(id) * size);

    if (UNLIKELY(keys == NULL))
    {
        free(objects);
        return nil;
    }

    while(value != NULL && key != NULL)
    {
        count++;

        if (count > size)
        {
            size += 32;
            objects = (id *)realloc(objects, sizeof(id) * size);

            if (UNLIKELY(objects == NULL))
            {
                free(keys);
                return nil;
            }

            keys = (id *)realloc(keys, sizeof(id) * size);

            if (UNLIKELY(keys == NULL))
            {
                free(objects);
                return nil;
            }
        }
        objects[count - 1] = value;
        keys[count - 1] = key;
        value = va_arg(args, id);

        if (value == nil)
        {
            break;
        }

        key = va_arg(args, id);
    }

    id dict = [[self alloc] initWithObjects:objects forKeys:keys count:count];
    free(objects);
    free(keys);
    return [dict autorelease];
}

+ (id)dictionaryWithDictionary:(NSDictionary *)dict
{
    size_t count = [dict count];
    id *objects = NULL;
    id *keys = NULL;

    if (count > 0)
    {
        objects = malloc(sizeof(id) * count);

        if (UNLIKELY(objects == NULL))
        {
            return NULL;
        }

        keys = malloc(sizeof(id) * count);

        if (UNLIKELY(keys == NULL))
        {
            free(objects);
            return NULL;
        }
    }
    [dict getObjects:objects andKeys:keys];
    id obj = [[self alloc] initWithObjects:objects forKeys:keys count:count];

    if (objects != NULL)
    {
        free(objects);
    }

    if (keys != NULL)
    {
        free(keys);
    }

    return [obj autorelease];
}

+ (id)dictionaryWithObjects:(NSArray *)objectArray forKeys:(NSArray *)keyArray
{
    return [[[self alloc] initWithObjects:objectArray forKeys:keyArray] autorelease];
}

+ (id)dictionaryWithContentsOfFile:(NSString *)path
{
    if (path == nil)
    {
        return nil;
    }
    
    return [[[self alloc] initWithContentsOfURL:[NSURL fileURLWithPath:path]] autorelease];
}

+ (id)dictionaryWithContentsOfURL:(NSURL *)url
{
    return [[[self alloc] initWithContentsOfURL:url] autorelease];
}

+ (instancetype)dictionaryWithContentsOfURL:(NSURL *)url error:(NSError **)error
{
    return [[[self alloc] initWithContentsOfURL:url error:error] autorelease];
}

- (id)initWithObjectsAndKeys:(id)firstObject, ...
{
    va_list args;
    va_start(args, firstObject);
    id value = firstObject;
    id key = va_arg(args, id);
    size_t size = 32;
    size_t count = 0;
    id *values = (id *)malloc(sizeof(id) * size);

    if (UNLIKELY(values == NULL))
    {
        [self release];
        return nil;
    }

    id *keys = (id *)malloc(sizeof(id) * size);

    if (UNLIKELY(keys == NULL))
    {
        free(values);
        [self release];
        return nil;
    }

    while(value != NULL && key != NULL)
    {
        count++;

        if (count > size)
        {
            size += 32;
            values = (id *)realloc(values, sizeof(id) * size);

            if (UNLIKELY(values == NULL))
            {
                free(keys);
                [self release];
                return nil;
            }

            keys = (id *)realloc(keys, sizeof(id) * size);
            if (UNLIKELY(keys == NULL))
            {
                free(values);
                [self release];
                return nil;
            }
        }
        values[count - 1] = value;
        keys[count - 1] = key;
        value = va_arg(args, id);
        key = va_arg(args, id);
    }

    id dict = [self initWithObjects:values forKeys:keys count:count];
    free(values);
    free(keys);
    return dict;
}

- (id)initWithDictionary:(NSDictionary *)otherDictionary
{
    size_t count = [otherDictionary count];
    id *objects = NULL;
    id *keys = NULL;

    if (count > 0)
    {
        objects = malloc(sizeof(id) * count);

        if (UNLIKELY(objects == NULL))
        {
            [self release];
            return NULL;
        }

        keys = malloc(sizeof(id) * count);

        if (UNLIKELY(keys == NULL))
        {
            [self release];
            free(objects);
            return NULL;
        }
    }
    [otherDictionary getObjects:objects andKeys:keys];
    id dict = [self initWithObjects:objects forKeys:keys count:count];

    if (objects != NULL)
    {
        free(objects);
    }

    if (keys != NULL)
    {
        free(keys);
    }

    return dict;
}

- (id)initWithDictionary:(NSDictionary *)otherDictionary copyItems:(BOOL)flag
{
    size_t count = [otherDictionary count];
    id *objects = NULL;
    id *keys = NULL;

    if (count > 0)
    {
        objects = malloc(sizeof(id) * count);

        if (UNLIKELY(objects == NULL))
        {
            [self release];
            return NULL;
        }

        keys = malloc(sizeof(id) * count);

        if (UNLIKELY(keys == NULL))
        {
            free(objects);
            [self release];
            return NULL;
        }
    }

    [otherDictionary getObjects:objects andKeys:keys];

    BOOL *copied = count > 0 ? calloc(count, sizeof(BOOL)) : NULL;
    if (count > 0 && UNLIKELY(copied == NULL))
    {
        free(objects);
        free(keys);
        [self release];
        return NULL;
    }

    for (int i = 0 ; i < count; i++)
    {
        // -initWithObjects:forKeys:count: retains each value, so a value is not retained here; a copy is
        // released after the dictionary has retained it.
        if (flag && [objects[i] respondsToSelector:@selector(copyWithZone:)])
        {
            objects[i] = [objects[i] copy];
            copied[i] = YES;
        }
    }

    id dict = [self initWithObjects:objects forKeys:keys count:count];

    for (int i = 0 ; i < count; i++)
    {
        if (copied[i])
            [objects[i] release];
    }
    free(copied);

    if (objects != NULL)
    {
        free(objects);
    }

    if (keys != NULL)
    {
        free(keys);
    }

    return dict;
}

- (id)initWithObjects:(NSArray *)objectArray forKeys:(NSArray *)keyArray
{
    NSUInteger objectCount = [objectArray count];
    NSUInteger keyCount = [keyArray count];

    if (objectCount != keyCount)
    {
        [NSException raise:NSInvalidArgumentException format:@"Object and key arrays have different number of elements (%d and %d)", objectCount, keyCount];
        return nil;
    }

    id *objects = malloc(sizeof(id) * objectCount);

    if (UNLIKELY(objects == NULL))
    {
        [self release];
        return nil;
    }

    id *keys = malloc(sizeof(id) * keyCount);

    if (UNLIKELY(keys == NULL))
    {
        [self release];
        free(objects);
        return nil;
    }

    [objectArray getObjects:objects range:NSMakeRange(0, objectCount)];
    [keyArray getObjects:keys range:NSMakeRange(0, keyCount)];
    id dict = [self initWithObjects:objects forKeys:keys count:objectCount];
    free(objects);
    free(keys);
    return dict;
}

- (instancetype)initWithObjects:(const id [])objects forKeys:(const id <NSCopying> [])keys count:(NSUInteger)cnt
{
    NSRequestConcreteImplementation();
    [self release];
    return nil;
}

- (id)initWithContentsOfFile:(NSString *)path
{
    BOOL immutable = ![self isKindOfClass:[NSMutableDictionary class]];
    [self release];
    return [NSDictionary newWithContentsOf:path immutable:immutable];
}

- (id)initWithContentsOfURL:(NSURL *)url
{
    BOOL immutable = ![self isKindOfClass:[NSMutableDictionary class]];
    [self release];
    return [NSDictionary newWithContentsOf:url immutable:immutable];
}

- (id)initWithContentsOfURL:(NSURL *)url error:(NSError **)error
{
    BOOL immutable = ![self isKindOfClass:[NSMutableDictionary class]];
    [self release];
    return [NSDictionary newWithContentsOf:url immutable:immutable error:error];
}

@end


@implementation NSDictionary (NSExtendedDictionary)

- (void)__apply:(void (*)(const void *, const void *, void *))applier context:(void *)context
{
    for (id<NSCopying> key in self)
    {
        id value = [self objectForKey:key];
        applier(key, value, context);
    }
}

- (NSArray *)allKeys
{
    id stack_objects[kDictStackObjectsSize];
    id * volatile keys = stack_objects;
    NSUInteger cap = kDictStackObjectsSize;
    NSUInteger n = 0;
    NSArray *retval = nil;

    @try
    {
        for (id key in self)
        {
            if (n == cap)
            {
                id *tmp = grow_dict_buf(keys, stack_objects, n, &cap);
                if (tmp == NULL)
                {
                    [NSException raise:NSMallocException format:@"unable to allocate space to store dictionary keys"];
                    return nil;
                }
                keys = tmp;
            }
            keys[n++] = key;
        }
        retval = [[NSArray alloc] initWithObjects:keys count:n];
    }
    @finally
    {
        if (keys != stack_objects)
        {
            free(keys);
        }
    }
    return [retval autorelease];
}

- (NSArray *)allKeysForObject:(id)anObject
{
    NSUInteger count = [self count];
    NSMutableArray *keys = [[NSMutableArray alloc] initWithCapacity:count];
    NSEnumerator *enumerator = [self keyEnumerator];
    id key = nil;

    while (key = [enumerator nextObject])
    {
        if ([[self objectForKey:key] isEqual:anObject])
        {
            [keys addObject:key];
        }
    }

    NSArray *retval = [keys copy];
    [keys release];
    return [retval autorelease];
}

- (NSArray *)allValues
{
    id stack_objects[kDictStackObjectsSize];
    id * volatile values = stack_objects;
    NSUInteger cap = kDictStackObjectsSize;
    NSUInteger n = 0;
    NSArray *retval = nil;

    @try
    {
        for (id key in self)
        {
            if (n == cap)
            {
                id *tmp = grow_dict_buf(values, stack_objects, n, &cap);
                if (tmp == NULL)
                {
                    [NSException raise:NSMallocException format:@"unable to allocate space to store dictionary values"];
                    return nil;
                }
                values = tmp;
            }
            values[n++] = [self objectForKey:key];
        }
        retval = [[NSArray alloc] initWithObjects:values count:n];
    }
    @finally
    {
        if (values != stack_objects)
        {
            free(values);
        }
    }
    return [retval autorelease];
}

- (NSString *)description
{
    return [self descriptionWithLocale:nil indent:0];
}

- (NSString *)descriptionWithLocale:(id)locale
{
    return [self descriptionWithLocale:locale indent:0];
}

static NSString *_getDescription(id obj, id locale, int level)
{
    if ([obj isKindOfClass:[NSDictionary class]] || [obj isKindOfClass:[NSArray class]])
    {
        return [obj descriptionWithLocale:locale indent:level + 1];
    }
    else if ([obj respondsToSelector:@selector(descriptionWithLocale:)])
    {
        return [obj descriptionWithLocale:locale];
    }
    else
    {
        return [obj description];
    }
}

- (NSString *)descriptionWithLocale:(id)locale indent:(NSUInteger)level
{
    CFMutableStringRef description = CFStringCreateMutable(kCFAllocatorDefault, 0);
    CFStringAppendFormat(description, NULL, CFSTR("%*s{\n"), (int)level * strlen(INDENT), "");
    int count = [self count];
    id *keys = (id *)malloc(sizeof(id) * count);
    [self getObjects:nil andKeys:keys];

    Class checkKeyClass = nil;

    for (int i = 0; i < count; i++)
    {
        if (checkKeyClass == nil)
        {
            checkKeyClass = object_getClass(keys[i]);
        }
        else if (checkKeyClass != object_getClass(keys[i]))
        {
            checkKeyClass = nil;
            break;
        }
    }

    if (checkKeyClass && [keys[0] respondsToSelector: @selector(compare:)]) // homogeneous, sortable NSDictionary's should be sorted
    {
        CFIndex *indexes = (CFIndex *)malloc(count * sizeof(CFIndex));
#if __BLOCKS__
        CFSortIndexes(indexes, count, 0, ^(CFIndex i1, CFIndex i2) {
            return (CFComparisonResult)[keys[i1] compare: keys[i2]];
        });
#else
        _CFSortIndexesWithFunction(indexes, count, 0, __NSCompareKeys, keys);
#endif

        for (int i = 0; i < count; i++)
        {
            id key = keys[indexes[i]];
            id value = [self objectForKey:key];
            NSString *valueDescription = _getDescription(value, locale, level);
            NSString *keyDescription = _getDescription(key, locale, level);
            CFStringAppendFormat(description, NULL, CFSTR("%*s%@ = %@;\n"), ((int)level + 1)  * strlen(INDENT), "", keyDescription, valueDescription);
        }

        free(indexes);
    }
    else {
        NSEnumerator *enumerator = [self keyEnumerator];

        for (id key  = [enumerator nextObject]; key != nil; key = [enumerator nextObject])
        {
            id value = [self objectForKey:key];
            NSString *valueDescription = _getDescription(value, locale, level);
            NSString *keyDescription = _getDescription(key, locale, level);
            CFStringAppendFormat(description, NULL, CFSTR("%*s%@ = %@;\n"), ((int)level + 1)  * strlen(INDENT), "", keyDescription, valueDescription);
        }
    }
    CFStringAppendFormat(description, NULL, CFSTR("%*s}"), (int)level * strlen(INDENT), "");
    CFStringRef desc = CFStringCreateCopy(kCFAllocatorDefault, description);
    CFRelease(description);
    free(keys);
    return [(NSString *)desc autorelease];
}

- (NSUInteger)hash
{
    return [self count];
}

- (BOOL)isEqual:(id)other
{
    if (![other isNSDictionary__])
    {
        return NO;
    }

    return [self isEqualToDictionary:other];
}

- (BOOL)isEqualToDictionary:(NSDictionary *)otherDictionary
{
    if (self == otherDictionary)
    {
        return YES;
    }

    if (![otherDictionary isKindOfClass:[NSDictionary class]])
    {
        // @throw [NSException exceptionWithName:NSInvalidArgumentException reason:@"Second argument is not a dictionary" userInfo:nil];
        return NO;
    }

    if ([self count] != [otherDictionary count])
    {
        return NO;
    }

    for (NSString* key in [self allKeys]) 
    {
        id val = [self objectForKey:key];
        id otherVal = [otherDictionary objectForKey:key];
        if (val == otherVal)
        {
            continue;
        }

        if (![val isEqual:otherVal])
        {
            return NO;
        }
    }

    return YES;
}

- (NSEnumerator *)objectEnumerator
{
    return [[self allValues] objectEnumerator];
}

- (NSArray *)objectsForKeys:(NSArray *)keys notFoundMarker:(id)marker
{
    NSMutableArray *objects = [[NSMutableArray alloc] initWithCapacity:[keys count]];

    for (id key in keys)
    {
        id obj = [self objectForKey:key];

        if (obj == nil)
        {
            obj = marker;
        }

        if (obj != nil)
        {
            [objects addObject:obj];
        }
    }

    NSArray *objs = [objects copy];
    [objects release];
    return [objs autorelease];
}

- (BOOL)writeToFile:(NSString *)path atomically:(BOOL)atomically
{
    NSData *data = (NSData *)_CFPropertyListCreateXMLData(kCFAllocatorDefault, (CFPropertyListRef)self, true);
    BOOL success = [data writeToFile:path atomically:atomically];
    [data release];
    return success;
}

- (BOOL)writeToURL:(NSURL *)url atomically:(BOOL)atomically
{
    NSData *data = (NSData *)_CFPropertyListCreateXMLData(kCFAllocatorDefault, (CFPropertyListRef)self, true);
    BOOL success = [data writeToURL:url atomically:atomically];
    [data release];
    return success;
}

- (BOOL)writeToURL:(NSURL *)url error:(NSError **)error
{
    // autoreleased: writeToURL:options:error: raises for a nil URL, which would skip a manual release
    NSData *data = [(NSData *)_CFPropertyListCreateXMLData(kCFAllocatorDefault, (CFPropertyListRef)self, true) autorelease];
    if (data == nil) {
        // 3852 is NSPropertyListWriteInvalidError, which FoundationErrors.h does not declare yet
        if (error != NULL) {
            *error = [NSError errorWithDomain:NSCocoaErrorDomain code:3852 userInfo:nil];
        }
        return NO;
    }
    // the data writer reports the real cause (permission, missing directory, ...)
    BOOL success = [data writeToURL:url options:NSDataWritingAtomic error:error];
    return success;
}

- (NSArray *)keysSortedByValueUsingSelector:(SEL)comparator
{
#if __BLOCKS__
    return [[self allKeys] sortedArrayUsingComparator:^NSComparisonResult(id obj1, id obj2) {
        id val1 = [self objectForKey:obj1];
        id val2 = [self objectForKey:obj2];
        return (NSComparisonResult)[val1 performSelector:comparator withObject:val2];
    }];
#else
    NSArray *keys = [self allKeys];
    NSUInteger count = [keys count];
    id *keyList = malloc(sizeof(id) * (count ? count : 1));
    CFIndex *indexes = malloc(sizeof(CFIndex) * (count ? count : 1));
    [keys getObjects:keyList range:NSMakeRange(0, count)];
    __NSValueSortContext context = { self, keyList, comparator };
    _CFSortIndexesWithFunction(indexes, count, NSSortStable, __NSCompareValuesUsingSelector, &context);
    for (NSUInteger i = 0; i < count; i++) {
        indexes[i] = (CFIndex)keyList[indexes[i]]; // re-use indexes allocation
    }
    free(keyList);
    NSArray *result = [[NSArray alloc] initWithObjects:(id *)indexes count:count];
    free(indexes);
    return [result autorelease];
#endif
}

- (void)getObjects:(id __unsafe_unretained [])objects andKeys:(id __unsafe_unretained [])keys count:(NSUInteger)count
{
    if (objects == NULL && keys == NULL)
    {
        // nothing to do here... move along.
        return;
    }

    NSEnumerator *enumerator = [self keyEnumerator];
    id key = nil;
    NSUInteger idx = 0;
    while (key = [enumerator nextObject])
    {
        if (idx >= count) {
            break;
        }

        if (keys != NULL)
        {
            keys[idx] = key;
        }

        if (objects != NULL)
        {
            objects[idx] = [self objectForKey:key];
        }

        idx++;
    }
}

- (void)getObjects:(id __unsafe_unretained [])objects andKeys:(id __unsafe_unretained [])keys
{
    return [self getObjects: objects andKeys: keys count: [self count]];
}

- (id)objectForKeyedSubscript:(id)key
{
    return [self objectForKey:key];
}

#if __BLOCKS__
- (void)enumerateKeysAndObjectsUsingBlock:(void (^)(id key, id obj, BOOL *stop))block
{
    [self enumerateKeysAndObjectsWithOptions:0 usingBlock:block];
}
#endif /* __BLOCKS__ */

#if __BLOCKS__
- (void)enumerateKeysAndObjectsWithOptions:(NSEnumerationOptions)opts usingBlock:(void (^)(id key, id obj, BOOL *stop))block
{
    if (!(opts & (NSEnumerationConcurrent | NSEnumerationReverse)) && ![self isKindOfClass:[NSMutableDictionary class]])
    {
        BOOL stop = NO;
        for (id key in self)
        {
            id obj = [self objectForKey:key];
            block(key, obj, &stop);
            if (stop)
            {
                break;
            }
        }
        return;
    }

    NSArray *keys = nil;
    if (opts & NSEnumerationReverse)
    {
        keys = [[[self allKeys] reverseObjectEnumerator] allObjects];
    }
    else
    {
        keys = [self allKeys];
    }

    if (opts & NSEnumerationConcurrent)
    {
        __block BOOL stop = NO;
        dispatch_apply([keys count], dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^(size_t iter){
            if (!stop)
            {
                id key = [keys objectAtIndex:iter];
                id obj = [self objectForKey:key];
                block(key, obj, &stop);
            }
        });
    }
    else
    {
        id key = NULL;
        BOOL stop = NO;
        NSUInteger idx = 0;
        NSUInteger count = [self count];

        while(idx < count && (key = [keys objectAtIndex:idx]) && !stop)
        {
            id obj = [self objectForKey:key];
            block(key, obj, &stop);
            idx++;
        }
    }
}
#endif /* __BLOCKS__ */

#if __BLOCKS__
- (NSArray *)keysSortedByValueUsingComparator:(NSComparator)cmptr
{
    return [self keysSortedByValueWithOptions:NSSortStable usingComparator:cmptr];

}
#endif /* __BLOCKS__ */

#if __BLOCKS__
- (NSArray *)keysSortedByValueWithOptions:(NSSortOptions)opts usingComparator:(NSComparator)cmptr
{
    return [[self allKeys] sortedArrayWithOptions:opts usingComparator:^NSComparisonResult(id obj1, id obj2) {
        id val1 = [self objectForKey:obj1];
        id val2 = [self objectForKey:obj2];
        return cmptr(val1, val2);
    }];
}
#endif /* __BLOCKS__ */

#if __BLOCKS__
- (NSSet *)keysOfEntriesPassingTest:(BOOL (^)(id key, id obj, BOOL *stop))predicate
{
    return [self keysOfEntriesWithOptions:0 passingTest:predicate];
}
#endif /* __BLOCKS__ */

#if __BLOCKS__
- (NSSet *)keysOfEntriesWithOptions:(NSEnumerationOptions)opts passingTest:(BOOL (^)(id key, id obj, BOOL *stop))predicate
{
    NSArray *keys = nil;
    if (opts & NSEnumerationReverse)
    {
        keys = [[[self allKeys] reverseObjectEnumerator] allObjects];
    }
    else
    {
        keys = [self allKeys];
    }

    __block NSMutableSet *found = [[NSMutableSet alloc] initWithCapacity:[keys count]];

    if (opts & NSEnumerationConcurrent)
    {
        __block BOOL stop = NO;
        dispatch_apply([keys count], dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^(size_t iter){
            if (!stop)
            {
                id key = [keys objectAtIndex:iter];
                id obj = [self objectForKey:key];

                if (predicate(key, obj, &stop))
                {
                    [found addObject:key];
                }
            }
        });
    }
    else
    {
        BOOL stop = NO;
        NSUInteger idx = 0;
        NSUInteger count = [keys count];

        while (!stop && idx < count)
        {
            id key = [keys objectAtIndex:idx];
            id obj = [self objectForKey:key];

            if (predicate(key, obj, &stop))
            {
                [found addObject:key];
            }

            idx++;
        }
    }

    NSSet *set = [found copy];
    [found release];
    return [set autorelease];
}
#endif /* __BLOCKS__ */

@end


@implementation NSMutableDictionary (NSExtendedMutableDictionary)

- (void)addEntriesFromDictionary:(NSDictionary *)otherDictionary
{
    if (otherDictionary == self || otherDictionary == nil)
    {
        return;
    }

    NSEnumerator *enumerator = [otherDictionary keyEnumerator];
    id key = nil;

    while (key = [enumerator nextObject])
    {
        [self setObject:[otherDictionary objectForKey:key] forKey:key];
    }
}

- (void)removeAllObjects
{
    NSEnumerator *enumerator = [self keyEnumerator];
    id key = nil;

    while (key = [enumerator nextObject])
    {
        [self removeObjectForKey:key];
    }
}

- (void)removeObjectsForKeys:(NSArray *)keyArray
{
    for (id key in keyArray)
    {
        [self removeObjectForKey:key];
    }
}

- (void)setDictionary:(NSDictionary *)otherDictionary
{
    if (otherDictionary == self)
    {
        return;
    }

    [otherDictionary retain];
    @try
    {
        [self removeAllObjects];
        [self addEntriesFromDictionary:otherDictionary];
    }
    @finally
    {
        [otherDictionary release];
    }
}

- (void)setObject:(id)obj forKeyedSubscript:(id <NSCopying>)key
{
    if (obj == nil)
        [self removeObjectForKey:key];
    else
        [self setObject:obj forKey:key];
}

@end

static const NSUInteger kDictPresizeMax = (1UL << 24);

static void cfdict_set_entry(__NSCFDictionary *dict, id obj, id key, SEL cmd)
{
    if ((obj == nil) || (key == nil))
    {
        @throw [NSException exceptionWithName:NSInvalidArgumentException reason:@"Cannot set nil objects nor nil keys" userInfo:nil];
        return;
    }

    id keyCopy = sNSDictionaryCopyKey(key, cmd);
    @try
    {
        if (UNLIKELY(_CFDictionaryGetKVOBit((CFDictionaryRef)dict)))
        {
            [dict willChangeValueForKey:key];
            CFDictionarySetValue((CFMutableDictionaryRef)dict, (const void *)keyCopy, (const void *)obj);
            [dict didChangeValueForKey:key];
        }
        else
        {
            CFDictionarySetValue((CFMutableDictionaryRef)dict, (const void *)keyCopy, (const void *)obj);
        }
    }
    @finally
    {
        [keyCopy release];
    }
}

@implementation __NSCFDictionary

+ (BOOL)automaticallyNotifiesObserversForKey:(NSString *)key
{
    return NO;
}

- (void)setObservationInfo:(void *)info
{
    if (info != NULL)
    {
        _CFDictionarySetKVOBit((CFDictionaryRef)self, 1);
        [super setObservationInfo:info];
    }
    else
    {
        [super setObservationInfo:NULL];
        _CFDictionarySetKVOBit((CFDictionaryRef)self, 0);
    }
}

- (void)removeAllObjects
{
    if (_CFDictionaryIsMutable((CFDictionaryRef)self))
    {
        CFDictionaryRemoveAllValues((CFMutableDictionaryRef)self);
    }
    else
    {
        NSInvalidMutation();
    }
}

- (void)removeObjectForKey:(id)key
{
    if (_CFDictionaryIsMutable((CFDictionaryRef)self))
    {
        if (key == nil)
        {
            @throw [NSException exceptionWithName:NSInvalidArgumentException reason:@"Cannot remove a nil key" userInfo:nil];
            return;
        }

        CFDictionaryRemoveValue((CFMutableDictionaryRef)self, (const void *)key);
    }
    else
    {
        NSInvalidMutation();
    }
}

- (void)setObject:(id)obj forKey:(id)key
{
    if (_CFDictionaryIsMutable((CFDictionaryRef)self))
    {
        cfdict_set_entry(self, obj, key, _cmd);
    }
    else
    {
        NSInvalidMutation();
    }
}

- (void)addEntriesFromDictionary:(NSDictionary *)otherDictionary
{
    if (!_CFDictionaryIsMutable((CFDictionaryRef)self))
    {
        NSInvalidMutation();
        return;
    }
    if (otherDictionary == self || otherDictionary == nil)
    {
        return;
    }
    NSUInteger otherCount = [otherDictionary count];
    if (otherCount == 0)
    {
        return;
    }
    if (CFDictionaryGetCount((CFDictionaryRef)self) == 0 && otherCount <= kDictPresizeMax)
    {
        _CFDictionarySetCapacity((CFMutableDictionaryRef)self, otherCount);
    }
    for (id key in otherDictionary)
    {
        cfdict_set_entry(self, [otherDictionary objectForKey:key], key, _cmd);
    }
}

- (void)setDictionary:(NSDictionary *)otherDictionary
{
    if (!_CFDictionaryIsMutable((CFDictionaryRef)self))
    {
        NSInvalidMutation();
        return;
    }
    if (otherDictionary == self)
    {
        return;
    }
    [otherDictionary retain];
    @try
    {
        NSUInteger otherCount = (otherDictionary != nil) ? [otherDictionary count] : 0;
        CFDictionaryRemoveAllValues((CFMutableDictionaryRef)self);
        if (otherCount > 0)
        {
            if (CFDictionaryGetCount((CFDictionaryRef)self) == 0 && otherCount <= kDictPresizeMax)
            {
                _CFDictionarySetCapacity((CFMutableDictionaryRef)self, otherCount);
            }
            for (id key in otherDictionary)
            {
                cfdict_set_entry(self, [otherDictionary objectForKey:key], key, _cmd);
            }
        }
    }
    @finally
    {
        [otherDictionary release];
    }
}

- (void)removeObjectsForKeys:(NSArray *)keyArray
{
    if (!_CFDictionaryIsMutable((CFDictionaryRef)self))
    {
        NSInvalidMutation();
        return;
    }
    if (keyArray == nil)
    {
        return;
    }
    for (id key in keyArray)
    {
        if (key == nil)
        {
            @throw [NSException exceptionWithName:NSInvalidArgumentException reason:@"Cannot remove a nil key" userInfo:nil];
            return;
        }
        CFDictionaryRemoveValue((CFMutableDictionaryRef)self, (const void *)key);
    }
}

- (NSEnumerator *)keyEnumerator
{
    return [[[__NSFastEnumerationEnumerator alloc] initWithObject:self] autorelease];
}

- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id __unsafe_unretained [])buffer count:(NSUInteger)len
{
    return _CFDictionaryFastEnumeration((CFDictionaryRef)self, state, buffer, len);
}

- (id)objectForKey:(id)key
{
    if (key == nil)
    {
        return nil;
    }
    return (id)CFDictionaryGetValue((CFDictionaryRef)self, (const void *)key);
}

- (NSUInteger)count
{
    return CFDictionaryGetCount((CFDictionaryRef)self);
}

- (void)getObjects:(id [])objects andKeys:(id [])keys count:(NSUInteger)count
{
    // fastpath: if the provided buffers are large enough, just defer to CFDictionary
    if (count >= self.count) {
        return [self getObjects: objects andKeys: keys];
    }

    // otherwise, do it ourselves
    NSUInteger index = 0;
    for (id key in self) {
        if (index >= count) {
            break;
        }

        keys[index] = key;
        objects[index] = [self objectForKey: key];
        ++index;
    }
}

- (void)getObjects:(id [])objects andKeys:(id [])keys
{
    CFDictionaryGetKeysAndValues((CFDictionaryRef)self, (const void **)keys, (const void **)objects);
}

- (NSArray *)allKeys
{
    return copy_cfdict_elements((CFDictionaryRef)self, YES);
}

- (NSArray *)allValues
{
    return copy_cfdict_elements((CFDictionaryRef)self, NO);
}

#if __BLOCKS__
- (void)enumerateKeysAndObjectsWithOptions:(NSEnumerationOptions)opts usingBlock:(void (^)(id key, id obj, BOOL *stop))block
{
    if ((opts & (NSEnumerationConcurrent | NSEnumerationReverse)) || _CFDictionaryIsMutable((CFDictionaryRef)self))
    {
        [super enumerateKeysAndObjectsWithOptions:opts usingBlock:block];
        return;
    }
    if (CFDictionaryGetCount((CFDictionaryRef)self) == 0)
    {
        return;
    }
    CFBasicHashApply((CFConstBasicHashRef)self, ^(CFBasicHashBucket bkt) {
        BOOL stop = NO;
        block((id)bkt.weak_key, (id)bkt.weak_value, &stop);
        return (Boolean)!stop;
    });
}
#endif /* __BLOCKS__ */

- (id)mutableCopyWithZone:(NSZone *)zone
{
    return (id)CFDictionaryCreateMutableCopy(kCFAllocatorDefault, 0, (CFDictionaryRef)self);
}

- (id)copyWithZone:(NSZone *)zone
{
    return (id)CFDictionaryCreateCopy(kCFAllocatorDefault, (CFDictionaryRef)self);
}

- (Class)classForCoder
{
    if (_CFDictionaryIsMutable((CFDictionaryRef)self))
    {
        return [NSMutableDictionary class];
    }
    else
    {
        return [NSDictionary class];
    }
}

- (BOOL)isKindOfClass:(Class)aClass
{
    if (aClass == [NSMutableDictionary class] && !_CFDictionaryIsMutable((CFDictionaryRef)self))
    {
        return NO;
    }

    return [super isKindOfClass:aClass];
}

- (NSUInteger)retainCount
{
    return CFGetRetainCount((CFTypeRef)self);
}

- (BOOL)_isDeallocating
{
    return _CFIsDeallocating((CFTypeRef)self);
}

- (BOOL)_tryRetain
{
    return _CFTryRetain((CFTypeRef)self) != NULL;
}

- (oneway void)release
{
    CFRelease((CFTypeRef)self);
}

- (id)retain
{
    return (id)CFRetain((CFTypeRef)self);
}

- (NSUInteger)hash
{
    return CFHash((CFTypeRef)self);
}

- (BOOL)isEqual:(id)obj
{
    if (obj == nil)
    {
        return NO;
    }

    return CFEqual((CFTypeRef)self, (CFTypeRef)obj);
}

@end

@implementation __NSDictionaryI

+ (id)allocWithZone:(NSZone *)zone
{
    return (id)[__NSPlaceholderDictionary allocWithZone:zone];
}

+ (BOOL)automaticallyNotifiesObserversForKey:(NSString *)key
{
    return NO;
}

+ (id)__new:(const id *)objects :(const id *)keys :(NSUInteger)count :(BOOL)immutable :(BOOL)copyKeys
{
    NSUInteger sz = count * sizeof(id);
    __NSDictionaryI *dict = ___CFAllocateObject2(self, sz * 2);
    dict->_used = count;
    id *keysAndObjects = (id *)object_getIndexedIvars(dict);

    for (NSUInteger idx = 0; idx < count * 2; idx += 2)
    {
        keysAndObjects[idx] = [keys[idx / 2] copy];
        keysAndObjects[idx + 1] = [objects[idx / 2] retain];
    }

    return dict;
}

/*
// add this in when __NSDictionaryM is implemented
- (id)mutableCopyWithZone:(NSZone *)zone
{

}
*/

- (void)dealloc
{
    id *keysAndObjects = (id *)object_getIndexedIvars(self);

    for (NSUInteger idx = 0; idx < _used * 2; idx += 2)
    {
        [keysAndObjects[idx] release];
        [keysAndObjects[idx + 1] release];
    }

    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id __unsafe_unretained [])buffer count:(NSUInteger)len
{
    id *keysAndObjects = NULL;
    state->extra[0] = [self count];

    if (state->state >= state->extra[0])
    {
        return 0;
    }
    
    if (state->extra[1] == 0)
    {
        state->extra[1] = (unsigned long)object_getIndexedIvars(self);
    }

    keysAndObjects = (id *)state->extra[1];
    
    if (state->mutationsPtr == NULL)
    {
        state->mutationsPtr = &state->extra[0];
    }
    
    id key = keysAndObjects[0];
    NSUInteger idx = 0;
    
    while (key != nil && idx < len && idx < state->extra[0])
    {
        buffer[idx] = key;
        key = keysAndObjects[idx * 2];
        idx++;
    }

    state->state += idx;
    state->extra[1] += sizeof(id) * idx * 2;
    state->itemsPtr = buffer;
    return idx;
}

- (void)getObjects:(id __unsafe_unretained [])objects andKeys:(id __unsafe_unretained [])keys count: (NSUInteger)count
{
    id *keysAndObjects = (id *)object_getIndexedIvars(self);

    for (NSUInteger idx = 0; idx < _used * 2 && idx < count * 2; idx += 2)
    {
        keys[idx] = keysAndObjects[idx];
        objects[idx] = keysAndObjects[idx + 1];
    }
}

- (void)getObjects:(id __unsafe_unretained [])objects andKeys:(id __unsafe_unretained [])keys
{
    return [self getObjects: objects andKeys: keys count: _used];
}

- (NSEnumerator *)keyEnumerator
{
    return [[[__NSFastEnumerationEnumerator alloc] initWithObject:self] autorelease];
}

- (id)objectForKey:(id)key
{
    id *keysAndObjects = (id *)object_getIndexedIvars(self);
    // NOTE: This is probably ineffecient and should be refactored somewhat for speed
    // thankfully NSDictionaryI should only be used for small dictionaries so the perf
    // hit should be relatively small

    for (NSUInteger idx = 0; idx < _used * 2; idx += 2)
    {
        if ([keysAndObjects[idx] hash] == [key hash])
        {
            if ([keysAndObjects[idx] isEqual:key])
            {
                return keysAndObjects[idx + 1];
            }
        }
    }
    return nil;
}

- (NSUInteger)count
{
    return _used;
}

@end
