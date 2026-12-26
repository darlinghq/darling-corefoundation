#ifndef CFBPLIST_HOST_MOCK_H
#define CFBPLIST_HOST_MOCK_H

#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <stdarg.h>
#include <assert.h>

typedef long CFIndex;
typedef unsigned long CFTypeID;
typedef unsigned long CFOptionFlags;
typedef unsigned long CFHashCode;
typedef unsigned char Boolean;
typedef unsigned char UInt8;
typedef uint16_t UniChar;
typedef uint32_t UInt32;
typedef int32_t SInt32;
typedef uint32_t CFSwappedFloat32;
typedef uint64_t CFSwappedFloat64;
typedef double CFAbsoluteTime;
typedef const void *CFTypeRef;
typedef const void *CFPropertyListRef;
typedef const void *CFAllocatorRef;
typedef const void *CFErrorRef;
typedef const void *CFWriteStreamRef;
typedef const void *CFUUIDRef;
typedef const void *CFURLRef;
typedef const struct __CFKeyedArchiverUID *CFKeyedArchiverUIDRef;
typedef struct MockObj *CFStringRef;
typedef struct MockObj *CFMutableStringRef;
typedef struct MockObj *CFDataRef;
typedef struct MockObj *CFMutableDataRef;
typedef struct MockObj *CFNumberRef;
typedef struct MockObj *CFDateRef;
typedef struct MockObj *CFBooleanRef;
typedef struct MockObj *CFNullRef;
typedef struct MockObj *CFArrayRef;
typedef struct MockObj *CFMutableArrayRef;
typedef struct MockObj *CFDictionaryRef;
typedef struct MockObj *CFMutableDictionaryRef;
typedef struct MockObj *CFSetRef;
typedef struct MockObj *CFMutableSetRef;
typedef long CFNumberType;
typedef unsigned long CFStringEncoding;
typedef struct { CFIndex location; CFIndex length; } CFRange;
typedef long CFComparisonResult;
typedef long dispatch_once_t;
typedef long __CFOnceToken;
#define CF_ONCE_BEGIN(tok) if (!(tok)) { (tok) = 1;
#define CF_ONCE_END(tok) }
#define _kCFRuntimeNotATypeID ((CFTypeID)0)

static inline CFRange CFRangeMake(CFIndex loc, CFIndex len) { CFRange r = { loc, len }; return r; }

#define CF_EXPORT extern
#define CF_PRIVATE
#define CF_INLINE static inline
#define CFAssert(c, d, m) ((void)0)
#define kCFUseCollectableAllocator 0
#define __kCFAllocatorGCScannedMemory 0
#define __CFAssignWithWriteBarrier(p, v) (*(p) = (v))
#define kCFAllocatorSystemDefault ((CFAllocatorRef)0)
#define kCFStringEncodingASCII 0x0600
#define kCFStringEncodingMacRoman 0
#define kCFCompareEqualTo 0
#define kCFNumberFloat32Type 12
#define kCFNumberFloat64Type 13
#define kCFNumberSInt64Type 4
#define kCFPropertyListImmutable 0
#define kCFPropertyListMutableContainers 1
#define kCFPropertyListMutableContainersAndLeaves 2
#define kCFPropertyListWriteStreamError 3851
#define STACK_BUFFER_DECL(T, N, C) T N[(C)]
#define __CFMin(A, B) ((A) < (B) ? (A) : (B))
#define CFSTR(s) mock_cfstr_lit(s)

enum {
    kCFBinaryPlistMarkerNull = 0x00,
    kCFBinaryPlistMarkerFalse = 0x08,
    kCFBinaryPlistMarkerTrue = 0x09,
    kCFBinaryPlistMarkerInt = 0x10,
    kCFBinaryPlistMarkerReal = 0x20,
    kCFBinaryPlistMarkerDate = 0x33,
    kCFBinaryPlistMarkerData = 0x40,
    kCFBinaryPlistMarkerASCIIString = 0x50,
    kCFBinaryPlistMarkerUnicode16String = 0x60,
    kCFBinaryPlistMarkerUID = 0x80,
    kCFBinaryPlistMarkerArray = 0xA0,
    kCFBinaryPlistMarkerSet = 0xC0,
    kCFBinaryPlistMarkerDict = 0xD0
};

typedef struct {
    uint8_t _unused[5];
    uint8_t _sortVersion;
    uint8_t _offsetIntSize;
    uint8_t _objectRefSize;
    uint64_t _numObjects;
    uint64_t _topObject;
    uint64_t _offsetTableOffset;
} CFBinaryPlistTrailer;

