// A temporary resource value that is set after the key was read is served from the cache. Also passes on macOS 26.7.3.
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>

extern void CFURLSetTemporaryResourcePropertyForKey(CFURLRef url, CFStringRef key, CFTypeRef propertyValue);
extern Boolean _CFURLCopyResourcePropertyForKeyFromCache(CFURLRef url, CFStringRef key, void *value);
extern CFDictionaryRef _CFURLCopyResourcePropertiesForKeysFromCache(CFURLRef url, CFArrayRef keys);

static int failures;
static CFURLRef url;

// The value of key, NULL for none, through the normal read, the cache and the bulk cache read.
static void expect(const char *label, CFStringRef key, CFTypeRef expected)
{
    CFTypeRef read = NULL, cached = NULL, bulk;
    CFArrayRef keys = CFArrayCreate(NULL, (const void **)&key, 1, &kCFTypeArrayCallBacks);
    Boolean ok = CFURLCopyResourcePropertyForKey(url, key, &read, NULL) && _CFURLCopyResourcePropertyForKeyFromCache(url, key, &cached);
    CFDictionaryRef values = _CFURLCopyResourcePropertiesForKeysFromCache(url, keys);
    bulk = values ? CFDictionaryGetValue(values, key) : NULL;
#define SAME(value) (expected ? (value) != NULL && CFEqual(value, expected) : (value) == NULL)
    ok = ok && values && SAME(read) && SAME(cached) && SAME(bulk);
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    failures += !ok;
    if (read)
        CFRelease(read);
    if (cached)
        CFRelease(cached);
    if (values)
        CFRelease(values);
    CFRelease(keys);
}

int main(void)
{
    CFStringRef key = CFSTR("DarlingTestKey"), name = CFSTR("hosts");
    url = CFURLCreateWithFileSystemPath(NULL, CFSTR("/etc/hosts"), kCFURLPOSIXPathStyle, false);
    expect("a key without a value", key, NULL);
    CFURLSetTemporaryResourcePropertyForKey(url, key, CFSTR("temporary"));
    expect("a temporary value set after a read", key, CFSTR("temporary"));
    CFURLClearResourcePropertyCacheForKey(url, key);
    expect("the key cleared", key, NULL);
    expect("a value of the file", kCFURLNameKey, name);
    CFURLSetTemporaryResourcePropertyForKey(url, kCFURLNameKey, CFSTR("other"));
    expect("a temporary value does not replace it", kCFURLNameKey, name);
    CFRelease(url);
    puts(failures ? "FAILED" : "PASS: all");
    return failures != 0;
}
