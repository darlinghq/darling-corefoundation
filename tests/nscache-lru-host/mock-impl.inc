/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Mock Objective-C runtime, CFDictionary, notifications, weak slots, and assoc-objects. */

static struct { id *slot; id obj; } g_weak_table[256];
static int g_weak_count = 0;

id objc_storeWeak(id *location, id newObj) {
    pthread_mutex_lock(&g_rt_lock);
    for (int i = 0; i < g_weak_count; i++) {
        if (g_weak_table[i].slot == location) {
            g_weak_table[i].obj = newObj; *location = newObj;
            pthread_mutex_unlock(&g_rt_lock); return newObj;
        }
    }
    if (g_weak_count < 256) {
        g_weak_table[g_weak_count].slot = location;
        g_weak_table[g_weak_count].obj = newObj;
        g_weak_count++;
    }
    *location = newObj;
    pthread_mutex_unlock(&g_rt_lock);
    return newObj;
}

void objc_destroyWeak(id *location) {
    pthread_mutex_lock(&g_rt_lock);
    for (int i = 0; i < g_weak_count; i++) {
        if (g_weak_table[i].slot == location) { g_weak_table[i] = g_weak_table[--g_weak_count]; break; }
    }
    *location = nil;
    pthread_mutex_unlock(&g_rt_lock);
}

id objc_loadWeakRetained(id *location) {
    pthread_mutex_lock(&g_rt_lock);
    id obj = nil;
    for (int i = 0; i < g_weak_count; i++) {
        if (g_weak_table[i].slot == location) { obj = g_weak_table[i].obj; break; }
    }
    if (obj) ((NSObject *)obj)->_rc++;
    pthread_mutex_unlock(&g_rt_lock);
    return obj;
}

static void zero_weak_refs_for(id obj) {
    pthread_mutex_lock(&g_rt_lock);
    for (int i = 0; i < g_weak_count; i++) {
        if (g_weak_table[i].obj == obj) { g_weak_table[i].obj = nil; *g_weak_table[i].slot = nil; }
    }
    pthread_mutex_unlock(&g_rt_lock);
}

static struct { id obj; const void *key; id val; } g_assoc[256];
static int g_assoc_count = 0;

static void objc_setAssociatedObject(id obj, const void *key, id val, int policy) {
    (void)policy;
    pthread_mutex_lock(&g_rt_lock);
    for (int i = 0; i < g_assoc_count; i++) {
        if (g_assoc[i].obj == obj && g_assoc[i].key == key) {
            g_assoc[i].val = val; pthread_mutex_unlock(&g_rt_lock); return;
        }
    }
    if (g_assoc_count < 256) {
        g_assoc[g_assoc_count].obj = obj;
        g_assoc[g_assoc_count].key = key;
        g_assoc[g_assoc_count].val = val;
        g_assoc_count++;
    }
    pthread_mutex_unlock(&g_rt_lock);
}

static id objc_getAssociatedObject(id obj, const void *key) {
    pthread_mutex_lock(&g_rt_lock);
    id v = nil;
    for (int i = 0; i < g_assoc_count; i++) {
        if (g_assoc[i].obj == obj && g_assoc[i].key == key) { v = g_assoc[i].val; break; }
    }
    pthread_mutex_unlock(&g_rt_lock);
    return v;
}

static void clear_assoc_for(id obj) {
    pthread_mutex_lock(&g_rt_lock);
    int i = 0;
    while (i < g_assoc_count) {
        if (g_assoc[i].obj == obj) g_assoc[i] = g_assoc[--g_assoc_count];
        else i++;
    }
    pthread_mutex_unlock(&g_rt_lock);
}

static const void *cf_obj_retain(CFAllocatorRef a, const void *v) { (void)a; return v ? [(id)v retain] : NULL; }
static void cf_obj_release(CFAllocatorRef a, const void *v) { (void)a; if (v) [(id)v release]; }
static Boolean cf_obj_equal(const void *a, const void *b) { return (a == b) || (a && b && [(id)a isEqual:(id)b]); }
static const CFDictionaryKeyCallBacks kCFTypeDictionaryKeyCallBacks = { 0, cf_obj_retain, cf_obj_release, NULL, cf_obj_equal, NULL };
static const CFDictionaryValueCallBacks kCFTypeDictionaryValueCallBacks = { 0, cf_obj_retain, cf_obj_release, NULL, cf_obj_equal };

