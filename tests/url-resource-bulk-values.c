/* Copyright (C) 2026 Lubos Dolezel */
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <string.h>

static int setBackupExclusion(CFURLRef url, CFBooleanRef excluded)
{
    const void *key = kCFURLIsExcludedFromBackupKey;
    const void *value = excluded;
    CFDictionaryRef values = CFDictionaryCreate(NULL, &key, &value, 1,
                                                &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFErrorRef error = NULL;
    Boolean set = CFURLSetResourcePropertiesForKeys(url, values, &error);
    CFRelease(values);
    if (error != NULL)
        CFRelease(error);
    if (!set)
        return 0;
    CFTypeRef actual = NULL;
    Boolean read = CFURLCopyResourcePropertyForKey(url, kCFURLIsExcludedFromBackupKey, &actual, NULL);
    int matched = read && actual != NULL && CFEqual(actual, excluded);
    if (actual != NULL)
        CFRelease(actual);
    printf("backup_exclusion expected=%d matched=%d\n", CFBooleanGetValue(excluded), matched);
    return matched;
}

int main(int argc, char **argv)
{
    if (argc != 2)
        return 2;
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)argv[1], strlen(argv[1]), false);
    if (url == NULL)
        return 3;
    int result = setBackupExclusion(url, kCFBooleanTrue) && setBackupExclusion(url, kCFBooleanFalse);
    CFTypeRef optionalLabel = NULL;
    CFURLCopyResourcePropertyForKey(url, kCFURLLocalizedLabelKey, &optionalLabel, NULL);
    if (optionalLabel != NULL)
        CFRelease(optionalLabel);

    CFDictionaryRef empty = CFDictionaryCreate(NULL, NULL, NULL, 0,
                                               &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    printf("setting an empty dictionary after an optional property read\n");
    fflush(stdout);
    Boolean emptySet = CFURLSetResourcePropertiesForKeys(url, empty, NULL);
    CFRelease(empty);
    CFRelease(url);
    printf("empty dictionary accepted=%d\n", emptySet);
    return result && emptySet ? 0 : 4;
}
