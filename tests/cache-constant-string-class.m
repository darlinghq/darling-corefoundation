// A constant string whose class object belongs to another image (a shared-cache library compiles its own
// __NSCFConstantString, a different object from CoreFoundation's with the same name) is still a CF constant string:
// CFGetTypeID must answer the string type and CFStringGetCString must read it without messaging it. The test makes a
// second class of that name with objc_duplicateClass (duplicate names are allowed) and a constant string laid out
// like the compiler emits it (isa, cfinfo 0x7c8, bytes, length; a pad word after cfinfo on 64-bit) with that class as isa. The Class objects themselves
// must not be taken for CF strings. MRC.
// Mutations: going back to class_isMetaClass(cls) aborts only on a debug libobjc (ASSERT is compiled out under NDEBUG);
// dropping the second name clause is caught in any build.
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>
#define printf(...) fprintf(stderr, __VA_ARGS__)

#ifdef __LP64__
struct ConstantString { void *isa; uint32_t info; uint32_t pad; const char *bytes; long length; };
#define CONSTANT_STRING_INIT { NULL, 0x7c8, 0, "Domain", 6 }
#else
struct ConstantString { void *isa; uint32_t info; const char *bytes; long length; };  /* no padding word in the 32-bit layout */
#define CONSTANT_STRING_INIT { NULL, 0x7c8, "Domain", 6 }
#endif

#ifdef __LP64__
/* A hand-built unrealized class pair, laid out as a shared-cache class is before first use: the class's data bits point
 * straight at a class_ro_t whose flags lack the realized bit. Mirrors darling-objc4 runtime/objc-runtime-new.h
 * (struct objc_class: isa, superclass, 16-byte cache, bits; struct class_ro_t: flags, instanceStart, instanceSize,
 * reserved, ivarLayout, name, then five pointers; RO_META = 1<<0, RO_ROOT = 1<<1, RO_REALIZED = 1<<31). 64-bit only: the
 * 32-bit layouts differ and are not mirrored here. On a debug libobjc, class_isMetaClass on these asserts isRealized(). */
struct FakeRO { uint32_t flags, instanceStart, instanceSize, reserved; const void *ivarLayout; const char *name; const void *rest[5]; };
struct FakeClass { void *isa; void *superclass; void *cache[2]; uintptr_t bits; };
static struct FakeRO fakeClassRO = { 0, 8, 32, 0, NULL, "__NSCFConstantString", { NULL } };
static struct FakeRO fakeMetaRO = { 1 /* RO_META */, 40, 40, 0, NULL, "__NSCFConstantString", { NULL } };
static struct FakeClass fakeClass, fakeMeta;
#endif

int main(void) {
    @autoreleasepool {
        static struct ConstantString other = CONSTANT_STRING_INIT;
        Class ours = objc_getClass("__NSCFConstantString");
        Class dup = objc_duplicateClass(ours, "__NSCFConstantString", 0);
        if (!dup || dup == ours || strcmp(class_getName(dup), "__NSCFConstantString") != 0) { printf("FAIL no second class of that name\n"); return 1; }
        other.isa = (void *)dup;
        int ok = 1;
        CFStringRef s = (CFStringRef)&other;
        CFTypeID typeID = CFGetTypeID(s);
        if (typeID != CFStringGetTypeID()) { ok = 0; printf("FAIL CFGetTypeID %lu, want %lu\n", (unsigned long)typeID, (unsigned long)CFStringGetTypeID()); }
        char buf[16] = {0};
        if (!CFStringGetCString(s, buf, sizeof buf, kCFStringEncodingUTF8) || strcmp(buf, "Domain") != 0) {
            ok = 0; printf("FAIL CFStringGetCString gave '%s'\n", buf);
        }
        if (CFStringGetLength(s) != 6) { ok = 0; printf("FAIL CFStringGetLength %ld\n", (long)CFStringGetLength(s)); }
        /* the class objects are not strings (their metaclass carries the same name) */
        if (CFGetTypeID((CFTypeRef)ours) == CFStringGetTypeID()) { ok = 0; printf("FAIL the class object is taken for a CF string\n"); }
        if (CFGetTypeID((CFTypeRef)dup) == CFStringGetTypeID()) { ok = 0; printf("FAIL the duplicate class object is taken for a CF string\n"); }
        /* an object whose isa is a metaclass and whose flags say string (a Class object seen as a CF object) is not a string */
        static struct ConstantString meta = CONSTANT_STRING_INIT;
        meta.isa = (void *)object_getClass(dup);
        if (CFGetTypeID((CFTypeRef)&meta) == CFStringGetTypeID()) { ok = 0; printf("FAIL an object whose isa is a metaclass is taken for a CF string\n"); }
#ifdef __LP64__
        /* a constant string whose class is a real unrealized __NSCFConstantString (as in the shared cache) */
        static struct ConstantString unrealized = CONSTANT_STRING_INIT;
        Class nsobjectMeta = object_getClass((id)objc_getClass("NSObject"));
        fakeMeta.isa = (void *)nsobjectMeta;
        fakeMeta.superclass = (void *)nsobjectMeta;
        fakeMeta.bits = (uintptr_t)&fakeMetaRO;
        fakeClass.isa = &fakeMeta;
        fakeClass.superclass = (void *)objc_getClass("NSObject");
        fakeClass.bits = (uintptr_t)&fakeClassRO;
        unrealized.isa = &fakeClass;
        if (CFGetTypeID((CFTypeRef)&unrealized) != CFStringGetTypeID()) { ok = 0; printf("FAIL an unrealized-class constant string is not a CF string\n"); }
        if (CFStringGetLength((CFStringRef)&unrealized) != 6) { ok = 0; printf("FAIL unrealized-class string length\n"); }
#endif
        printf("%s\n", ok ? "PASSED" : "FAILED");
        return !ok;
    }
}