static CFMutableDictionaryRef CFDictionaryCreateMutable(CFAllocatorRef a, CFIndex cap,
    const CFDictionaryKeyCallBacks *kcb, const CFDictionaryValueCallBacks *vcb) {
    (void)a;
    MockCFDict *d = (MockCFDict *)raw_calloc(1, sizeof(MockCFDict));
    d->cap = cap > 0 ? cap : 16;
    d->keys = (const void **)raw_calloc((size_t)d->cap, sizeof(void *));
    d->vals = (const void **)raw_calloc((size_t)d->cap, sizeof(void *));
    if (kcb) d->kcb = *kcb;
    if (vcb) d->vcb = *vcb;
    return d;
}

static void CFRelease(const void *p) {
    if (!p) return;
    MockCFDict *d = (MockCFDict *)p;
    for (CFIndex i = 0; i < d->count; i++) {
        if (d->kcb.release) d->kcb.release(NULL, d->keys[i]);
        if (d->vcb.release) d->vcb.release(NULL, d->vals[i]);
    }
    raw_free(d->keys); raw_free(d->vals); raw_free(d);
}

static CFIndex CFDictionaryGetCount(CFMutableDictionaryRef d) { return d->count; }
static CFIndex cfdict_find(CFMutableDictionaryRef d, const void *key) {
    for (CFIndex i = 0; i < d->count; i++)
        if (d->kcb.equal ? d->kcb.equal(d->keys[i], key) : (d->keys[i] == key)) return i;
    return -1;
}
static const void *CFDictionaryGetValue(CFMutableDictionaryRef d, const void *key) {
    CFIndex idx = cfdict_find(d, key);
    return idx >= 0 ? d->vals[idx] : NULL;
}
static Boolean CFDictionaryGetValueIfPresent(CFMutableDictionaryRef d, const void *key, const void **val) {
    CFIndex idx = cfdict_find(d, key);
    if (idx < 0) return false;
    if (val) *val = d->vals[idx];
    return true;
}
static void CFDictionarySetValue(CFMutableDictionaryRef d, const void *key, const void *val) {
    CFIndex idx = cfdict_find(d, key);
    if (idx >= 0) {
        const void *oldVal = d->vals[idx];
        d->vals[idx] = d->vcb.retain ? d->vcb.retain(NULL, val) : val;
        if (d->vcb.release) d->vcb.release(NULL, oldVal);
        return;
    }
    if (d->count >= d->cap) {
        d->cap *= 2;
        d->keys = (const void **)realloc(d->keys, (size_t)d->cap * sizeof(void *));
        d->vals = (const void **)realloc(d->vals, (size_t)d->cap * sizeof(void *));
    }
    d->keys[d->count] = d->kcb.retain ? d->kcb.retain(NULL, key) : key;
    d->vals[d->count] = d->vcb.retain ? d->vcb.retain(NULL, val) : val;
    d->count++;
}
static void CFDictionaryRemoveValue(CFMutableDictionaryRef d, const void *key) {
    CFIndex idx = cfdict_find(d, key);
    if (idx < 0) return;
    const void *oldKey = d->keys[idx], *oldVal = d->vals[idx];
    d->count--;
    d->keys[idx] = d->keys[d->count];
    d->vals[idx] = d->vals[d->count];
    if (d->kcb.release) d->kcb.release(NULL, oldKey);
    if (d->vcb.release) d->vcb.release(NULL, oldVal);
}
static void CFDictionaryRemoveAllValues(CFMutableDictionaryRef d) {
    CFIndex n = d->count;
    const void **ks = (const void **)raw_malloc((n ? (size_t)n : 1) * sizeof(void *));
    const void **vs = (const void **)raw_malloc((n ? (size_t)n : 1) * sizeof(void *));
    if (n) { memcpy(ks, d->keys, (size_t)n * sizeof(void *)); memcpy(vs, d->vals, (size_t)n * sizeof(void *)); }
    d->count = 0;
    for (CFIndex i = 0; i < n; i++) {
        if (d->kcb.release) d->kcb.release(NULL, ks[i]);
        if (d->vcb.release) d->vcb.release(NULL, vs[i]);
    }
    raw_free(ks); raw_free(vs);
}
static void CFDictionaryGetKeysAndValues(CFMutableDictionaryRef d, const void **keys, const void **vals) {
    g_get_keys_values_calls++;
    for (CFIndex i = 0; i < d->count; i++) {
        if (keys) keys[i] = d->keys[i];
        if (vals) vals[i] = d->vals[i];
    }
}

static int g_bool_true_tag = 1, g_bool_false_tag = 0;
static const CFBooleanRef kCFBooleanTrue = &g_bool_true_tag;
static const CFBooleanRef kCFBooleanFalse = &g_bool_false_tag;
static Boolean CFBooleanGetValue(CFBooleanRef b) { return b == kCFBooleanTrue; }

