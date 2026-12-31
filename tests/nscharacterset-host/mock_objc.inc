// SPDX-License-Identifier: GPL-3.0-or-later
#include "mock.h"

static void mock_die(const char *msg) { fprintf(stderr, "MOCK_ABORT: %s\n", msg); abort(); }

static id g_pool[1024];
static int g_pool_count = 0;
static int g_cf_live = 0;
static int g_mapped_file_nil = 1;
static int g_fail_cfdata_create = 0;
static int g_fail_predefined = 0;
static int g_fail_range_create = 0;
static int g_cfequal_calls = 0;
static int g_union_calls = 0;
static int g_intersect_calls = 0;
static int g_add_str_calls = 0;
static int g_rem_str_calls = 0;
static int g_superset_calls = 0;
static Boolean g_superset_ret = true;
static CFIndex g_last_str_len = -1;
static const char *g_coder_key = NULL;
static id g_coder_obj = nil;
static id g_coder_error = nil;
static int g_coder_inverted = 0;
static NSInteger g_coder_builtin_id = kCFCharacterSetDecimalDigit;
static int64_t g_coder_range = ((int64_t)'a' << 32) | 3;
static uint8_t g_bitmap_buf[8192];
static Class g_nscf_cset_class = Nil;

static void mock_drain_pool(void) {
    while (g_pool_count > 0) [g_pool[--g_pool_count] release];
}

@implementation NSObject
+ (id)alloc { return [self allocWithZone:NULL]; }
+ (id)allocWithZone:(NSZone *)zone {
    (void)zone;
    id o = class_createInstance(self, 0);
    if (o) ((NSObject *)o)->_rc = 1;
    return o;
}
+ (id)new { return [[self alloc] init]; }
+ (Class)class { return self; }
- (id)init { return self; }
- (id)retain { _rc++; return self; }
- (oneway void)release { if (--_rc <= 0) [self dealloc]; }
- (id)autorelease {
    if (g_pool_count >= 1024) mock_die("pool overflow");
    g_pool[g_pool_count++] = self;
    return self;
}
- (NSUInteger)retainCount { return (NSUInteger)_rc; }
- (void)dealloc { object_dispose(self); }
- (Class)class { return isa; }
- (BOOL)isKindOfClass:(Class)cls {
    for (Class c = isa; c; c = class_getSuperclass(c)) if (c == cls) return YES;
    return NO;
}
- (BOOL)isMemberOfClass:(Class)cls { return isa == cls; }
- (BOOL)respondsToSelector:(SEL)sel { (void)sel; return YES; }
- (BOOL)isEqual:(id)other { return self == other; }
- (NSUInteger)hash { return (NSUInteger)(uintptr_t)self; }
@end

@implementation NSString
- (id)initWithUTF8String:(const char *)s {
    self = [super init];
    if (self && s) {
        _len = strlen(s); _buf = (char *)malloc(_len + 1); memcpy(_buf, s, _len + 1);
    }
    return self;
}
- (void)dealloc { free(_buf); [super dealloc]; }
- (const char *)UTF8String { return _buf ? _buf : ""; }
- (NSUInteger)length { return _len; }
- (BOOL)isEqual:(id)other { return self == other; }
- (BOOL)isEqualToString:(NSString *)other { return (id)self == (id)other; }
@end

@implementation MockConstString
- (Class)class { return isa; }
- (BOOL)isKindOfClass:(Class)cls { return cls == [NSString class] || cls == [MockConstString class] || cls == [NSObject class]; }
- (id)retain { return self; }
- (oneway void)release {}
- (id)autorelease { return self; }
- (const char *)UTF8String { return _bytes ? _bytes : ""; }
- (NSUInteger)length { return _len; }
- (BOOL)isEqual:(id)other { return self == other; }
- (BOOL)isEqualToString:(NSString *)other { return (id)self == (id)other; }
@end

@implementation NSData
+ (id)dataWithContentsOfMappedFile:(NSString *)path {
    (void)path;
    return g_mapped_file_nil ? nil : [[[NSData alloc] init] autorelease];
}
- (const void *)bytes { return g_bitmap_buf; }
- (NSUInteger)length { return sizeof(g_bitmap_buf); }
@end

