//
//  NSSharedKeySet.m
//  CoreFoundation
//
//  Copyright (c) 2014 Apportable. All rights reserved.
//

#import "NSSharedKeySet.h"
#import <Foundation/NSException.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define SKS_HASH_THRESHOLD 8
_Static_assert(sizeof(id) == sizeof(NSUInteger), "NSSharedKeySet expects pointer-sized NSUInteger");

static inline NSUInteger _sksTableCap(NSUInteger count)
{
    if (count > ((NSUInteger)-1) / 2)
    {
        return 0;
    }
    NSUInteger needed = count * 2;
    NSUInteger cap = 16;
    while (cap < needed)
    {
        if (cap > ((NSUInteger)-1) / 2)
        {
            return 0;
        }
        cap *= 2;
    }
    return cap;
}

static inline NSUInteger *_sksHashMeta(id *keys, NSUInteger numKey)
{
    return (NSUInteger *)(void *)(keys + numKey);
}

@implementation NSSharedKeySet

+ (id)keySetWithKeys:(NSArray *)keyArray
{
    NSUInteger count = [keyArray count];
    if (count == 0)
    {
        return [[[self alloc] initWithKeys:NULL count:0] autorelease];
    }
    id stackBuf[64];
    id *keys = stackBuf;
    if (count > 64)
    {
        if (count > SIZE_MAX / sizeof(id))
        {
            return nil;
        }
        keys = malloc(sizeof(id) * count);
        if (keys == NULL)
        {
            return nil;
        }
    }
    NSSharedKeySet *keySet = nil;
    @try
    {
        [keyArray getObjects:keys range:NSMakeRange(0, count)];
        keySet = [[self alloc] initWithKeys:keys count:count];
    }
    @finally
    {
        if (keys != stackBuf)
        {
            free(keys);
        }
    }
    return [keySet autorelease];
}

- (id)init
{
    return [self initWithKeys:NULL count:0];
}

- (id)initWithKeys:(id *)keys count:(NSUInteger)count
{
    self = [super init];
    if (!self)
    {
        return nil;
    }
    if (count == 0)
    {
        _keys = NULL;
        _numKey = 0;
        return self;
    }
    if (keys == NULL)
    {
        [self release];
        return nil;
    }

    if (count <= SKS_HASH_THRESHOLD)
    {
        id unique[SKS_HASH_THRESHOLD];
        NSUInteger u = 0;
        @try
        {
            for (NSUInteger i = 0; i < count; i++)
            {
                id k = keys[i];
                if (k == nil)
                {
                    [NSException raise:NSInvalidArgumentException format:@"NSSharedKeySet key cannot be nil"];
                    return nil;
                }
                BOOL dup = NO;
                for (NSUInteger j = 0; j < u; j++)
                {
                    if (unique[j] == k || [unique[j] isEqual:k])
                    {
                        dup = YES;
                        break;
                    }
                }
                if (!dup)
                {
                    unique[u++] = k;
                }
            }
        }
        @catch (id ex)
        {
            [self release];
            @throw ex;
        }
        _keys = malloc(sizeof(id) * u);
        if (_keys == NULL)
        {
            [self release];
            return nil;
        }
        for (NSUInteger i = 0; i < u; i++)
        {
            _keys[i] = [unique[i] retain];
        }
        _numKey = u;
        return self;
    }

    NSUInteger cap = _sksTableCap(count);
    if (cap == 0 || cap > (SIZE_MAX / sizeof(NSUInteger)) - 1 ||
        count > (SIZE_MAX - (1 + cap) * sizeof(NSUInteger)) / sizeof(id))
    {
        [self release];
        return nil;
    }
    size_t bytes = sizeof(id) * count + sizeof(NSUInteger) * (1 + cap);
    id *block = calloc(1, bytes);
    if (block == NULL)
    {
        [self release];
        return nil;
    }
    NSUInteger mask = cap - 1;
    NSUInteger *meta = (NSUInteger *)(void *)(block + count);
    meta[0] = mask;
    NSUInteger *slots = meta + 1;
    volatile NSUInteger u = 0;

    @try
    {
        for (NSUInteger i = 0; i < count; i++)
        {
            id k = keys[i];
            if (k == nil)
            {
                [NSException raise:NSInvalidArgumentException format:@"NSSharedKeySet key cannot be nil"];
                return nil;
            }
            NSUInteger h = [k hash] & mask;
            BOOL dup = NO;
            while (slots[h] != 0)
            {
                NSUInteger existingIdx = slots[h] - 1;
                if (block[existingIdx] == k || [block[existingIdx] isEqual:k])
                {
                    dup = YES;
                    break;
                }
                h = (h + 1) & mask;
            }
            if (!dup)
            {
                block[u] = [k retain];
                slots[h] = u + 1;
                u++;
            }
        }
    }
    @catch (id ex)
    {
        for (NSUInteger r = 0; r < u; r++)
        {
            [block[r] release];
        }
        free(block);
        [self release];
        @throw ex;
    }

    if (u <= SKS_HASH_THRESHOLD)
    {
        id *compact = malloc(sizeof(id) * u);
        if (compact != NULL)
        {
            memcpy(compact, block, sizeof(id) * u);
            free(block);
            _keys = compact;
            _numKey = u;
            return self;
        }
    }
    if (u < count)
    {
        memmove(block + u, meta, sizeof(NSUInteger) * (1 + cap));
    }
    _keys = block;
    _numKey = u;
    return self;
}

