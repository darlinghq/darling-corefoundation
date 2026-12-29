// Exercises _CFIsCFObject fast and slow paths (raw isa, duplicate constant-string class
// slow-path returning 1, associated object on CF object, genuine tagged pointer,
// ObjC subclass dispatch returning 0) and concurrent CFRetain/CFRelease on inline CAS64/CAS32.
// Build against Foundation and run under Darling (MRC).
#import <Foundation/Foundation.h>
#import <objc/objc-internal.h>
#import <objc/runtime.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>

#define printf(...) fprintf(stderr, __VA_ARGS__)

@interface CustomTestString : NSString
@end

@implementation CustomTestString
- (NSUInteger)length { return 7; }
- (unichar)characterAtIndex:(NSUInteger)index { return (unichar)('A' + index); }
@end

#ifdef __LP64__
struct FakeConstantString { void *isa; uint32_t info; uint32_t pad; const char *bytes; long length; };
#define FAKE_CONST_STRING_INIT { NULL, 0x7c8, 0, "SlowCF", 6 }
#else
struct FakeConstantString { void *isa; uint32_t info; const char *bytes; long length; };
#define FAKE_CONST_STRING_INIT { NULL, 0x7c8, "SlowCF", 6 }
#endif

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

struct RetainArg {
    CFTypeRef obj;
    int iters;
};

static void *retain_worker(void *p) {
    struct RetainArg *arg = (struct RetainArg *)p;
    for (int i = 0; i < arg->iters; i++) {
        CFRetain(arg->obj);
        CFRelease(arg->obj);
    }
    return NULL;
}

int main(void) {
    @autoreleasepool {
        // 1. Raw-isa CF objects (fast path in _CFIsCFObject)
        CFStringRef cstr = CFSTR("hello");
        CHECK(CFGetTypeID(cstr) == CFStringGetTypeID());
        CHECK(CFStringGetLength(cstr) == 5);
        CFRetain(cstr);
        CFRelease(cstr);

        CFMutableStringRef mstr = CFStringCreateMutableCopy(kCFAllocatorDefault, 0, cstr);
        CHECK(CFGetTypeID(mstr) == CFStringGetTypeID());
        CHECK(CFStringGetLength(mstr) == 5);

        // 2a. Associated object on a CF object must keep it on the CF path
        static char assocKey;
        NSString *assocVal = @"attached";
        objc_setAssociatedObject((id)mstr, &assocKey, assocVal, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        CHECK(CFGetTypeID(mstr) == CFStringGetTypeID());
        CHECK(CFStringGetLength(mstr) == 5);
        CHECK(objc_getAssociatedObject((id)mstr, &assocKey) == assocVal);

        // 2b. Slow path returning 1: constant string whose class object is distinct from ours
        static struct FakeConstantString slowStr = FAKE_CONST_STRING_INIT;
        Class ours = objc_getClass("__NSCFConstantString");
        Class dup = objc_duplicateClass(ours, "__NSCFConstantString", 0);
        CHECK(dup != Nil && dup != ours);
        if (dup != Nil) {
            slowStr.isa = (void *)dup;
            CHECK((uintptr_t)slowStr.isa != (uintptr_t)ours);
            CHECK(CFGetTypeID((CFTypeRef)&slowStr) == CFStringGetTypeID());
            CHECK(CFStringGetLength((CFStringRef)&slowStr) == 6);
        }

        // 3. NSNumber toll-free bridge + genuine tagged pointer taking ObjC dispatch without dereferencing isa
        NSNumber *num = [NSNumber numberWithInt:42];
        int val = 0;
        CHECK(CFNumberGetValue((CFNumberRef)num, kCFNumberIntType, &val) && val == 42);
#ifdef OBJC_HAVE_TAGGED_POINTERS
        CHECK(_objc_taggedPointersEnabled());
        if (_objc_taggedPointersEnabled()) {
            Class prev = _objc_getClassForTag(OBJC_TAG_Last52BitPayload);
            CHECK(prev == Nil);
            if (prev == Nil) {
                _objc_registerTaggedPointerClass(OBJC_TAG_Last52BitPayload, [CustomTestString class]);
                id tagged = (id)_objc_makeTaggedPointer(OBJC_TAG_Last52BitPayload, 123);
                CHECK(_objc_isTaggedPointer(tagged));
                CHECK(CFStringGetLength((CFStringRef)tagged) == 7);
                CHECK(CFStringGetCharacterAtIndex((CFStringRef)tagged, 2) == 'C');
            }
        }
#endif

        // 4. Pure ObjC NSString subclass must take slow path returning 0 and dispatch to ObjC
        CustomTestString *custom = [[CustomTestString alloc] init];
        CHECK(CFStringGetLength((CFStringRef)custom) == 7);
        CHECK(CFStringGetCharacterAtIndex((CFStringRef)custom, 2) == 'C');
        [custom release];

        // 5. Concurrent CFRetain/CFRelease contention on inline CAS64/CAS32
        CFIndex rcBefore = CFGetRetainCount(mstr);
        pthread_t threads[4];
        int created[4] = { 0, 0, 0, 0 };
        struct RetainArg arg = { mstr, 50000 };
        for (int i = 0; i < 4; i++) {
            int rc = pthread_create(&threads[i], NULL, retain_worker, &arg);
            CHECK(rc == 0);
            if (rc == 0) created[i] = 1;
        }
        for (int i = 0; i < 4; i++) {
            if (created[i]) CHECK(pthread_join(threads[i], NULL) == 0);
        }
        CHECK(CFGetRetainCount(mstr) == rcBefore);

        CFRelease(mstr);
    }
    if (failures) {
        printf("FAIL: %d checks\n", failures);
        return 1;
    }
    printf("PASSED\n");
    return 0;
}