@implementation NSCoder
- (BOOL)allowsKeyedCoding { return YES; }
- (id)decodeObject { return nil; }
- (BOOL)containsValueForKey:(NSString *)key {
    return g_coder_key && strcmp([key UTF8String], g_coder_key) == 0;
}
- (const uint8_t *)decodeBytesForKey:(NSString *)key returnedLength:(NSUInteger *)lengthp {
    (void)key;
    if (lengthp) *lengthp = sizeof(g_bitmap_buf);
    return g_bitmap_buf;
}
- (NSInteger)decodeIntegerForKey:(NSString *)key { (void)key; return g_coder_builtin_id; }
- (int64_t)decodeInt64ForKey:(NSString *)key { (void)key; return g_coder_range; }
- (BOOL)decodeBoolForKey:(NSString *)key { (void)key; return g_coder_inverted ? YES : NO; }
- (id)decodeObjectOfClass:(Class)cls forKey:(NSString *)key { (void)cls; (void)key; return g_coder_obj; }
- (id)error { return g_coder_error; }
- (void)encodeObject:(id)obj { (void)obj; }
- (void)encodeInteger:(NSInteger)v forKey:(NSString *)key { (void)v; (void)key; }
- (void)encodeBool:(BOOL)v forKey:(NSString *)key { (void)v; (void)key; }
- (void)encodeInt64:(int64_t)v forKey:(NSString *)key { (void)v; (void)key; }
- (void)encodeBytes:(const uint8_t *)bytes length:(NSUInteger)len forKey:(NSString *)key { (void)bytes; (void)len; (void)key; }
- (void)encodeObject:(id)obj forKey:(NSString *)key { (void)obj; (void)key; }
@end

@implementation __NSCFType
@end

typedef struct MockCSet {
    Class isa;
    int rc;
    int is_mutable;
    int is_inverted;
} MockCSet;

static MockCSet *g_sets[32];
static int g_sets_n = 0;
static int g_dummy_data = 1;
static MockCSet g_predef = { 0, 1, 0, 0 };

static MockCSet *new_cset(int is_mutable, int is_inverted) {
    if (g_sets_n >= 32) mock_die("cset reg overflow");
    MockCSet *s = (MockCSet *)class_createInstance(g_nscf_cset_class, sizeof(MockCSet));
    s->rc = 1; s->is_mutable = is_mutable; s->is_inverted = is_inverted;
    g_sets[g_sets_n++] = s;
    g_cf_live++;
    return s;
}
static int is_cset(const void *p) {
    if (p == &g_predef) return 1;
    for (int i = 0; i < g_sets_n; i++) if (g_sets[i] == p) return 1;
    return 0;
}
static void unreg_cset(const void *p) {
    for (int i = 0; i < g_sets_n; i++) {
        if (g_sets[i] == p) { g_sets[i] = g_sets[--g_sets_n]; return; }
    }
}