typedef struct { int unused; } CFRuntimeBase;
typedef struct {
    CFIndex version; const char *name;
    void *init, *copy, *finalize, *equal, *hash, *fmt, *desc;
} CFRuntimeClass;
typedef struct {
    CFIndex version;
    CFTypeRef (*retain)(CFAllocatorRef, CFTypeRef);
    void (*release)(CFAllocatorRef, CFTypeRef);
    void *copyDescription;
    Boolean (*equal)(CFTypeRef, CFTypeRef);
    CFHashCode (*hash)(CFTypeRef);
} CFDictionaryKeyCallBacks;
typedef struct {
    CFIndex version;
    CFTypeRef (*retain)(CFAllocatorRef, CFTypeRef);
    void (*release)(CFAllocatorRef, CFTypeRef);
    void *copyDescription;
    Boolean (*equal)(CFTypeRef, CFTypeRef);
} CFDictionaryValueCallBacks;
typedef struct {
    CFIndex version;
    CFTypeRef (*retain)(CFAllocatorRef, CFTypeRef);
    void (*release)(CFAllocatorRef, CFTypeRef);
    void *copyDescription;
    Boolean (*equal)(CFTypeRef, CFTypeRef);
    CFHashCode (*hash)(CFTypeRef);
} CFSetCallBacks;
typedef struct {
    CFIndex version;
    CFTypeRef (*retain)(CFAllocatorRef, CFTypeRef);
    void (*release)(CFAllocatorRef, CFTypeRef);
    void *copyDescription;
    Boolean (*equal)(CFTypeRef, CFTypeRef);
} CFArrayCallBacks;

enum {
    TY_STR = 1, TY_DATA, TY_NUM, TY_DATE, TY_BOOL, TY_NULL,
    TY_DICT, TY_ARRAY, TY_SET, TY_UUID, TY_URL, TY_UID, TY_ERR
};

typedef struct MockSlot {
    const void *key;
    const void *val;
    uint8_t state; /* 0 empty, 1 used, 2 tombstone */
} MockSlot;

struct MockObj {
    CFRuntimeBase base;
    CFTypeID type;
    long rc;
    bool is_mutable;
    bool retain_keys;
    bool retain_vals;
    /* string / data */
    uint8_t *bytes;
    UniChar *uchars;
    CFIndex len;
    CFIndex cap;
    bool is_utf16;
    /* number / date / bool / uid */
    CFNumberType num_type;
    uint64_t u64;
    double f64;
    float f32;
    /* array */
    const void **items;
    /* dict / set hash table */
    MockSlot *slots;
    size_t nslots;
    size_t used;
    size_t tomb;
};

/* Global counters for tests & bench */
extern long g_malloc_calls, g_calloc_calls, g_alloc_live;
extern long g_cfalloc_calls, g_cfalloc_live;
extern long g_cf_live, g_dict_creates, g_set_creates, g_array_creates;
extern long g_hash_probes, g_rehashes, g_array_grows, g_ht_allocs;
extern long g_oom_malloc_at, g_oom_calloc_at, g_oom_cfalloc_at;
extern long g_oom_array_at, g_oom_dict_at, g_oom_set_at;
extern long g_malloc_seq, g_calloc_seq, g_cfalloc_seq;
extern long g_array_seq, g_dict_seq, g_set_seq;
extern long g_uid_type_id;
extern CFBooleanRef kCFBooleanTrue, kCFBooleanFalse;
extern CFNullRef kCFNull;
extern const CFDictionaryKeyCallBacks kCFTypeDictionaryKeyCallBacks;
extern const CFDictionaryValueCallBacks kCFTypeDictionaryValueCallBacks;
extern const CFSetCallBacks kCFTypeSetCallBacks;
extern const CFArrayCallBacks kCFTypeArrayCallBacks;

void *mock_malloc(size_t n);
void *mock_calloc(size_t c, size_t n);
void mock_free(void *p);
void *mock_realloc(void *p, size_t n);
void *CFAllocatorAllocate(CFAllocatorRef a, CFIndex n, CFOptionFlags h);
void CFAllocatorDeallocate(CFAllocatorRef a, void *p);
void mock_reset_stats(void);
void mock_reset_oom(void);
struct MockObj *mock_obj_new(CFTypeID ty, bool mut);
uint64_t mock_hash_bytes(const void *p, size_t n);

