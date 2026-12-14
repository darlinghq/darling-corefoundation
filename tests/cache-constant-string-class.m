// A constant string whose class object belongs to another image (a shared-cache library compiles its own
// __NSCFConstantString, a different object from CoreFoundation's with the same name) is still a CF constant string:
// CFGetTypeID must answer the string type and CFStringGetCString must read it without messaging it. The test makes a
// second class of that name with objc_duplicateClass (duplicate names are allowed) and a constant string laid out
// like the compiler emits it (isa, cfinfo 0x7c8, bytes, length; a pad word after cfinfo on 64-bit) with that class as isa. The Class objects themselves
// must not be taken for CF strings. MRC.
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

int main(void) {
    @autoreleasepool {
        static struct ConstantString other = CONSTANT_STRING_INIT;
        Class ours = objc_getClass("__NSCFConstantString");
        Class dup = objc_duplicateClass(ours, "__NSCFConstantString", 0);
        if (!dup || dup == ours || strcmp(class_getName(dup), "__NSCFConstantString") != 0) { printf("FAIL no second class of that name\n"); return 1; }
        other.isa = (void *)dup;
        int ok = 1;
        CFStringRef s = (CFStringRef)&other;
        CFTypeID id = CFGetTypeID(s);
        if (id != CFStringGetTypeID()) { ok = 0; printf("FAIL CFGetTypeID %lu, want %lu\n", (unsigned long)id, (unsigned long)CFStringGetTypeID()); }
        char buf[16] = {0};
        if (!CFStringGetCString(s, buf, sizeof buf, kCFStringEncodingUTF8) || strcmp(buf, "Domain") != 0) {
            ok = 0; printf("FAIL CFStringGetCString gave '%s'\n", buf);
        }
        if (CFStringGetLength(s) != 6) { ok = 0; printf("FAIL CFStringGetLength %ld\n", (long)CFStringGetLength(s)); }
        /* the class objects are not strings (their metaclass carries the same name) */
        if (CFGetTypeID((CFTypeRef)ours) == CFStringGetTypeID()) { ok = 0; printf("FAIL the class object is taken for a CF string\n"); }
        if (CFGetTypeID((CFTypeRef)dup) == CFStringGetTypeID()) { ok = 0; printf("FAIL the duplicate class object is taken for a CF string\n"); }
        printf("%s\n", ok ? "PASSED" : "FAILED");
        return !ok;
    }
}