static Class objc_lookUpClass(const char *name) {
    if (name && strcmp(name, "NSString") == 0) return [NSString class];
    if (name && strcmp(name, "NSData") == 0) return [NSData class];
    return Nil;
}
static CFTypeID CFCharacterSetGetTypeID(void) { return 55; }
static CFCharacterSetRef CFCharacterSetGetPredefined(CFCharacterSetPredefinedSet id) {
    (void)id;
    return g_fail_predefined ? NULL : (CFCharacterSetRef)&g_predef;
}
static CFCharacterSetRef CFCharacterSetCreateWithCharactersInRange(CFAllocatorRef alloc, CFRange r) {
    (void)alloc; (void)r;
    return g_fail_range_create ? NULL : (CFCharacterSetRef)new_cset(0, 0);
}
static CFCharacterSetRef CFCharacterSetCreateWithCharactersInString(CFAllocatorRef alloc, CFStringRef s) {
    (void)alloc;
    if (!s) mock_die("CFCharacterSetCreateWithCharactersInString(NULL)");
    g_last_str_len = (CFIndex)[(id)s length];
    return (CFCharacterSetRef)new_cset(0, 0);
}
static CFCharacterSetRef CFCharacterSetCreateWithBitmapRepresentation(CFAllocatorRef alloc, CFDataRef d) {
    (void)alloc; (void)d;
    return (CFCharacterSetRef)new_cset(0, 0);
}
static CFCharacterSetRef CFCharacterSetCreateInvertedSet(CFAllocatorRef alloc, CFCharacterSetRef s) {
    (void)alloc;
    if (!s) mock_die("CFCharacterSetCreateInvertedSet(NULL)");
    return (CFCharacterSetRef)new_cset(0, !((MockCSet *)s)->is_inverted);
}
static CFMutableCharacterSetRef CFCharacterSetCreateMutable(CFAllocatorRef alloc) {
    (void)alloc;
    return (CFMutableCharacterSetRef)new_cset(1, 0);
}
static CFCharacterSetRef CFCharacterSetCreateCopy(CFAllocatorRef alloc, CFCharacterSetRef s) {
    (void)alloc;
    return s ? (CFCharacterSetRef)new_cset(0, ((MockCSet *)s)->is_inverted) : NULL;
}
static CFMutableCharacterSetRef CFCharacterSetCreateMutableCopy(CFAllocatorRef alloc, CFCharacterSetRef s) {
    (void)alloc;
    return s ? (CFMutableCharacterSetRef)new_cset(1, ((MockCSet *)s)->is_inverted) : NULL;
}
static CFDataRef CFCharacterSetCreateBitmapRepresentation(CFAllocatorRef alloc, CFCharacterSetRef s) {
    (void)alloc; (void)s;
    return NULL;
}
static Boolean CFCharacterSetHasMemberInPlane(CFCharacterSetRef s, uint8_t p) { (void)s; (void)p; return false; }
static Boolean CFCharacterSetIsSupersetOfSet(CFCharacterSetRef s, CFCharacterSetRef other) {
    (void)s;
    if (!other) mock_die("CFCharacterSetIsSupersetOfSet(NULL)");
    g_superset_calls++;
    return g_superset_ret;
}
static Boolean CFCharacterSetIsLongCharacterMember(CFCharacterSetRef s, UTF32Char c) { (void)s; (void)c; return false; }
static Boolean CFCharacterSetIsCharacterMember(CFCharacterSetRef s, unichar c) { (void)s; (void)c; return false; }
static void CFCharacterSetInvert(CFMutableCharacterSetRef s) { if (s) ((MockCSet *)s)->is_inverted ^= 1; }
static void CFCharacterSetIntersect(CFMutableCharacterSetRef s, CFCharacterSetRef other) {
    (void)s;
    if (!other) mock_die("CFCharacterSetIntersect(NULL)");
    g_intersect_calls++;
}
static void CFCharacterSetUnion(CFMutableCharacterSetRef s, CFCharacterSetRef other) {
    (void)s;
    if (!other) mock_die("CFCharacterSetUnion(NULL)");
    g_union_calls++;
}
static void CFCharacterSetRemoveCharactersInString(CFMutableCharacterSetRef s, CFStringRef str) {
    (void)s;
    if (!str) mock_die("CFCharacterSetRemoveCharactersInString(NULL)");
    g_rem_str_calls++;
}
static void CFCharacterSetAddCharactersInString(CFMutableCharacterSetRef s, CFStringRef str) {
    (void)s;
    if (!str) mock_die("CFCharacterSetAddCharactersInString(NULL)");
    g_add_str_calls++;
}
static void CFCharacterSetRemoveCharactersInRange(CFMutableCharacterSetRef s, CFRange r) { (void)s; (void)r; }
static void CFCharacterSetAddCharactersInRange(CFMutableCharacterSetRef s, CFRange r) { (void)s; (void)r; }
static void CFCharacterSetFast(CFMutableCharacterSetRef s) { (void)s; }
static void CFCharacterSetCompact(CFMutableCharacterSetRef s) { (void)s; }
static Boolean __CFCharacterSetIsMutable(CFCharacterSetRef s) { return s ? ((MockCSet *)s)->is_mutable : 0; }
static Boolean _CFCharacterSetIsInverted(CFCharacterSetRef s) { return s ? ((MockCSet *)s)->is_inverted : 0; }
static NSInteger _CFCharacterSetGetKeyedCodingType(CFCharacterSetRef s) { (void)s; return kCFCharacterSetKeyedCodingTypeBuiltin; }
static NSInteger _CFCharacterSetGetKeyedCodingBuiltinType(CFCharacterSetRef s) { (void)s; return kCFCharacterSetDecimalDigit; }
static CFRange _CFCharacterSetGetKeyedCodingRange(CFCharacterSetRef s) { (void)s; return CFRangeMake(0, 0); }
static CFStringRef _CFCharacterSetCreateKeyedCodingString(CFCharacterSetRef s) { (void)s; return NULL; }
static CFDataRef CFDataCreate(CFAllocatorRef alloc, const uint8_t *b, CFIndex len) {
    (void)alloc; (void)b; (void)len;
    if (g_fail_cfdata_create) return NULL;
    g_cf_live++;
    return (CFDataRef)&g_dummy_data;
}
static NSUInteger CFGetRetainCount(CFTypeRef cf) { return is_cset(cf) ? (NSUInteger)((MockCSet *)cf)->rc : 1; }
static Boolean _CFIsDeallocating(CFTypeRef cf) { (void)cf; return false; }
static CFTypeRef _CFTryRetain(CFTypeRef cf) { return CFRetain(cf); }
static CFTypeRef CFRetain(CFTypeRef cf) {
    if (!cf) mock_die("CFRetain(NULL)");
    if (cf == &g_predef) { g_cf_live++; return cf; }
    if (is_cset(cf)) { ((MockCSet *)cf)->rc++; return cf; }
    g_cf_live++;
    return cf;
}
static void CFRelease(CFTypeRef cf) {
    if (!cf) mock_die("CFRelease(NULL)");
    if (cf == &g_predef || cf == &g_dummy_data) { g_cf_live--; return; }
    if (!is_cset(cf)) mock_die("CFRelease non-cset");
    MockCSet *s = (MockCSet *)cf;
    if (--s->rc <= 0) { unreg_cset(s); g_cf_live--; object_dispose((id)s); }
}
static NSUInteger CFHash(CFTypeRef cf) { return (NSUInteger)(uintptr_t)cf; }
static Boolean CFEqual(CFTypeRef a, CFTypeRef b) {
    g_cfequal_calls++;
    if (!a || !b) mock_die("CFEqual(NULL)");
    return a == b;
}
