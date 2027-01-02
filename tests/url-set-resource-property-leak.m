// Guest test: CFURLSetResourcePropertyForKey releases the accepted value after caching it,
// handles NULL key/value without crashing, and does not overwrite a cached value on failure.
// CFLAGS: -fno-objc-arc -framework CoreFoundation -framework Foundation
#import <CoreFoundation/CoreFoundation.h>
#import <Foundation/Foundation.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures = 0;

static void check(const char *name, int cond)
{
    if (cond)
    {
        printf("PASS: %s\n", name);
    }
    else
    {
        printf("FAIL: %s\n", name);
        failures++;
    }
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    char root[] = "/tmp/darling-cfurl-leak-XXXXXX";
    if (!mkdtemp(root))
    {
        return 2;
    }

    char path[512];
    snprintf(path, sizeof(path), "%s/item.txt", root);
    int fd = open(path, O_CREAT | O_EXCL | O_WRONLY, 0600);
    if (fd < 0 || close(fd) != 0)
    {
        rmdir(root);
        return 2;
    }

    CFURLRef url = CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault, (const UInt8 *)path, (CFIndex)strlen(path), false);
    // Mutable CFString is always heap-allocated (never a tagged pointer on 64-bit platforms).
    CFMutableStringRef label = CFStringCreateMutableCopy(kCFAllocatorDefault, 0, CFSTR("cached-label-value"));
    CFIndex before = CFGetRetainCount(label);

    Boolean ok = CFURLSetResourcePropertyForKey(url, kCFURLLocalizedLabelKey, label, NULL);
    check("CFURLSetResourcePropertyForKey succeeds for localized label", ok);

    CFIndex cached = CFGetRetainCount(label);
    check("cached value retains once while in resource cache", cached == before + 1);

    // Repeating set on the same key must not accumulate leaked retains.
    for (int i = 0; i < 5; i++)
    {
        ok = CFURLSetResourcePropertyForKey(url, kCFURLLocalizedLabelKey, label, NULL);
        if (!ok)
        {
            break;
        }
    }
    check("repeated CFURLSetResourcePropertyForKey does not leak retains", ok && CFGetRetainCount(label) == before + 1);

    // NULL value or key must return false without crashing and preserve the cached value.
    Boolean nullVal = CFURLSetResourcePropertyForKey(url, kCFURLLocalizedLabelKey, NULL, NULL);
    check("NULL value returns false without crashing", !nullVal);
    Boolean nullKey = CFURLSetResourcePropertyForKey(url, NULL, label, NULL);
    check("NULL key returns false without crashing", !nullKey);

    // A failed set (wrong value type) must not clobber the cached value.
    int num = 42;
    CFNumberRef wrongType = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &num);
    Boolean bad = CFURLSetResourcePropertyForKey(url, kCFURLLocalizedLabelKey, wrongType, NULL);
    CFRelease(wrongType);
    check("failed CFURLSetResourcePropertyForKey returns false", !bad);

    CFTypeRef readBack = NULL;
    Boolean got = CFURLCopyResourcePropertyForKey(url, kCFURLLocalizedLabelKey, &readBack, NULL);
    check("failed sets preserve existing cached value", got && readBack != NULL && CFEqual(readBack, label));
    if (readBack != NULL)
    {
        CFRelease(readBack);
    }

    CFURLClearResourcePropertyCache(url);
    CFIndex afterClear = CFGetRetainCount(label);
    check("clearing resource cache returns retain count to baseline", afterClear == before);

    CFRelease(label);
    CFRelease(url);
    unlink(path);
    rmdir(root);

    printf("%s\n", failures == 0 ? "ALL PASSED" : "FAILED");
    return failures != 0;
}
