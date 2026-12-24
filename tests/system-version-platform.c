#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>

extern CFStringRef CFCopySystemVersionString(void);
extern CFDictionaryRef _CFCopySystemVersionDictionary(void);
extern CFDictionaryRef _CFCopyServerVersionDictionary(void);

typedef CFDictionaryRef (*platform_dict_fn)(void);
typedef CFStringRef (*dict_value_fn)(CFStringRef key);

static int fails = 0;

static void expect_true(int ok, const char *msg) {
    if (!ok) {
        printf("FAIL: %s\n", msg);
        fails++;
    }
}

static int is_nonempty_str(CFTypeRef v) {
    return v != NULL && CFGetTypeID(v) == CFStringGetTypeID() && CFStringGetLength((CFStringRef)v) > 0;
}

static void check_dict_value_matches(dict_value_fn copyValue, CFDictionaryRef expectedDict,
                                     CFStringRef key, int required, const char *label) {
    CFTypeRef expected = CFDictionaryGetValue(expectedDict, key);
    if (!expected && !required) {
        CFStringRef got = copyValue(key);
        expect_true(got == NULL, label);
        if (got) CFRelease(got);
        return;
    }
    expect_true(is_nonempty_str(expected), label);
    CFStringRef got = copyValue(key);
    expect_true(got != NULL && expected != NULL && CFEqual(got, expected), label);
    if (got) CFRelease(got);
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);

    platform_dict_fn copyPlatform = (platform_dict_fn)dlsym(RTLD_DEFAULT, "_CFCopySystemVersionPlatformDictionary");
    dict_value_fn copyValue = (dict_value_fn)dlsym(RTLD_DEFAULT, "_CFCopySystemVersionDictionaryValue");
    if (!copyPlatform || !copyValue) {
        printf("MISSING: platform=%p value=%p\n", (void *)copyPlatform, (void *)copyValue);
        return 1;
    }

    CFDictionaryRef plat = copyPlatform();
    int platOk = (plat != NULL && CFGetTypeID(plat) == CFDictionaryGetTypeID());
    expect_true(plat != NULL, "_CFCopySystemVersionPlatformDictionary returned NULL");
    if (plat) {
        expect_true(platOk, "platform dict is not CFDictionary");
        if (platOk) {
            expect_true(is_nonempty_str(CFDictionaryGetValue(plat, CFSTR("ProductVersion"))),
                  "ProductVersion missing or empty");
            expect_true(is_nonempty_str(CFDictionaryGetValue(plat, CFSTR("ProductBuildVersion"))),
                  "ProductBuildVersion missing or empty");
            CFTypeRef platIos = CFDictionaryGetValue(plat, CFSTR("iOSSupportVersion"));
            if (platIos != NULL) {
                expect_true(is_nonempty_str(platIos), "iOSSupportVersion empty or not CFString");
            }
        }
        CFRelease(plat);
    }

    CFDictionaryRef valDict = _CFCopyServerVersionDictionary();
    if (!valDict) valDict = _CFCopySystemVersionDictionary();
    int valDictOk = (valDict != NULL && CFGetTypeID(valDict) == CFDictionaryGetTypeID());
    expect_true(valDict != NULL, "version dictionary returned NULL");
    if (valDict) {
        expect_true(valDictOk, "version dict is not CFDictionary");
        if (valDictOk) {
            check_dict_value_matches(copyValue, valDict, CFSTR("ProductVersion"), 1,
                                     "ProductVersion value missing or mismatch");
            check_dict_value_matches(copyValue, valDict, CFSTR("ProductBuildVersion"), 1,
                                     "ProductBuildVersion value missing or mismatch");
            check_dict_value_matches(copyValue, valDict, CFSTR("iOSSupportVersion"), 0,
                                     "iOSSupportVersion value mismatch");
        }
        CFRelease(valDict);
    }

    CFStringRef missing = copyValue(CFSTR("NonExistentKey_DarlingTest"));
    expect_true(missing == NULL, "non-existent key must return NULL");
    if (missing) CFRelease(missing);

    CFStringRef nullVal = copyValue(NULL);
    expect_true(nullVal == NULL, "NULL key must return NULL");
    if (nullVal) CFRelease(nullVal);

    CFStringRef full = CFCopySystemVersionString();
    CFStringRef fullVal = copyValue(CFSTR("FullVersionString"));
    expect_true(is_nonempty_str(full), "CFCopySystemVersionString missing or empty");
    expect_true(full != NULL && fullVal != NULL && CFEqual(full, fullVal),
          "CFCopySystemVersionString does not match FullVersionString value");
    if (fullVal) CFRelease(fullVal);
    if (full) CFRelease(full);

    if (fails == 0) {
        printf("PASS: 0 failure(s)\n");
        return 0;
    }
    printf("FAIL: %d failure(s)\n", fails);
    return 1;
}
