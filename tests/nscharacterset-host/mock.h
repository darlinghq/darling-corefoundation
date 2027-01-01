// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NSCHARACTERSET_HOST_MOCK_H
#define NSCHARACTERSET_HOST_MOCK_H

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
typedef uint16_t unichar;
typedef uint32_t UTF32Char;
typedef void *NSZone;
typedef const void *CFTypeRef;
typedef const void *CFAllocatorRef;
typedef const struct __CFString *CFStringRef;
typedef const struct __CFData *CFDataRef;
typedef const struct __CFCharacterSet *CFCharacterSetRef;
typedef struct __CFCharacterSet *CFMutableCharacterSetRef;
typedef NSInteger CFCharacterSetPredefinedSet;
typedef struct _NSRange { NSUInteger location; NSUInteger length; } NSRange;
typedef struct _CFRange { CFIndex location; CFIndex length; } CFRange;

static inline CFRange CFRangeMake(CFIndex loc, CFIndex len) { CFRange r = { loc, len }; return r; }

#define YES ((BOOL)1)
#define NO ((BOOL)0)
#define true ((Boolean)1)
#define false ((Boolean)0)
#define nil ((void *)0)
#define Nil ((Class)0)
#define kCFAllocatorDefault ((CFAllocatorRef)NULL)
#define CF_PRIVATE
#define CFSTR(s) ((CFStringRef)@(s))
#define NSRequestConcreteImplementation() do {} while (0)

enum {
    kCFCharacterSetControl = 1,
    kCFCharacterSetWhitespace,
    kCFCharacterSetWhitespaceAndNewline,
    kCFCharacterSetDecimalDigit,
    kCFCharacterSetLetter,
    kCFCharacterSetLowercaseLetter,
    kCFCharacterSetUppercaseLetter,
    kCFCharacterSetNonBase,
    kCFCharacterSetDecomposable,
    kCFCharacterSetAlphaNumeric,
    kCFCharacterSetPunctuation,
    kCFCharacterSetIllegal,
    kCFCharacterSetCapitalizedLetter,
    kCFCharacterSetSymbol,
    kCFCharacterSetNewline
};

enum {
    kCFCharacterSetKeyedCodingTypeBuiltin = 1,
    kCFCharacterSetKeyedCodingTypeBuiltinAndBitmap,
    kCFCharacterSetKeyedCodingTypeRange,
    kCFCharacterSetKeyedCodingTypeString
};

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
- (BOOL)isMemberOfClass:(Class)cls;
- (BOOL)respondsToSelector:(SEL)sel;
- (BOOL)isEqual:(id)other;
- (NSUInteger)hash;
@end

@interface NSString : NSObject {
@public
    char *_buf;
    NSUInteger _len;
}
- (id)initWithUTF8String:(const char *)s;
- (const char *)UTF8String;
- (NSUInteger)length;
- (BOOL)isEqual:(id)other;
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
- (NSUInteger)length;
- (BOOL)isEqual:(id)other;
- (BOOL)isEqualToString:(NSString *)other;
@end

@interface NSData : NSObject
+ (id)dataWithContentsOfMappedFile:(NSString *)path;
- (const void *)bytes;
- (NSUInteger)length;
@end

@interface NSCoder : NSObject
- (BOOL)allowsKeyedCoding;
- (id)decodeObject;
- (BOOL)containsValueForKey:(NSString *)key;
- (const uint8_t *)decodeBytesForKey:(NSString *)key returnedLength:(NSUInteger *)lengthp;
- (NSInteger)decodeIntegerForKey:(NSString *)key;
- (int64_t)decodeInt64ForKey:(NSString *)key;
- (BOOL)decodeBoolForKey:(NSString *)key;
- (id)decodeObjectOfClass:(Class)cls forKey:(NSString *)key;
- (id)error;
- (void)encodeObject:(id)obj;
- (void)encodeInteger:(NSInteger)v forKey:(NSString *)key;
- (void)encodeBool:(BOOL)v forKey:(NSString *)key;
- (void)encodeInt64:(int64_t)v forKey:(NSString *)key;
- (void)encodeBytes:(const uint8_t *)bytes length:(NSUInteger)len forKey:(NSString *)key;
- (void)encodeObject:(id)obj forKey:(NSString *)key;
@end