- (void)dealloc
{
    if (_keys != NULL)
    {
        for (NSUInteger i = 0; i < _numKey; i++)
        {
            [_keys[i] release];
        }
        free(_keys);
        _keys = NULL;
    }
    [_subSharedKeySet release];
    _subSharedKeySet = nil;
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

- (NSUInteger)keySetCount
{
    if (_subSharedKeySet)
    {
        return [_subSharedKeySet keySetCount] + 1;
    }
    return 0;
}

- (NSUInteger)count
{
    return _numKey;
}

- (NSUInteger)maximumIndex
{
    return _numKey == 0 ? 0 : _numKey - 1;
}

- (BOOL)isEmpty
{
    return _numKey == 0;
}

- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id __unsafe_unretained [])buffer count:(NSUInteger)len
{
    (void)buffer;
    (void)len;
    if (state->state >= _numKey)
    {
        return 0;
    }
    state->extra[0] = _numKey;
    state->state = _numKey;
    state->itemsPtr = _keys;
    state->mutationsPtr = &state->extra[0];
    return _numKey;
}

- (id)keyAtIndex:(NSUInteger)index
{
    if (index >= _numKey)
    {
        return nil;
    }
    return _keys[index];
}

- (NSArray *)allKeys
{
    if (_numKey == 0)
    {
        return [NSArray array];
    }
    return [NSArray arrayWithObjects:_keys count:_numKey];
}

- (NSUInteger)indexForKey:(id)key
{
    if (key == nil || _numKey == 0)
    {
        return NSNotFound;
    }
    if (_numKey <= SKS_HASH_THRESHOLD)
    {
        for (NSUInteger i = 0; i < _numKey; i++)
        {
            if (_keys[i] == key || [_keys[i] isEqual:key])
            {
                return i;
            }
        }
        return NSNotFound;
    }
    NSUInteger *meta = _sksHashMeta(_keys, _numKey);
    NSUInteger mask = meta[0];
    NSUInteger *slots = meta + 1;
    NSUInteger h = [key hash] & mask;
    while (slots[h] != 0)
    {
        NSUInteger idx = slots[h] - 1;
        if (_keys[idx] == key || [_keys[idx] isEqual:key])
        {
            return idx;
        }
        h = (h + 1) & mask;
    }
    return NSNotFound;
}

@end