static struct { void *obs; CFNotificationCallback cb; CFStringRef name; } g_cf_obs[64];
static int g_cf_obs_count = 0;
static CFNotificationCenterRef CFNotificationCenterGetLocalCenter(void) { return (CFNotificationCenterRef)1; }
static void CFNotificationCenterAddObserver(CFNotificationCenterRef c, const void *obs, CFNotificationCallback cb,
    CFStringRef name, const void *obj, CFNotificationSuspensionBehavior b) {
    (void)c; (void)obj; (void)b;
    if (g_cf_obs_count < 64) { g_cf_obs[g_cf_obs_count].obs = (void *)obs; g_cf_obs[g_cf_obs_count].cb = cb; g_cf_obs[g_cf_obs_count].name = name; g_cf_obs_count++; }
}
static void CFNotificationCenterRemoveObserver(CFNotificationCenterRef c, const void *obs, CFStringRef name, const void *obj) {
    (void)c; (void)obj;
    int i = 0;
    while (i < g_cf_obs_count) {
        if (g_cf_obs[i].obs == obs && (!name || [(id)g_cf_obs[i].name isEqual:(id)name])) g_cf_obs[i] = g_cf_obs[--g_cf_obs_count];
        else i++;
    }
}
static void CFNotificationCenterPostNotification(CFNotificationCenterRef c, CFStringRef name, const void *obj, CFDictionaryRef info, Boolean imm) {
    (void)c; (void)obj; (void)info; (void)imm;
    int n = g_cf_obs_count;
    void *obs[64]; CFNotificationCallback cbs[64]; CFStringRef ns[64];
    for (int i = 0; i < n; i++) { obs[i] = g_cf_obs[i].obs; cbs[i] = g_cf_obs[i].cb; ns[i] = g_cf_obs[i].name; }
    for (int i = 0; i < n; i++)
        if ([(id)ns[i] isEqual:(id)name]) cbs[i](c, obs[i], name, obj, info);
}

