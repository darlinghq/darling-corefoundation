//
//  NSSharedKeyDictionary.m
//  CoreFoundation
//
//  Copyright (c) 2014 Apportable. All rights reserved.
//

#import "NSSharedKeyDictionary.h"
#import <Foundation/NSException.h>
#import <Foundation/NSKeyValueObserving.h>
#include <stdlib.h>

@implementation NSSharedKeyDictionary

+ (id)sharedKeyDictionaryWithKeySet:(NSSharedKeySet *)keySet
{
    return [[[self alloc] initWithKeySet:keySet] autorelease];
}

- (id)initWithKeySet:(NSSharedKeySet *)keySet
{
    self = [super init];
    if (!self)
    {
        return nil;
    }
    if (keySet == nil)
    {
        [self release];
        return nil;
    }
    _keyMap = [keySet retain];
    _ifkIMP = (NSUInteger (*)(id, SEL, id))[keySet methodForSelector:@selector(indexForKey:)];
    NSUInteger mapCount = [keySet count];
    if (mapCount > 0)
    {
        _values = calloc(mapCount, sizeof(id));
        if (_values == NULL)
        {
            [_keyMap release];
            _keyMap = nil;
            [self release];
            return nil;
        }
    }
    return self;
}

- (void)dealloc
{
    if (_values != NULL)
    {
        NSUInteger mapCount = [_keyMap count];
        for (NSUInteger i = 0; i < mapCount; i++)
        {
            [_values[i] release];
        }
        free(_values);
        _values = NULL;
    }
    [_keyMap release];
    _keyMap = nil;
    [_sideDic release];
    _sideDic = nil;
    [super dealloc];
}

- (NSSharedKeySet *)keySet
{
    return _keyMap;
}

- (void)removeObjectForKey:(id)key
{
    if (key == nil)
    {
        [NSException raise:NSInvalidArgumentException format:@"NSSharedKeyDictionary key cannot be nil"];
        return;
    }
    NSUInteger idx = _ifkIMP(_keyMap, @selector(indexForKey:), key);
    if (idx == NSNotFound)
    {
        if (_sideDic != nil && [_sideDic objectForKey:key] != nil)
        {
            _mutations++;
            [_sideDic removeObjectForKey:key];
        }
    }
    else if (_values[idx] != nil)
    {
        _mutations++;
        id oldVal = _values[idx];
        _values[idx] = nil;
        _count--;
        [oldVal release];
    }
}

- (void)setObject:(id)object forKey:(id)key
{
    if (key == nil || object == nil)
    {
        [NSException raise:NSInvalidArgumentException format:@"NSSharedKeyDictionary key and object cannot be nil"];
        return;
    }
    NSUInteger idx = _ifkIMP(_keyMap, @selector(indexForKey:), key);
    if (idx == NSNotFound)
    {
        if (_sideDic == nil)
        {
            _sideDic = [[NSMutableDictionary alloc] init];
        }
        [self willChangeValueForKey:key];
        [_sideDic setObject:object forKey:key];
        _mutations++;
        [self didChangeValueForKey:key];
    }
    else
    {
        _mutations++;
        id oldVal = _values[idx];
        _values[idx] = [object retain];
        if (oldVal != nil)
        {
            [oldVal release];
        }
        else
        {
            _count++;
        }
    }
}

- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id __unsafe_unretained [])buffer count:(NSUInteger)len
{
    if (len == 0)
    {
        return 0;
    }
    NSUInteger mapCount = [_keyMap count];
    NSUInteger num = 0;

    // Phase lives in extra[4] (not extra[0]) because __NSFastEnumerationEnumerator writes extra[0].
    if (state->extra[4] == 0)
    {
        NSUInteger slot = state->state;
        while (num < len && slot < mapCount)
        {
            if (_values[slot] != nil)
            {
                buffer[num++] = [_keyMap keyAtIndex:slot];
            }
            slot++;
        }
        state->state = slot;
        if (slot >= mapCount)
        {
            if ([_sideDic count] > 0)
            {
                state->extra[4] = 1;
                state->extra[1] = 0;
            }
            else
            {
                state->extra[4] = 2;
            }
        }
    }

    if (state->extra[4] == 1 && num < len)
    {
        // __NSCFDictionary (CFBasicHash) stores its fast-enum cursor solely in state->state.
        NSFastEnumerationState subState = { 0 };
        subState.state = state->extra[1];
        NSUInteger sideNum = [_sideDic countByEnumeratingWithState:&subState objects:(buffer + num) count:(len - num)];
        if (sideNum == 0)
        {
            state->extra[4] = 2;
        }
        else
        {
            if (sideNum > len - num)
            {
                sideNum = len - num;
            }
            if (subState.itemsPtr != (buffer + num))
            {
                for (NSUInteger i = 0; i < sideNum; i++)
                {
                    buffer[num + i] = subState.itemsPtr[i];
                }
            }
            state->extra[1] = subState.state;
            num += sideNum;
        }
    }

    state->itemsPtr = buffer;
    state->mutationsPtr = (unsigned long *)&_mutations;
    return num;
}

- (NSEnumerator *)keyEnumerator
{
    NSUInteger total = [self count];
    if (total == 0)
    {
        return [[NSArray array] objectEnumerator];
    }
    NSMutableArray *keys = [NSMutableArray arrayWithCapacity:total];
    NSUInteger mapCount = [_keyMap count];
    for (NSUInteger i = 0; i < mapCount; i++)
    {
        if (_values[i] != nil)
        {
            [keys addObject:[_keyMap keyAtIndex:i]];
        }
    }
    if ([_sideDic count] > 0)
    {
        [keys addObjectsFromArray:[_sideDic allKeys]];
    }
    return [keys objectEnumerator];
}

- (void)getObjects:(id *)objects andKeys:(id *)keys count:(NSUInteger)count
{
    if (count == 0 || (objects == NULL && keys == NULL))
    {
        return;
    }
    NSUInteger mapCount = [_keyMap count];
    NSUInteger written = 0;
    for (NSUInteger i = 0; i < mapCount && written < count; i++)
    {
        if (_values[i] != nil)
        {
            if (objects != NULL)
            {
                objects[written] = _values[i];
            }
            if (keys != NULL)
            {
                keys[written] = [_keyMap keyAtIndex:i];
            }
            written++;
        }
    }
    if (written < count && _sideDic != nil)
    {
        NSUInteger rem = count - written;
        // __NSCFDictionary's partial path (count < self.count) dereferences NULL buffers unconditionally.
        if (rem >= [_sideDic count])
        {
            [_sideDic getObjects:(objects ? objects + written : NULL)
                         andKeys:(keys ? keys + written : NULL)
                           count:rem];
        }
        else
        {
            NSFastEnumerationState subState = { 0 };
            id sbuf[16];
            while (written < count)
            {
                NSUInteger take = count - written;
                if (take > 16)
                {
                    take = 16;
                }
                NSUInteger n = [_sideDic countByEnumeratingWithState:&subState objects:sbuf count:take];
                if (n == 0)
                {
                    break;
                }
                for (NSUInteger i = 0; i < n && written < count; i++)
                {
                    id k = subState.itemsPtr[i];
                    if (objects != NULL)
                    {
                        objects[written] = [_sideDic objectForKey:k];
                    }
                    if (keys != NULL)
                    {
                        keys[written] = k;
                    }
                    written++;
                }
            }
        }
    }
}

- (id)objectForKey:(id)key
{
    if (key == nil)
    {
        return nil;
    }
    NSUInteger idx = _ifkIMP(_keyMap, @selector(indexForKey:), key);
    if (idx == NSNotFound)
    {
        return [_sideDic objectForKey:key];
    }
    return _values[idx];
}

- (NSUInteger)count
{
    return _count + [_sideDic count];
}

@end
