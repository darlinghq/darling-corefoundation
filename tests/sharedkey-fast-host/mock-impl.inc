/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Mock Foundation implementations for host-testing NSSharedKeySet.m and NSSharedKeyDictionary.m. */

static NSUInteger fnv1a(const char *s) {
    NSUInteger h = (sizeof(NSUInteger) >= 8) ? 14695981039346656037ULL : 2166136261U;
    for (; *s; s++) {
        h ^= (unsigned char)*s;
        h *= (sizeof(NSUInteger) >= 8) ? 1099511628211ULL : 16777619U;
    }
    return h;
}

@implementation NSObject
+ (id)alloc { return [self allocWithZone:NULL]; }
+ (id)allocWithZone:(NSZone *)z {
    (void)z; NSObject *o = (NSObject *)class_createInstance(self, 0);
    o->_rc = 1; o->_tracked = 1; g_live_objs++; return o;
}
+ (Class)class { return self; }
- (id)init { return self; }
- (id)retain { _rc++; return self; }
- (oneway void)release { if (--_rc <= 0) [self dealloc]; }
- (id)autorelease { return self; }
- (void)dealloc { if (_tracked) g_live_objs--; object_dispose(self); }
- (NSUInteger)hash { return (NSUInteger)(uintptr_t)self; }
- (BOOL)isEqual:(id)other { g_isequal_calls++; return self == other; }
- (void *)methodForSelector:(SEL)sel { return class_getMethodImplementation(object_getClass(self), sel); }
- (void)willChangeValueForKey:(id)key { (void)key; g_kvo_calls++; }
- (void)didChangeValueForKey:(id)key { (void)key; g_kvo_calls++; }
@end

@implementation NSObject (MockUnrec)
- (void)doesNotRecognizeSelector:(SEL)cmd { (void)cmd; g_dead_messages++; }
@end

@implementation NSException
+ (void)raise:(id)name format:(id)fmt, ... { (void)name; (void)fmt; g_exception_raises++; @throw name; }
@end

@interface ArrayEnum : NSEnumerator { NSArray *_arr; NSUInteger _idx; }
+ (ArrayEnum *)withArray:(NSArray *)a;
@end
@implementation NSEnumerator
- (id)nextObject { return nil; }
@end
@implementation ArrayEnum
+ (ArrayEnum *)withArray:(NSArray *)a {
    ArrayEnum *e = [[ArrayEnum alloc] init]; e->_arr = [a retain]; return [e autorelease];
}
- (void)dealloc { [_arr release]; [super dealloc]; }
- (id)nextObject { return _idx < [_arr count] ? [_arr objectAtIndex:_idx++] : nil; }
@end

@implementation NSArray
+ (NSArray *)array { return [[[NSArray alloc] init] autorelease]; }
+ (NSArray *)arrayWithObjects:(const id *)objs count:(NSUInteger)cnt {
    NSArray *a = [[NSArray alloc] init];
    a->_count = cnt; a->_cap = cnt;
    a->_items = (id *)raw_calloc(cnt ? cnt : 1, sizeof(id));
    for (NSUInteger i = 0; i < cnt; i++) a->_items[i] = [objs[i] retain];
    return [a autorelease];
}
- (void)dealloc {
    for (NSUInteger i = 0; i < _count; i++) [_items[i] release];
    raw_free(_items);
    [super dealloc];
}
- (NSUInteger)count { return _count; }
- (id)objectAtIndex:(NSUInteger)i { return _items[i]; }
- (void)getObjects:(id *)buf range:(NSRange)r {
    for (NSUInteger i = 0; i < r.length; i++) buf[i] = _items[r.location + i];
}
- (NSArray *)arrayByAddingObjectsFromArray:(NSArray *)other {
    NSUInteger n = _count + [other count];
    NSMutableArray *m = [NSMutableArray arrayWithCapacity:n];
    [m addObjectsFromArray:self];
    if (other) [m addObjectsFromArray:other];
    return m;
}
- (NSEnumerator *)objectEnumerator { return [ArrayEnum withArray:self]; }
@end

@implementation NSMutableArray
+ (NSMutableArray *)arrayWithCapacity:(NSUInteger)cap {
    NSMutableArray *m = [[NSMutableArray alloc] init];
    m->_cap = cap ? cap : 8;
    m->_items = (id *)raw_calloc(m->_cap, sizeof(id));
    return [m autorelease];
}
- (void)addObject:(id)o {
    if (_count >= _cap) { _cap = _cap ? _cap * 2 : 8; _items = (id *)realloc(_items, _cap * sizeof(id)); }
    _items[_count++] = [o retain];
}
- (void)addObjectsFromArray:(NSArray *)other {
    for (NSUInteger i = 0; i < [other count]; i++) [self addObject:[other objectAtIndex:i]];
}
@end