@implementation NSObject
+ (id)alloc { return [self allocWithZone:NULL]; }
+ (id)allocWithZone:(NSZone *)zone {
    (void)zone;
    NSObject *o = (NSObject *)class_createInstance(self, 0);
    o->_rc = 1; o->_tracked = 1;
    pthread_mutex_lock(&g_rt_lock); g_live_objs++; pthread_mutex_unlock(&g_rt_lock);
    return o;
}
+ (Class)class { return self; }
- (id)init { return self; }
- (id)retain { pthread_mutex_lock(&g_rt_lock); _rc++; pthread_mutex_unlock(&g_rt_lock); return self; }
- (oneway void)release {
    pthread_mutex_lock(&g_rt_lock); int left = --_rc; pthread_mutex_unlock(&g_rt_lock);
    if (left <= 0) [self dealloc];
}
- (id)autorelease { return self; }
- (void)dealloc {
    zero_weak_refs_for(self); clear_assoc_for(self);
    if (_tracked) { pthread_mutex_lock(&g_rt_lock); g_live_objs--; pthread_mutex_unlock(&g_rt_lock); }
    object_dispose(self);
}
- (id)copy { return [self retain]; }
- (BOOL)isEqual:(id)other { return self == other; }
- (BOOL)respondsToSelector:(SEL)sel { return class_respondsToSelector(object_getClass(self), sel); }
- (BOOL)conformsToProtocol:(Protocol *)proto { (void)proto; return NO; }
- (id)performSelector:(SEL)sel {
    id (*fn)(id, SEL) = (id (*)(id, SEL))class_getMethodImplementation(object_getClass(self), sel);
    return fn ? fn(self, sel) : nil;
}
@end
@implementation NSObject (MockUnrec)
- (void)doesNotRecognizeSelector:(SEL)cmd { (void)cmd; g_dead_messages++; }
@end
@implementation NSString
- (BOOL)isEqualToString:(NSString *)other { return [self isEqual:other]; }
- (const char *)UTF8String { return ""; }
@end
@implementation MockConstString
- (id)retain { return self; }
- (oneway void)release {}
- (id)autorelease { return self; }
- (id)copy { return [MockHeapString stringWithCString:c_string ? c_string : ""]; }
- (BOOL)isEqual:(id)other {
    if (self == other) return YES;
    if (!other) return NO;
    return strcmp(c_string ? c_string : "", [(NSString *)other UTF8String]) == 0;
}
- (BOOL)isEqualToString:(NSString *)other { return [self isEqual:other]; }
- (BOOL)conformsToProtocol:(Protocol *)proto { (void)proto; return NO; }
- (const char *)UTF8String { return c_string ? c_string : ""; }
@end
@implementation MockHeapString
+ (MockHeapString *)stringWithCString:(const char *)s {
    MockHeapString *h = [MockHeapString alloc];
    size_t n = strlen(s);
    h->_buf = (char *)raw_malloc(n + 1);
    memcpy(h->_buf, s, n + 1);
    g_live_copies++;
    return h;
}
- (void)dealloc { if (_buf) raw_free(_buf); g_live_copies--; [super dealloc]; }
- (id)copy { return [MockHeapString stringWithCString:_buf ? _buf : ""]; }
- (BOOL)isEqual:(id)other {
    if (self == other) return YES;
    if (!other) return NO;
    return strcmp(_buf ? _buf : "", [(NSString *)other UTF8String]) == 0;
}
- (const char *)UTF8String { return _buf ? _buf : ""; }
@end
@implementation NSMutableSet
- (id)init { self = [super init]; _cap = 8; _items = (id *)raw_calloc(_cap, sizeof(id)); return self; }
- (void)dealloc { [self removeAllObjects]; raw_free(_items); [super dealloc]; }
- (void)addObject:(id)obj {
    for (NSUInteger i = 0; i < _count; i++) if (_items[i] == obj) return;
    if (_count >= _cap) { _cap *= 2; _items = (id *)realloc(_items, _cap * sizeof(id)); }
    _items[_count++] = [obj retain];
}
- (void)removeObject:(id)obj {
    for (NSUInteger i = 0; i < _count; i++) if (_items[i] == obj) { [_items[i] release]; _items[i] = _items[--_count]; return; }
}
- (void)removeAllObjects { for (NSUInteger i = 0; i < _count; i++) [_items[i] release]; _count = 0; }
@end
@implementation NSMutableArray
- (id)initWithCapacity:(NSUInteger)cap { self = [super init]; _cap = cap ? cap : 8; _items = (id *)raw_calloc(_cap, sizeof(id)); return self; }
- (void)dealloc { for (NSUInteger i = 0; i < _count; i++) [_items[i] release]; raw_free(_items); [super dealloc]; }
- (void)addObject:(id)obj {
    if (_count >= _cap) { _cap *= 2; _items = (id *)realloc(_items, _cap * sizeof(id)); }
    _items[_count++] = [obj retain];
}
- (id)objectAtIndex:(NSUInteger)idx { return _items[idx]; }
- (NSUInteger)count { return _count; }
- (NSUInteger)countByEnumeratingWithState:(void *)sptr objects:(id *)stackbuf count:(NSUInteger)len {
    (void)stackbuf; (void)len;
    NSFastEnumerationState *st = (NSFastEnumerationState *)sptr;
    if (st->state != 0) return 0;
    st->state = 1; st->itemsPtr = _items; st->mutationsPtr = &st->extra[0];
    return _count;
}
@end
@implementation NSException
+ (void)raise:(id)name format:(id)fmt, ... { (void)name; (void)fmt; g_exception_raises++; }
@end
@implementation NSNotification
@end
static NSNotificationCenter *g_default_nc = nil;
static struct { id obs; SEL sel; NSString *name; } g_nc_obs[64];
static int g_nc_obs_count = 0;
@implementation NSNotificationCenter
+ (NSNotificationCenter *)defaultCenter {
    if (!g_default_nc) g_default_nc = [NSNotificationCenter alloc];
    return g_default_nc;
}
- (void)addObserver:(id)obs selector:(SEL)sel name:(NSString *)name object:(id)obj {
    (void)obj;
    if (g_nc_obs_count < 64) { g_nc_obs[g_nc_obs_count].obs = obs; g_nc_obs[g_nc_obs_count].sel = sel; g_nc_obs[g_nc_obs_count].name = name; g_nc_obs_count++; }
}
- (void)removeObserver:(id)obs name:(NSString *)name object:(id)obj {
    (void)obj;
    int i = 0;
    while (i < g_nc_obs_count) {
        if (g_nc_obs[i].obs == obs && (!name || [g_nc_obs[i].name isEqual:name])) g_nc_obs[i] = g_nc_obs[--g_nc_obs_count];
        else i++;
    }
}
- (void)postNotificationName:(NSString *)name object:(id)obj {
    (void)obj;
    int n = g_nc_obs_count;
    id obs[64]; SEL sels[64]; NSString *ns[64];
    for (int i = 0; i < n; i++) { obs[i] = g_nc_obs[i].obs; sels[i] = g_nc_obs[i].sel; ns[i] = g_nc_obs[i].name; }
    for (int i = 0; i < n; i++) {
        if ([ns[i] isEqual:name]) {
            void (*fn)(id, SEL, id) = (void (*)(id, SEL, id))class_getMethodImplementation(object_getClass(obs[i]), sels[i]);
            if (fn) fn(obs[i], sels[i], nil);
        }
    }
}
@end