CFTypeRef CFRetain(CFTypeRef cf);
void CFRelease(CFTypeRef cf);
CFTypeID CFGetTypeID(CFTypeRef cf);
CFAllocatorRef CFGetAllocator(CFTypeRef cf);
CFTypeRef __CFTypeCollectionRetain(CFAllocatorRef a, CFTypeRef cf);
void __CFTypeCollectionRelease(CFAllocatorRef a, CFTypeRef cf);
Boolean CFEqual(CFTypeRef a, CFTypeRef b);
CFHashCode CFHash(CFTypeRef cf);
void dispatch_once(dispatch_once_t *pred, void (^block)(void));

CFTypeID CFStringGetTypeID(void);
CFTypeID CFDataGetTypeID(void);
CFTypeID CFNumberGetTypeID(void);
CFTypeID CFBooleanGetTypeID(void);
CFTypeID CFDateGetTypeID(void);
CFTypeID CFDictionaryGetTypeID(void);
CFTypeID CFArrayGetTypeID(void);
CFTypeID CFSetGetTypeID(void);
CFTypeID CFNullGetTypeID(void);
CFTypeID CFUUIDGetTypeID(void);
CFTypeID CFURLGetTypeID(void);
CFTypeID _CFRuntimeRegisterClass(const CFRuntimeClass *cls);
void *_CFRuntimeCreateInstance(CFAllocatorRef a, CFTypeID tid, CFIndex extra, void *cat);

CFStringRef mock_cfstr_lit(const char *s);
CFIndex CFStringGetLength(CFStringRef s);
CFIndex CFStringGetBytes(CFStringRef s, CFRange r, CFStringEncoding enc, UInt8 loss, Boolean ext, UInt8 *buf, CFIndex max, CFIndex *used);
void CFStringGetCharacters(CFStringRef s, CFRange r, UniChar *buf);
CFStringRef CFStringCreateWithBytes(CFAllocatorRef a, const UInt8 *b, CFIndex n, CFStringEncoding e, Boolean ext);
CFStringRef CFStringCreateWithCharacters(CFAllocatorRef a, const UniChar *u, CFIndex n);
CFMutableStringRef CFStringCreateMutableCopy(CFAllocatorRef a, CFIndex max, CFStringRef s);
const char *CFStringGetCStringPtr(CFStringRef s, CFStringEncoding e);
Boolean CFStringGetCString(CFStringRef s, char *buf, CFIndex sz, CFStringEncoding e);
CFComparisonResult CFStringCompare(CFStringRef a, CFStringRef b, CFOptionFlags o);
SInt32 CFStringGetIntValue(CFStringRef s);
CFStringRef CFStringCreateWithFormat(CFAllocatorRef a, CFDictionaryRef o, CFStringRef fmt, ...);

CFDataRef CFDataCreate(CFAllocatorRef a, const UInt8 *b, CFIndex n);
CFMutableDataRef CFDataCreateMutable(CFAllocatorRef a, CFIndex cap);
void CFDataAppendBytes(CFMutableDataRef d, const UInt8 *b, CFIndex n);
const UInt8 *CFDataGetBytePtr(CFDataRef d);
CFIndex CFDataGetLength(CFDataRef d);

CFNumberRef CFNumberCreate(CFAllocatorRef a, CFNumberType t, const void *v);
Boolean CFNumberIsFloatType(CFNumberRef n);
CFIndex CFNumberGetByteSize(CFNumberRef n);
Boolean CFNumberGetValue(CFNumberRef n, CFNumberType t, void *v);
CFNumberType _CFNumberGetType2(CFNumberRef n);

CFDateRef CFDateCreate(CFAllocatorRef a, CFAbsoluteTime t);
CFAbsoluteTime CFDateGetAbsoluteTime(CFDateRef d);
Boolean CFBooleanGetValue(CFBooleanRef b);

CFMutableArrayRef CFArrayCreateMutable(CFAllocatorRef a, CFIndex cap, const CFArrayCallBacks *cb);
CFArrayRef CFArrayCreate(CFAllocatorRef a, const void **vals, CFIndex n, const CFArrayCallBacks *cb);
CFArrayRef __CFArrayCreateTransfer(CFAllocatorRef a, const void **vals, CFIndex n);
CFArrayRef CFArrayCreateCopy(CFAllocatorRef a, CFArrayRef src);
CFIndex CFArrayGetCount(CFArrayRef arr);
const void *CFArrayGetValueAtIndex(CFArrayRef arr, CFIndex idx);
void CFArrayGetValues(CFArrayRef arr, CFRange r, const void **vals);
void CFArrayAppendValue(CFMutableArrayRef arr, const void *v);
void CFArrayReplaceValues(CFMutableArrayRef arr, CFRange r, const void **vals, CFIndex n);
void _CFArraySetCapacity(CFMutableArrayRef arr, CFIndex cap);

