// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef CFCHARACTERSET_HOST_MOCK_H
#define CFCHARACTERSET_HOST_MOCK_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

typedef unsigned char Boolean;
typedef uint8_t UInt8;
typedef uint16_t UInt16;
typedef uint16_t UniChar;
typedef uint32_t UInt32;
typedef uint32_t UTF32Char;
typedef long CFIndex;
typedef unsigned long CFHashCode;
typedef unsigned long CFTypeID;
typedef const void *CFTypeRef;
typedef const void *CFAllocatorRef;
typedef const struct __CFData *CFDataRef;
typedef const struct __CFCharacterSet *CFCharacterSetRef;
typedef struct __CFCharacterSet *CFMutableCharacterSetRef;
typedef CFIndex CFCharacterSetPredefinedSet;

#define true ((Boolean)1)
#define false ((Boolean)0)
#define CF_INFO_BITS 0
#define CF_INLINE static inline
#define CF_OBJC_FUNCDISPATCHV(...) do {} while (0)
#define MAX_ANNEX_PLANE (16)
#define BITSPERBYTE 8
#define __kCFBitmapSize (65536 / 8)
#define __kCFCompactBitmapNumPages (256)
#define __kCFCompactBitmapMaxPages (128)
#define __kCFCompactBitmapPageSize (__kCFBitmapSize / __kCFCompactBitmapNumPages)
#define kCFAllocatorDefault ((CFAllocatorRef)NULL)

typedef struct {
    int _rc;
    uint8_t _cfinfo[4];
} CFRuntimeBase;

typedef struct {
    CFCharacterSetRef *_nonBMPPlanes;
    unsigned int _validEntriesBitmap;
    unsigned char _numOfAllocEntries;
    unsigned char _isAnnexInverted;
    uint16_t _padding;
} CFCharSetAnnexStruct;

struct __CFCharacterSet {
    CFRuntimeBase _base;
    CFHashCode _hashValue;
    union {
        struct { CFIndex _type; } _builtin;
        struct { UInt32 _firstChar; CFIndex _length; } _range;
        struct { UniChar *_buffer; CFIndex _length; } _string;
        struct { uint8_t *_bits; } _bitmap;
        struct { uint8_t *_cBits; } _compactBitmap;
    } _variants;
    CFCharSetAnnexStruct *_annex;
};

enum {
    __kCFCharSetClassTypeMask = 0x0070,
    __kCFCharSetClassBuiltin = 0x0000,
    __kCFCharSetClassRange = 0x0010,
    __kCFCharSetClassString = 0x0020,
    __kCFCharSetClassBitmap = 0x0030,
    __kCFCharSetClassCompactBitmap = 0x0040,
    __kCFCharSetIsInvertedMask = 0x0008,
    __kCFCharSetIsInverted = 0x0008,
    __kCFCharSetHasHashValueMask = 0x0004,
    __kCFCharSetHasHashValue = 0x0004,
    __kCFCharSetIsMutableMask = 0x0001,
    __kCFCharSetIsMutable = 0x0001
};

CF_INLINE Boolean __CFCSetIsMutable(CFCharacterSetRef c) { return (c->_base._cfinfo[0] & __kCFCharSetIsMutableMask) == __kCFCharSetIsMutable; }
CF_INLINE Boolean __CFCSetIsBuiltin(CFCharacterSetRef c) { return (c->_base._cfinfo[0] & __kCFCharSetClassTypeMask) == __kCFCharSetClassBuiltin; }
CF_INLINE Boolean __CFCSetIsRange(CFCharacterSetRef c) { return (c->_base._cfinfo[0] & __kCFCharSetClassTypeMask) == __kCFCharSetClassRange; }
CF_INLINE Boolean __CFCSetIsBitmap(CFCharacterSetRef c) { return (c->_base._cfinfo[0] & __kCFCharSetClassTypeMask) == __kCFCharSetClassBitmap; }
CF_INLINE Boolean __CFCSetIsCompactBitmap(CFCharacterSetRef c) { return (c->_base._cfinfo[0] & __kCFCharSetClassTypeMask) == __kCFCharSetClassCompactBitmap; }
CF_INLINE Boolean __CFCSetIsInverted(CFCharacterSetRef c) { return (c->_base._cfinfo[0] & __kCFCharSetIsInvertedMask) == __kCFCharSetIsInverted; }
CF_INLINE Boolean __CFCSetHasHashValue(CFCharacterSetRef c) { return (c->_base._cfinfo[0] & __kCFCharSetHasHashValueMask) == __kCFCharSetHasHashValue; }
CF_INLINE UInt32 __CFCSetClassType(CFCharacterSetRef c) { return (c->_base._cfinfo[0] & __kCFCharSetClassTypeMask); }
CF_INLINE Boolean __CFCSetAnnexIsInverted(CFCharacterSetRef c) { return c->_annex ? c->_annex->_isAnnexInverted : false; }

