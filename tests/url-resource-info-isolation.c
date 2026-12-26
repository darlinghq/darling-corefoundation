#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <string.h>

extern void *__CFURLResourceInfoPtr(CFURLRef url);
extern void __CFURLSetResourceInfoPtr(CFURLRef url, void *ptr);

static int g_failures = 0;

static void expect_true(int ok, const char *msg) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", msg);
        g_failures++;
    }
}

static void run_case(const char *path, int install_sentinel_first) {
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(
        kCFAllocatorDefault, (const UInt8 *)path, (CFIndex)strlen(path), true);
    expect_true(url != NULL, "CFURLCreateFromFileSystemRepresentation");
    if (!url) return;

    expect_true(__CFURLResourceInfoPtr(url) == NULL, "fresh url has NULL _resourceInfo");

    const UInt8 tag[4] = { 'C', 'S', 'I', '!' };
    CFDataRef sentinel = CFDataCreate(kCFAllocatorDefault, tag, sizeof(tag));
    expect_true(sentinel != NULL, "CFDataCreate sentinel");
    if (!sentinel) {
        CFRelease(url);
        return;
    }

    CFTypeRef val = NULL;
    CFErrorRef err = NULL;
    const void *key_arr[2] = { kCFURLNameKey, kCFURLIsDirectoryKey };
    CFArrayRef keys = CFArrayCreate(kCFAllocatorDefault, key_arr, 2, &kCFTypeArrayCallBacks);
    expect_true(keys != NULL, "CFArrayCreate keys");
    if (!keys) {
        CFRelease(sentinel);
        CFRelease(url);
        return;
    }

    if (!install_sentinel_first) {
        Boolean ok1 = CFURLCopyResourcePropertyForKey(url, kCFURLNameKey, &val, &err);
        expect_true(ok1 && val != NULL, "copy name before sentinel");
        if (val) { CFRelease(val); val = NULL; }
        if (err) { CFRelease(err); err = NULL; }

        CFDictionaryRef dict1 = CFURLCopyResourcePropertiesForKeys(url, keys, &err);
        expect_true(dict1 != NULL && CFDictionaryGetCount(dict1) >= 1, "copy props before sentinel");
        if (dict1) CFRelease(dict1);
        if (err) { CFRelease(err); err = NULL; }

        expect_true(__CFURLResourceInfoPtr(url) == NULL, "property reads leave _resourceInfo NULL");
    }

    CFIndex rc_before = CFGetRetainCount(sentinel);
    __CFURLSetResourceInfoPtr(url, (void *)sentinel);
    expect_true(__CFURLResourceInfoPtr(url) == sentinel, "sentinel installed in _resourceInfo");
    expect_true(CFGetRetainCount(sentinel) == rc_before + 1, "CFURL retained sentinel");

    Boolean ok2 = CFURLCopyResourcePropertyForKey(url, kCFURLIsDirectoryKey, &val, &err);
    expect_true(ok2 && val != NULL, "copy isDirectory with sentinel");
    if (val) { CFRelease(val); val = NULL; }
    if (err) { CFRelease(err); err = NULL; }

    CFDictionaryRef dict2 = CFURLCopyResourcePropertiesForKeys(url, keys, &err);
    expect_true(dict2 != NULL && CFDictionaryGetCount(dict2) >= 1, "copy props with sentinel");
    if (dict2) CFRelease(dict2);
    if (err) { CFRelease(err); err = NULL; }

    Boolean ok3 = CFURLSetResourcePropertyForKey(url, kCFURLIsExcludedFromBackupKey, kCFBooleanTrue, &err);
    expect_true(ok3, "set isExcludedFromBackup with sentinel");
    if (err) { CFRelease(err); err = NULL; }

    Boolean ok4 = CFURLCopyResourcePropertyForKey(url, kCFURLIsExcludedFromBackupKey, &val, &err);
    expect_true(ok4 && val != NULL && CFEqual(val, kCFBooleanTrue), "read back cached isExcludedFromBackup");
    if (val) { CFRelease(val); val = NULL; }
    if (err) { CFRelease(err); err = NULL; }

    const void *set_key = kCFURLIsExcludedFromBackupKey;
    const void *set_val = kCFBooleanFalse;
    CFDictionaryRef set_dict = CFDictionaryCreate(kCFAllocatorDefault, &set_key, &set_val, 1,
                                                  &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    expect_true(set_dict != NULL, "CFDictionaryCreate set_dict");
    if (set_dict) {
        Boolean ok5 = CFURLSetResourcePropertiesForKeys(url, set_dict, &err);
        expect_true(ok5, "setResourcePropertiesForKeys with sentinel");
        if (err) { CFRelease(err); err = NULL; }
        CFRelease(set_dict);

        Boolean ok6 = CFURLCopyResourcePropertyForKey(url, kCFURLIsExcludedFromBackupKey, &val, &err);
        expect_true(ok6 && val != NULL && CFEqual(val, kCFBooleanFalse), "read back updated isExcludedFromBackup");
        if (val) { CFRelease(val); val = NULL; }
        if (err) { CFRelease(err); err = NULL; }
    }

    expect_true(__CFURLResourceInfoPtr(url) == sentinel, "sentinel untouched after property ops");

    CFRelease(keys);
    CFRelease(url);

    expect_true(CFGetRetainCount(sentinel) == rc_before, "CFURL released sentinel on dealloc");
    CFRelease(sentinel);
}

int main(int argc, char **argv) {
    const char *path = (argc > 1 && argv[1][0] != '\0') ? argv[1] : "/tmp";

    expect_true(__CFURLResourceInfoPtr(NULL) == NULL, "NULL url returns NULL _resourceInfo");
    run_case(path, 0);
    run_case(path, 1);

    if (g_failures == 0) {
        printf("PASS: 0 failure(s)\n");
        return 0;
    }
    printf("FAIL: %d failure(s)\n", g_failures);
    return 1;
}
