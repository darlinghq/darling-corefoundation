// SPDX-License-Identifier: GPL-3.0-or-later
#include "mock.h"

const CFStringRef kCFLocaleLanguageCode = (CFStringRef)@"kCFLocaleLanguageCodeKey";
const CFStringRef kCFLocaleScriptCode = (CFStringRef)@"kCFLocaleScriptCodeKey";
const CFArrayCallBacks kCFTypeArrayCallBacks = { 0 };
NSString * const NSInvalidArgumentException = @"NSInvalidArgumentException";

static void mock_die(const char *msg) { fprintf(stderr, "MOCK_ABORT: %s\n", msg); abort(); }

static id g_pool[1024];
static int g_pool_count = 0;
static int g_cf_live = 0;
static int g_fail_cfarray_create = 0;
static int g_coder_allows_keyed = 1;
static id g_coder_ident = nil;
static int g_raised = 0;
static int g_cfequal_calls = 0;
static int g_eq_depth = 0;
static int g_hash_depth = 0;
static int g_sub_deallocs = 0;
static Class g_nscf_locale_class = Nil;

static void mock_drain_pool(void) {
    while (g_pool_count > 0) [g_pool[--g_pool_count] release];
}
static BOOL str_eq_c(id a, id b) {
    if (a == b) return YES;
    if (!a || !b) return NO;
    return strcmp([a UTF8String], [b UTF8String]) == 0;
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
    for (Class c = isa; c; c = class_getSuperclass(c)) {
        if (c == cls) return YES;
    }
    return NO;
}
- (BOOL)isEqual:(id)other { return self == other; }
- (NSUInteger)hash { return (NSUInteger)(uintptr_t)self; }
- (BOOL)_isDeallocating { return NO; }
- (BOOL)_tryRetain { _rc++; return YES; }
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
- (BOOL)isEqual:(id)other { return other ? str_eq_c(self, other) : NO; }
- (BOOL)isEqualToString:(NSString *)other { return other ? str_eq_c(self, other) : NO; }
@end

@implementation MockConstString
- (Class)class { return isa; }
- (BOOL)isKindOfClass:(Class)cls { return cls == [NSString class] || cls == [MockConstString class] || cls == [NSObject class]; }
- (id)retain { return self; }
- (oneway void)release {}
- (id)autorelease { return self; }
- (const char *)UTF8String { return _bytes ? _bytes : ""; }
- (BOOL)isEqual:(id)other { return other ? str_eq_c((id)self, other) : NO; }
- (BOOL)isEqualToString:(NSString *)other { return other ? str_eq_c((id)self, other) : NO; }
@end

@implementation NSArray
+ (id)arrayWithObject:(id)obj {
    NSArray *a = [[[NSArray alloc] init] autorelease];
    a->_items[0] = [obj retain];
    a->_count = 1;
    return a;
}
- (void)dealloc {
    for (NSUInteger i = 0; i < _count; i++) [_items[i] release];
    [super dealloc];
}
- (NSUInteger)count { return _count; }
- (NSUInteger)countByEnumeratingWithState:(void *)state objects:(id *)buf count:(NSUInteger)len {
    (void)buf; (void)len;
    struct { unsigned long st; id *items; unsigned long *mut; unsigned long extra[5]; } *fs = state;
    if (fs->st != 0) return 0;
    fs->st = 1;
    fs->items = _items;
    fs->mut = &fs->extra[0];
    return _count;
}
@end

@implementation NSDictionary
@end

@implementation NSCoder
- (BOOL)allowsKeyedCoding { return g_coder_allows_keyed ? YES : NO; }
- (id)decodeObjectOfClass:(Class)cls forKey:(NSString *)key {
    (void)cls; (void)key;
    return g_coder_ident;
}
- (void)encodeObject:(id)obj forKey:(NSString *)key { (void)obj; (void)key; }
@end

@implementation NSException
+ (void)raise:(NSString *)name format:(NSString *)fmt, ... {
    (void)name; (void)fmt;
    g_raised++;
}
@end

static NSObject *g_locales[32];
static int g_locales_n = 0;
static int g_dummy_dict = 1;
static int g_dummy_str = 1;
static id g_dummy_lang = nil;

static void reg_locale(void *p) {
    if (g_locales_n >= 32) mock_die("locale reg overflow");
    g_locales[g_locales_n++] = (NSObject *)p;
}
static int is_locale(const void *p) {
    for (int i = 0; i < g_locales_n; i++) if (g_locales[i] == p) return 1;
    return 0;
}
static void unreg_locale(const void *p) {
    for (int i = 0; i < g_locales_n; i++) {
        if (g_locales[i] == p) { g_locales[i] = g_locales[--g_locales_n]; return; }
    }
}

