// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NSLOCALE_HOST_MOCK_H
#define NSLOCALE_HOST_MOCK_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

typedef signed char BOOL;
typedef unsigned char Boolean;
typedef long NSInteger;
typedef unsigned long NSUInteger;
typedef long CFIndex;
typedef unsigned long CFTypeID;
typedef unsigned long CFOptionFlags;
typedef void *NSZone;
typedef const void *CFTypeRef;
typedef const void *CFAllocatorRef;
typedef const struct __CFString *CFStringRef;
typedef const struct __CFArray *CFArrayRef;
typedef const struct __CFDictionary *CFDictionaryRef;
typedef const struct __CFLocale *CFLocaleRef;
typedef NSUInteger NSLocaleLanguageDirection;
typedef struct _CFRange { CFIndex location; CFIndex length; } CFRange;
typedef struct { CFIndex version; } CFArrayCallBacks;

#define YES ((BOOL)1)
#define NO ((BOOL)0)
#define true ((Boolean)1)
#define false ((Boolean)0)
#define nil ((void *)0)
#define Nil ((Class)0)
#define kCFNotFound ((CFIndex)-1)
#define kCFAllocatorDefault ((CFAllocatorRef)NULL)
#define kCFCompareCaseInsensitive 1
#define kCFCompareEqualTo 0
#define CF_PRIVATE
#define CFSTR(s) ((CFStringRef)@(s))
#define NSRequestConcreteImplementation() do {} while (0)

#define SINGLETON_RR() \
_Pragma("clang diagnostic push") \
_Pragma("clang diagnostic ignored \"-Wobjc-missing-super-calls\"") \
- (void)dealloc {} \
_Pragma("clang diagnostic pop") \
- (NSUInteger)retainCount { return (NSUInteger)-1; } \
- (oneway void)release {} \
- (id)retain { return self; } \
- (id)autorelease { return self; }

#if DARLING_NO_LIBDISPATCH
typedef volatile int32_t __CFOnceToken;
#define CF_ONCE_BEGIN(tok) if (__atomic_compare_exchange_n(&(tok), &(int32_t){0}, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) {
#define CF_ONCE_END(tok) __atomic_store_n(&(tok), 2, __ATOMIC_RELEASE); } else { while (__atomic_load_n(&(tok), __ATOMIC_ACQUIRE) != 2) {} }
#else
typedef long __CFOnceToken;
static inline void mock_dispatch_once(long *tok, void (^blk)(void)) {
    if (!*tok) { *tok = 1; blk(); }
}
#define CF_ONCE_BEGIN(tok) mock_dispatch_once(&(tok), ^{
#define CF_ONCE_END(tok) })
#endif

extern id class_createInstance(Class cls, size_t extraBytes);
extern id object_dispose(id obj);
extern Class class_getSuperclass(Class cls);

@interface NSObject {
@public
    Class isa;
    int _rc;
}
+ (id)alloc;
+ (id)allocWithZone:(NSZone *)zone;
+ (id)new;
+ (Class)class;
- (id)init;
- (id)retain;
- (oneway void)release;
- (id)autorelease;
- (NSUInteger)retainCount;
- (void)dealloc;
- (Class)class;
- (BOOL)isKindOfClass:(Class)cls;
- (BOOL)isEqual:(id)other;
- (NSUInteger)hash;
- (BOOL)_isDeallocating;
- (BOOL)_tryRetain;
@end

@interface NSString : NSObject {
@public
    char *_buf;
    NSUInteger _len;
}
- (id)initWithUTF8String:(const char *)s;
- (const char *)UTF8String;
- (BOOL)isEqualToString:(NSString *)other;
@end

@interface MockConstString {
    Class isa;
    const char *_bytes;
    unsigned int _len;
}
- (Class)class;
- (BOOL)isKindOfClass:(Class)cls;
- (id)retain;
- (oneway void)release;
- (id)autorelease;
- (const char *)UTF8String;
- (BOOL)isEqual:(id)other;
- (BOOL)isEqualToString:(NSString *)other;
@end

@interface NSArray : NSObject {
@public
    id _items[8];
    NSUInteger _count;
}
+ (id)arrayWithObject:(id)obj;
- (NSUInteger)count;
- (NSUInteger)countByEnumeratingWithState:(void *)state objects:(id *)buf count:(NSUInteger)len;
@end

@interface NSDictionary : NSObject
@end

@interface NSCoder : NSObject
- (BOOL)allowsKeyedCoding;
- (id)decodeObjectOfClass:(Class)cls forKey:(NSString *)key;
- (void)encodeObject:(id)obj forKey:(NSString *)key;
@end

@interface NSException : NSObject
+ (void)raise:(NSString *)name format:(NSString *)fmt, ...;
@end

@interface NSLocale : NSObject
@end