@interface __NSCFType : NSObject
@end

@interface NSCharacterSet : NSObject
@end

@interface NSMutableCharacterSet : NSCharacterSet
@end

static Class objc_lookUpClass(const char *name);
static CFTypeID CFCharacterSetGetTypeID(void);
static CFCharacterSetRef CFCharacterSetGetPredefined(CFCharacterSetPredefinedSet id);
static CFCharacterSetRef CFCharacterSetCreateWithCharactersInRange(CFAllocatorRef alloc, CFRange r);
static CFCharacterSetRef CFCharacterSetCreateWithCharactersInString(CFAllocatorRef alloc, CFStringRef s);
static CFCharacterSetRef CFCharacterSetCreateWithBitmapRepresentation(CFAllocatorRef alloc, CFDataRef d);
static CFCharacterSetRef CFCharacterSetCreateInvertedSet(CFAllocatorRef alloc, CFCharacterSetRef s);
static CFMutableCharacterSetRef CFCharacterSetCreateMutable(CFAllocatorRef alloc);
static CFCharacterSetRef CFCharacterSetCreateCopy(CFAllocatorRef alloc, CFCharacterSetRef s);
static CFMutableCharacterSetRef CFCharacterSetCreateMutableCopy(CFAllocatorRef alloc, CFCharacterSetRef s);
static CFDataRef CFCharacterSetCreateBitmapRepresentation(CFAllocatorRef alloc, CFCharacterSetRef s);
static Boolean CFCharacterSetHasMemberInPlane(CFCharacterSetRef s, uint8_t plane);
static Boolean CFCharacterSetIsSupersetOfSet(CFCharacterSetRef s, CFCharacterSetRef other);
static Boolean CFCharacterSetIsLongCharacterMember(CFCharacterSetRef s, UTF32Char c);
static Boolean CFCharacterSetIsCharacterMember(CFCharacterSetRef s, unichar c);
static void CFCharacterSetInvert(CFMutableCharacterSetRef s);
static void CFCharacterSetIntersect(CFMutableCharacterSetRef s, CFCharacterSetRef other);
static void CFCharacterSetUnion(CFMutableCharacterSetRef s, CFCharacterSetRef other);
static void CFCharacterSetRemoveCharactersInString(CFMutableCharacterSetRef s, CFStringRef str);
static void CFCharacterSetAddCharactersInString(CFMutableCharacterSetRef s, CFStringRef str);
static void CFCharacterSetRemoveCharactersInRange(CFMutableCharacterSetRef s, CFRange r);
static void CFCharacterSetAddCharactersInRange(CFMutableCharacterSetRef s, CFRange r);
static void CFCharacterSetFast(CFMutableCharacterSetRef s);
static void CFCharacterSetCompact(CFMutableCharacterSetRef s);
static Boolean __CFCharacterSetIsMutable(CFCharacterSetRef s);
static Boolean _CFCharacterSetIsInverted(CFCharacterSetRef s);
static NSInteger _CFCharacterSetGetKeyedCodingType(CFCharacterSetRef s);
static NSInteger _CFCharacterSetGetKeyedCodingBuiltinType(CFCharacterSetRef s);
static CFRange _CFCharacterSetGetKeyedCodingRange(CFCharacterSetRef s);
static CFStringRef _CFCharacterSetCreateKeyedCodingString(CFCharacterSetRef s);
static CFDataRef CFDataCreate(CFAllocatorRef alloc, const uint8_t *bytes, CFIndex len);
static NSUInteger CFGetRetainCount(CFTypeRef cf);
static Boolean _CFIsDeallocating(CFTypeRef cf);
static CFTypeRef _CFTryRetain(CFTypeRef cf);
static CFTypeRef CFRetain(CFTypeRef cf);
static void CFRelease(CFTypeRef cf);
static NSUInteger CFHash(CFTypeRef cf);
static Boolean CFEqual(CFTypeRef a, CFTypeRef b);

#endif