CF_INLINE void __CFCSetPutIsMutable(CFMutableCharacterSetRef c, Boolean v) {
    if (v) c->_base._cfinfo[0] |= __kCFCharSetIsMutable; else c->_base._cfinfo[0] &= ~__kCFCharSetIsMutable;
}
CF_INLINE void __CFCSetPutHasHashValue(CFMutableCharacterSetRef c, Boolean v) {
    if (v) c->_base._cfinfo[0] |= __kCFCharSetHasHashValue; else c->_base._cfinfo[0] &= ~__kCFCharSetHasHashValue;
}
CF_INLINE void __CFCSetPutClassType(CFMutableCharacterSetRef c, UInt32 t) {
    c->_base._cfinfo[0] = (uint8_t)((c->_base._cfinfo[0] & ~__kCFCharSetClassTypeMask) | t);
}

CF_INLINE CFCharacterSetPredefinedSet __CFCSetBuiltinType(CFCharacterSetRef c) { return c->_variants._builtin._type; }
CF_INLINE UInt32 __CFCSetRangeFirstChar(CFCharacterSetRef c) { return c->_variants._range._firstChar; }
CF_INLINE CFIndex __CFCSetRangeLength(CFCharacterSetRef c) { return c->_variants._range._length; }
CF_INLINE UniChar *__CFCSetStringBuffer(CFCharacterSetRef c) { return c->_variants._string._buffer; }
CF_INLINE CFIndex __CFCSetStringLength(CFCharacterSetRef c) { return c->_variants._string._length; }
CF_INLINE uint8_t *__CFCSetBitmapBits(CFCharacterSetRef c) { return c->_variants._bitmap._bits; }
CF_INLINE uint8_t *__CFCSetCompactBitmapBits(CFCharacterSetRef c) { return c->_variants._compactBitmap._cBits; }
CF_INLINE void __CFCSetPutBitmapBits(CFMutableCharacterSetRef c, uint8_t *b) { c->_variants._bitmap._bits = b; }
CF_INLINE void __CFCSetPutCompactBitmapBits(CFMutableCharacterSetRef c, uint8_t *b) { c->_variants._compactBitmap._cBits = b; }

static int g_alloc_live = 0;
static int g_cf_live = 0;
static int g_fail_alloc_after = -1;
static int g_alloc_calls = 0;
static int g_fail_mutable_copy = 0;
static int g_fail_create_mutable = 0;

struct __CFData { const uint8_t *ptr; CFIndex len; };
static inline CFIndex CFDataGetLength(CFDataRef d) { return d->len; }
static inline const uint8_t *CFDataGetBytePtr(CFDataRef d) { return d->ptr; }
static inline CFAllocatorRef CFGetAllocator(CFTypeRef c) { (void)c; return NULL; }

static inline void *CFAllocatorAllocate(CFAllocatorRef a, CFIndex sz, unsigned long hint) {
    (void)a; (void)hint;
    if (g_fail_alloc_after >= 0 && g_alloc_calls >= g_fail_alloc_after) return NULL;
    g_alloc_calls++;
    void *p = malloc((size_t)sz);
    if (p) { memset(p, 0xAA, (size_t)sz); g_alloc_live++; }
    return p;
}
static inline void *CFAllocatorReallocate(CFAllocatorRef a, void *ptr, CFIndex sz, unsigned long hint) {
    (void)a; (void)hint;
    if (g_fail_alloc_after >= 0 && g_alloc_calls >= g_fail_alloc_after) return NULL;
    g_alloc_calls++;
    return realloc(ptr, (size_t)sz);
}
static inline void CFAllocatorDeallocate(CFAllocatorRef a, void *ptr) {
    (void)a;
    if (ptr) { g_alloc_live--; free(ptr); }
}

static inline CFTypeRef CFRetain(CFTypeRef c) { ((struct __CFCharacterSet *)c)->_base._rc++; return c; }
static void CFRelease(CFTypeRef c);
static inline Boolean __CFCSetIsEqualAnnex(CFCharacterSetRef a, CFCharacterSetRef b) { (void)a; (void)b; return true; }
static CFMutableCharacterSetRef __CFCSetGenericCreate(CFAllocatorRef a, UInt32 flags);
static CFMutableCharacterSetRef CFCharacterSetCreateMutable(CFAllocatorRef a);
static CFMutableCharacterSetRef CFCharacterSetCreateMutableCopy(CFAllocatorRef a, CFCharacterSetRef s);
static void CFCharacterSetInvert(CFMutableCharacterSetRef s);

#endif