extern const CFStringRef kCFLocaleLanguageCode;
extern const CFStringRef kCFLocaleScriptCode;
extern const CFArrayCallBacks kCFTypeArrayCallBacks;
extern NSString * const NSInvalidArgumentException;

static Class objc_lookUpClass(const char *name);
static id ___CFAllocateObject(Class cls);
static CFTypeID CFGetTypeID(CFTypeRef cf);
static CFTypeID CFStringGetTypeID(void);
static CFTypeID CFLocaleGetTypeID(void);
static CFLocaleRef CFLocaleCreate(CFAllocatorRef alloc, CFStringRef ident);
static CFLocaleRef CFLocaleCopyCurrent(void);
static CFLocaleRef CFLocaleGetSystem(void);
static CFTypeRef CFLocaleGetValue(CFLocaleRef loc, CFStringRef key);
static CFStringRef CFLocaleCopyDisplayNameForPropertyValue(CFLocaleRef loc, CFStringRef key, CFStringRef val);
static NSLocaleLanguageDirection CFLocaleGetLanguageLineDirection(CFStringRef code);
static NSLocaleLanguageDirection CFLocaleGetLanguageCharacterDirection(CFStringRef code);
static uint32_t CFLocaleGetWindowsLocaleCodeFromLocaleIdentifier(CFStringRef ident);
static CFStringRef CFLocaleCreateLocaleIdentifierFromWindowsLocaleCode(CFAllocatorRef alloc, uint32_t lcid);
static CFStringRef CFLocaleCreateCanonicalLanguageIdentifierFromString(CFAllocatorRef alloc, CFStringRef s);
static CFStringRef CFLocaleCreateCanonicalLocaleIdentifierFromString(CFAllocatorRef alloc, CFStringRef s);
static CFStringRef CFLocaleCreateLocaleIdentifierFromComponents(CFAllocatorRef alloc, CFDictionaryRef dict);
static CFDictionaryRef CFLocaleCreateComponentsFromLocaleIdentifier(CFAllocatorRef alloc, CFStringRef s);
static CFArrayRef CFLocaleCopyPreferredLanguages(void);
// +scriptCodeFromLanguage: is tested in the guest (tests/nslocale-script-code.m); these only let it compile here.
typedef int UErrorCode;
#define U_ZERO_ERROR 0
#define U_STRING_NOT_TERMINATED_WARNING (-124)
#define U_FAILURE(s) ((s) > U_ZERO_ERROR)
#define ULOC_FULLNAME_CAPACITY 157
#define ULOC_SCRIPT_CAPACITY 6
#define kCFStringEncodingASCII 0x0600
static int32_t uloc_getScript(const char *id, char *out, int32_t cap, UErrorCode *status);
static int32_t uloc_addLikelySubtags(const char *id, char *out, int32_t cap, UErrorCode *status);
static Boolean CFStringGetCString(CFStringRef s, char *out, CFIndex cap, uint32_t encoding);
static CFStringRef CFStringCreateWithCString(CFAllocatorRef alloc, const char *s, uint32_t encoding);
static CFArrayRef CFLocaleCopyCommonISOCurrencyCodes(void);
static CFArrayRef CFLocaleCopyISOCurrencyCodes(void);
static CFArrayRef CFLocaleCopyISOCountryCodes(void);
static CFArrayRef CFLocaleCopyISOLanguageCodes(void);
static CFArrayRef CFLocaleCopyAvailableLocaleIdentifiers(void);
static CFArrayRef CFBundleCopyLocalizationsForPreferences(CFArrayRef avail, CFArrayRef pref);
static CFArrayRef CFArrayCreate(CFAllocatorRef alloc, const void **vals, CFIndex num, const CFArrayCallBacks *cb);
static CFIndex CFArrayGetCount(CFArrayRef arr);
static const void *CFArrayGetValueAtIndex(CFArrayRef arr, CFIndex idx);
static const void *CFDictionaryGetValue(CFDictionaryRef dict, const void *key);
static CFIndex CFStringGetLength(CFStringRef s);
static CFRange CFStringFind(CFStringRef s, CFStringRef sub, CFOptionFlags opts);
static CFIndex CFStringCompare(CFStringRef a, CFStringRef b, CFOptionFlags opts);
static CFStringRef CFStringCreateWithFormat(CFAllocatorRef alloc, CFDictionaryRef opts, CFStringRef fmt, ...);
static CFStringRef CFStringCreateCopy(CFAllocatorRef alloc, CFStringRef s);
static NSUInteger CFGetRetainCount(CFTypeRef cf);
static Boolean _CFIsDeallocating(CFTypeRef cf);
static CFTypeRef _CFTryRetain(CFTypeRef cf);
static CFTypeRef CFRetain(CFTypeRef cf);
static void CFRelease(CFTypeRef cf);
static NSUInteger CFHash(CFTypeRef cf);
static Boolean CFEqual(CFTypeRef a, CFTypeRef b);

#endif