CFMutableDictionaryRef CFDictionaryCreateMutable(CFAllocatorRef a, CFIndex cap, const CFDictionaryKeyCallBacks *kcb, const CFDictionaryValueCallBacks *vcb);
CFDictionaryRef CFDictionaryCreate(CFAllocatorRef a, const void **keys, const void **vals, CFIndex n, const CFDictionaryKeyCallBacks *kcb, const CFDictionaryValueCallBacks *vcb);
CFDictionaryRef __CFDictionaryCreateTransfer(CFAllocatorRef a, const void **keys, const void **vals, CFIndex n);
CFDictionaryRef CFDictionaryCreateCopy(CFAllocatorRef a, CFDictionaryRef src);
CFIndex CFDictionaryGetCount(CFDictionaryRef d);
const void *CFDictionaryGetValue(CFDictionaryRef d, const void *k);
void CFDictionaryGetKeysAndValues(CFDictionaryRef d, const void **ks, const void **vs);
void CFDictionaryAddValue(CFMutableDictionaryRef d, const void *k, const void *v);
void CFDictionarySetValue(CFMutableDictionaryRef d, const void *k, const void *v);
void _CFDictionarySetCapacity(CFMutableDictionaryRef d, CFIndex cap);

CFMutableSetRef CFSetCreateMutable(CFAllocatorRef a, CFIndex cap, const CFSetCallBacks *cb);
CFSetRef CFSetCreate(CFAllocatorRef a, const void **vals, CFIndex n, const CFSetCallBacks *cb);
CFSetRef __CFSetCreateTransfer(CFAllocatorRef a, const void **vals, CFIndex n);
CFIndex CFSetGetCount(CFSetRef s);
Boolean CFSetContainsValue(CFSetRef s, const void *v);
const void *CFSetGetValue(CFSetRef s, const void *v);
void CFSetGetValues(CFSetRef s, const void **vs);
void CFSetAddValue(CFMutableSetRef s, const void *v);
void CFSetRemoveValue(CFMutableSetRef s, const void *v);
void _CFSetSetCapacity(CFMutableSetRef s, CFIndex cap);

CFIndex CFWriteStreamWrite(CFWriteStreamRef s, const UInt8 *b, CFIndex n);
CFErrorRef CFWriteStreamCopyError(CFWriteStreamRef s);
CFErrorRef __CFPropertyListCreateError(CFIndex code, CFStringRef desc, ...);
void __CFPropertyListCreateSplitKeypaths(CFAllocatorRef a, CFSetRef cur, CFSetRef *t, CFSetRef *n);

static inline uint16_t CFSwapInt16BigToHost(uint16_t v) { return __builtin_bswap16(v); }
static inline uint32_t CFSwapInt32BigToHost(uint32_t v) { return __builtin_bswap32(v); }
static inline uint64_t CFSwapInt64BigToHost(uint64_t v) { return __builtin_bswap64(v); }
static inline uint16_t CFSwapInt16HostToBig(uint16_t v) { return __builtin_bswap16(v); }
static inline uint32_t CFSwapInt32HostToBig(uint32_t v) { return __builtin_bswap32(v); }
static inline uint64_t CFSwapInt64HostToBig(uint64_t v) { return __builtin_bswap64(v); }
static inline CFSwappedFloat32 CFConvertFloat32HostToSwapped(float v) {
    uint32_t u; memcpy(&u, &v, 4); return __builtin_bswap32(u);
}
static inline float CFConvertFloat32SwappedToHost(CFSwappedFloat32 v) {
    uint32_t u = __builtin_bswap32(v); float f; memcpy(&f, &u, 4); return f;
}
static inline CFSwappedFloat64 CFConvertFloat64HostToSwapped(double v) {
    uint64_t u; memcpy(&u, &v, 8); return __builtin_bswap64(u);
}
static inline double CFConvertFloat64SwappedToHost(CFSwappedFloat64 v) {
    uint64_t u = __builtin_bswap64(v); double d; memcpy(&d, &u, 8); return d;
}

#ifdef CFBPLIST_MOCK_REDIRECT_ALLOC
#define malloc(n) mock_malloc(n)
#define calloc(c, n) mock_calloc((c), (n))
#define free(p) mock_free(p)
#endif

#endif