@implementation NSDictionary
- (void)dealloc {
    for (NSUInteger i = 0; i < _dictCount; i++) { [_keys[i] release]; [_vals[i] release]; }
    raw_free(_keys); raw_free(_vals);
    [super dealloc];
}
- (NSUInteger)count { return _dictCount; }
- (id)objectForKey:(id)k {
    for (NSUInteger i = 0; i < _dictCount; i++) if ([_keys[i] isEqual:k]) return _vals[i];
    return nil;
}
- (NSArray *)allKeys { return [NSArray arrayWithObjects:_keys count:_dictCount]; }
- (NSEnumerator *)keyEnumerator { return [[self allKeys] objectEnumerator]; }
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id __unsafe_unretained [])buffer count:(NSUInteger)len {
    if (state->state == 0) state->mutationsPtr = (unsigned long *)&_dictMutations;
    state->itemsPtr = buffer;
    NSUInteger n = 0;
    while (state->state < _dictCount && n < len) {
        buffer[n++] = _keys[state->state++];
    }
    return n;
}
- (void)getObjects:(id *)objs andKeys:(id *)ks count:(NSUInteger)cnt {
    if (cnt < _dictCount) {
        /* Mirror real __NSCFDictionary partial path: NULL pointers must never reach here. */
        if (!objs || !ks) abort();
    }
    NSUInteger n = cnt < _dictCount ? cnt : _dictCount;
    for (NSUInteger i = 0; i < n; i++) {
        if (objs) objs[i] = _vals[i];
        if (ks) ks[i] = _keys[i];
    }
}
@end

@implementation NSMutableDictionary
- (void)setObject:(id)v forKey:(id)k {
    if (object_getClass(k) == [TrackedObj class] && ((TrackedObj *)k)->_throwOnInsert) {
        [NSException raise:NSInvalidArgumentException format:@"non-copying key"];
        return;
    }
    for (NSUInteger i = 0; i < _dictCount; i++) {
        if ([_keys[i] isEqual:k]) { [v retain]; [_vals[i] release]; _vals[i] = v; _dictMutations++; return; }
    }
    if (_dictCount >= _cap) {
        _cap = _cap ? _cap * 2 : 8;
        _keys = (id *)realloc(_keys, _cap * sizeof(id));
        _vals = (id *)realloc(_vals, _cap * sizeof(id));
    }
    _keys[_dictCount] = [k retain]; _vals[_dictCount] = [v retain]; _dictCount++; _dictMutations++;
}
- (void)removeObjectForKey:(id)k {
    for (NSUInteger i = 0; i < _dictCount; i++) {
        if ([_keys[i] isEqual:k]) {
            [_keys[i] release]; [_vals[i] release];
            _dictCount--; _keys[i] = _keys[_dictCount]; _vals[i] = _vals[_dictCount];
            _dictMutations++;
            return;
        }
    }
}
@end

@implementation MockConstString
- (id)retain { return self; }
- (oneway void)release {}
- (id)autorelease { return self; }
- (NSUInteger)hash { return fnv1a(c_string ? c_string : ""); }
- (BOOL)isEqual:(id)other {
    g_isequal_calls++;
    if (self == other) return YES;
    if (!other || object_getClass(other) != object_getClass(self)) return NO;
    return strcmp(c_string ? c_string : "", [(MockConstString *)other UTF8String]) == 0;
}
- (const char *)UTF8String { return c_string ? c_string : ""; }
@end

@implementation TrackedObj
+ (TrackedObj *)keyWithName:(const char *)s {
    TrackedObj *o = [[TrackedObj alloc] init];
    o->_isKey = 1;
    strncpy(o->_name, s, sizeof(o->_name) - 1);
    g_key_live++;
    return o;
}
+ (TrackedObj *)valueWithTag:(int)tag {
    TrackedObj *o = [[TrackedObj alloc] init];
    o->_isKey = 0;
    o->_tag = tag;
    g_val_live++;
    return o;
}
- (void)dealloc {
    if (_isKey) g_key_live--; else g_val_live--;
    [super dealloc];
}
- (NSUInteger)hash {
    if (_throwOnHash) [NSException raise:NSInvalidArgumentException format:@"hash threw"];
    if (_forceHash) return (NSUInteger)_forceHash;
    return _isKey ? fnv1a(_name) : (NSUInteger)_tag;
}
- (BOOL)isEqual:(id)other {
    g_isequal_calls++;
    if (self == other) return YES;
    if (!other || object_getClass(other) != object_getClass(self)) return NO;
    TrackedObj *o = (TrackedObj *)other;
    if (_isKey && o->_isKey) return strcmp(_name, o->_name) == 0;
    return !_isKey && !o->_isKey && _tag == o->_tag;
}
@end