static Class objc_lookUpClass(const char *name) {
    if (name && strcmp(name, "NSString") == 0) return [NSString class];
    return Nil;
}
static id ___CFAllocateObject(Class cls) {
    NSObject *o = (NSObject *)class_createInstance(cls, 0);
    if (o) o->_rc = 1;
    return o;
}
static CFTypeID CFGetTypeID(CFTypeRef cf) { (void)cf; return 10; }
static CFTypeID CFStringGetTypeID(void) { return 10; }
static CFTypeID CFLocaleGetTypeID(void) { return 20; }
static CFLocaleRef CFLocaleCreate(CFAllocatorRef alloc, CFStringRef ident) {
    (void)alloc;
    if (!ident) mock_die("CFLocaleCreate(NULL)");
    NSObject *o = (NSObject *)class_createInstance(g_nscf_locale_class, 0);
    o->_rc = 1;
    reg_locale(o);
    g_cf_live++;
    return (CFLocaleRef)o;
}
CFDictionaryRef __CFLocaleGetPrefsNoDispatch(CFLocaleRef loc) { (void)loc; return NULL; }
static CFLocaleRef CFLocaleCopyCurrent(void) { return CFLocaleCreate(kCFAllocatorDefault, (CFStringRef)@"en_US"); }
static CFLocaleRef CFLocaleGetSystem(void) { return NULL; }
static CFTypeRef CFLocaleGetValue(CFLocaleRef loc, CFStringRef key) { (void)loc; (void)key; return (CFTypeRef)@"en_US"; }
static CFStringRef CFLocaleCopyDisplayNameForPropertyValue(CFLocaleRef loc, CFStringRef key, CFStringRef val) { (void)loc; (void)key; (void)val; return NULL; }
static NSLocaleLanguageDirection CFLocaleGetLanguageLineDirection(CFStringRef code) { (void)code; return 0; }
static NSLocaleLanguageDirection CFLocaleGetLanguageCharacterDirection(CFStringRef code) { (void)code; return 0; }
static uint32_t CFLocaleGetWindowsLocaleCodeFromLocaleIdentifier(CFStringRef ident) { (void)ident; return 0; }
static CFStringRef CFLocaleCreateLocaleIdentifierFromWindowsLocaleCode(CFAllocatorRef alloc, uint32_t lcid) { (void)alloc; (void)lcid; return NULL; }
static CFStringRef CFLocaleCreateCanonicalLanguageIdentifierFromString(CFAllocatorRef alloc, CFStringRef s) { (void)alloc; (void)s; return NULL; }
static CFStringRef CFLocaleCreateCanonicalLocaleIdentifierFromString(CFAllocatorRef alloc, CFStringRef s) {
    (void)alloc; (void)s;
    g_cf_live++;
    return (CFStringRef)&g_dummy_str;
}
static CFStringRef CFLocaleCreateLocaleIdentifierFromComponents(CFAllocatorRef alloc, CFDictionaryRef dict) { (void)alloc; (void)dict; return NULL; }
static CFDictionaryRef CFLocaleCreateComponentsFromLocaleIdentifier(CFAllocatorRef alloc, CFStringRef s) {
    (void)alloc; (void)s;
    g_cf_live++;
    return (CFDictionaryRef)&g_dummy_dict;
}
static CFArrayRef CFLocaleCopyPreferredLanguages(void) { return NULL; }
static CFArrayRef CFLocaleCopyCommonISOCurrencyCodes(void) { return NULL; }
static CFArrayRef CFLocaleCopyISOCurrencyCodes(void) { return NULL; }
static CFArrayRef CFLocaleCopyISOCountryCodes(void) { return NULL; }
static CFArrayRef CFLocaleCopyISOLanguageCodes(void) { return NULL; }
static CFArrayRef CFLocaleCopyAvailableLocaleIdentifiers(void) { return NULL; }
static CFArrayRef CFBundleCopyLocalizationsForPreferences(CFArrayRef avail, CFArrayRef pref) { (void)avail; (void)pref; return NULL; }
static CFArrayRef CFArrayCreate(CFAllocatorRef alloc, const void **vals, CFIndex num, const CFArrayCallBacks *cb) {
    (void)alloc; (void)vals; (void)num; (void)cb;
    if (g_fail_cfarray_create) return NULL;
    g_cf_live++;
    return (CFArrayRef)&g_dummy_dict;
}
static CFIndex CFArrayGetCount(CFArrayRef arr) { (void)arr; return 0; }
static const void *CFArrayGetValueAtIndex(CFArrayRef arr, CFIndex idx) { (void)arr; (void)idx; return NULL; }
static const void *CFDictionaryGetValue(CFDictionaryRef dict, const void *key) {
    (void)dict;
    if (key == kCFLocaleLanguageCode) return g_dummy_lang;
    return NULL;
}
static CFIndex CFStringGetLength(CFStringRef s) { return s ? (CFIndex)strlen([(id)s UTF8String]) : 0; }
static CFRange CFStringFind(CFStringRef s, CFStringRef sub, CFOptionFlags opts) { (void)s; (void)sub; (void)opts; CFRange r = { kCFNotFound, 0 }; return r; }
static CFIndex CFStringCompare(CFStringRef a, CFStringRef b, CFOptionFlags opts) { (void)opts; return str_eq_c((id)a, (id)b) ? 0 : 1; }
static CFStringRef CFStringCreateWithFormat(CFAllocatorRef alloc, CFDictionaryRef opts, CFStringRef fmt, ...) { (void)alloc; (void)opts; (void)fmt; return NULL; }
static CFStringRef CFStringCreateCopy(CFAllocatorRef alloc, CFStringRef s) { (void)alloc; return s ? (CFStringRef)CFRetain(s) : NULL; }
static NSUInteger CFGetRetainCount(CFTypeRef cf) {
    if (!is_locale(cf)) mock_die("CFGetRetainCount non-locale");
    return (NSUInteger)((NSObject *)cf)->_rc;
}
static Boolean _CFIsDeallocating(CFTypeRef cf) {
    if (!is_locale(cf)) mock_die("_CFIsDeallocating non-locale");
    return false;
}
static CFTypeRef _CFTryRetain(CFTypeRef cf) {
    if (!is_locale(cf)) mock_die("_CFTryRetain non-locale");
    return CFRetain(cf);
}
static CFTypeRef CFRetain(CFTypeRef cf) {
    if (!cf) mock_die("CFRetain(NULL)");
    if (is_locale(cf)) { ((NSObject *)cf)->_rc++; return cf; }
    g_cf_live++;
    return cf;
}
static void CFRelease(CFTypeRef cf) {
    if (!cf) mock_die("CFRelease(NULL)");
    if (!is_locale(cf) && cf != &g_dummy_dict && cf != &g_dummy_str && cf != g_dummy_lang) {
        mock_die("CFRelease non-locale");
    }
    g_cf_live--;
    if (is_locale(cf)) {
        NSObject *o = (NSObject *)cf;
        if (--o->_rc <= 0) { unreg_locale(o); object_dispose(o); }
    }
}
static NSUInteger CFHash(CFTypeRef cf) {
    if (!cf) mock_die("CFHash(NULL)");
    if (!is_locale(cf)) {
        if (++g_hash_depth > 8) mock_die("CFHash recursion");
        NSUInteger h = [(id)cf hash];
        g_hash_depth--;
        return h;
    }
    return (NSUInteger)(uintptr_t)cf;
}
static Boolean CFEqual(CFTypeRef a, CFTypeRef b) {
    g_cfequal_calls++;
    if (!a || !b) mock_die("CFEqual(NULL)");
    if (a == b) return true;
    if (!is_locale(a)) {
        if (++g_eq_depth > 8) mock_die("CFEqual recursion");
        BOOL r = [(id)a isEqual:(id)b];
        g_eq_depth--;
        return r ? true : false;
    }
    if (!is_locale(b)) {
        if (++g_eq_depth > 8) mock_die("CFEqual recursion");
        BOOL r = [(id)b isEqual:(id)a];
        g_eq_depth--;
        return r ? true : false;
    }
    return false;
}

static int32_t uloc_getScript(const char *id, char *out, int32_t cap, UErrorCode *status) { mock_die("uloc_getScript"); return 0; }
static int32_t uloc_addLikelySubtags(const char *id, char *out, int32_t cap, UErrorCode *status) { mock_die("uloc_addLikelySubtags"); return 0; }
static Boolean CFStringGetCString(CFStringRef s, char *out, CFIndex cap, uint32_t encoding) { mock_die("CFStringGetCString"); return false; }
static CFStringRef CFStringCreateWithCString(CFAllocatorRef alloc, const char *s, uint32_t encoding) { mock_die("CFStringCreateWithCString"); return NULL; }
