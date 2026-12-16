// Guest test: the CFURL resource-cache calls, CFFileSecurityGetTypeID and CFStringTokenizerGetCurrentSubTokens that macOS exports from CoreFoundation.
// Without them a library compiled for macOS binds to the cached CoreFoundation's own definition, which works on a cache
// of its own and never sees the values Darling's CFURL cached (see tests/cfurl-resource-cache-calls.md).
#import <Foundation/Foundation.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

extern Boolean _CFURLCopyResourcePropertyForKeyFromCache(CFURLRef url, CFStringRef key, void *value);
extern CFDictionaryRef _CFURLCopyResourcePropertiesForKeysFromCache(CFURLRef url, CFArrayRef keys);
extern Boolean _CFURLCacheResourcePropertyForKey(CFURLRef url, CFStringRef key, CFErrorRef *error);
extern Boolean _CFURLCacheResourcePropertiesForKeys(CFURLRef url, CFArrayRef keys, CFErrorRef *error);

static int failures;
static void expect(const char *label, BOOL ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    failures += !ok;
}

int main(void)
{
    @autoreleasepool {
        char temp[] = "/tmp/darling-cfurlcache-XXXXXX";
        char *root = mkdtemp(temp);
        if (!root)
            return 2;
        NSString *file = [[NSString stringWithUTF8String:root] stringByAppendingPathComponent:@"item.txt"];
        [@"x" writeToFile:file atomically:NO encoding:NSUTF8StringEncoding error:NULL];
        CFURLRef url = CFURLCreateWithFileSystemPath(NULL, (__bridge CFStringRef)file, kCFURLPOSIXPathStyle, false);

        CFTypeRef value = NULL;
        expect("nothing is cached before the first read", !_CFURLCopyResourcePropertyForKeyFromCache(url, kCFURLNameKey, &value) && !value);

        expect("_CFURLCacheResourcePropertyForKey succeeds", _CFURLCacheResourcePropertyForKey(url, kCFURLNameKey, NULL));
        expect("the cached name is served without a read",
              _CFURLCopyResourcePropertyForKeyFromCache(url, kCFURLNameKey, &value) && value
              && CFEqual(value, CFSTR("item.txt")));
        if (value) { CFRelease(value); value = NULL; }

        CFArrayRef keys = (__bridge CFArrayRef)@[(__bridge NSString *)kCFURLNameKey, (__bridge NSString *)kCFURLIsDirectoryKey];
        expect("a key that was never read keeps the key list uncached", _CFURLCopyResourcePropertiesForKeysFromCache(url, keys) == NULL);
        expect("_CFURLCacheResourcePropertiesForKeys succeeds", _CFURLCacheResourcePropertiesForKeys(url, keys, NULL));
        CFDictionaryRef props = _CFURLCopyResourcePropertiesForKeysFromCache(url, keys);
        expect("all keys are served from the cache", props && CFDictionaryGetCount(props) == 2
              && CFEqual(CFDictionaryGetValue(props, kCFURLIsDirectoryKey), kCFBooleanFalse));
        if (props) CFRelease(props);

        CFURLClearResourcePropertyCacheForKey(url, kCFURLNameKey);
        expect("clearing one key leaves only that key uncached",
              !_CFURLCopyResourcePropertyForKeyFromCache(url, kCFURLNameKey, &value)
              && _CFURLCopyResourcePropertyForKeyFromCache(url, kCFURLIsDirectoryKey, &value));
        if (value) { CFRelease(value); value = NULL; }
        CFURLClearResourcePropertyCache(url);
        expect("clearing the cache empties it", !_CFURLCopyResourcePropertyForKeyFromCache(url, kCFURLIsDirectoryKey, &value));

        CFURLSetTemporaryResourcePropertyForKey(url, CFSTR("DarlingTestKey"), CFSTR("temporary"));
        expect("a temporary value reads back",
              CFURLCopyResourcePropertyForKey(url, CFSTR("DarlingTestKey"), &value, NULL) && value && CFEqual(value, CFSTR("temporary")));
        if (value) { CFRelease(value); value = NULL; }

        expect("a temporary value is served from the cache without I/O",
               _CFURLCopyResourcePropertyForKeyFromCache(url, CFSTR("DarlingTestKey"), &value) && value && CFEqual(value, CFSTR("temporary")));
        if (value) { CFRelease(value); value = NULL; }
        CFArrayRef tempKeys = (__bridge CFArrayRef)@[@"DarlingTestKey"];
        CFDictionaryRef tempProps = _CFURLCopyResourcePropertiesForKeysFromCache(url, tempKeys);
        expect("a temporary value is in the bulk cache read", tempProps && CFEqual(CFDictionaryGetValue(tempProps, CFSTR("DarlingTestKey")), CFSTR("temporary")));
        if (tempProps) CFRelease(tempProps);
        expect("the internal temporary-values key is not exposed",
               !_CFURLCopyResourcePropertyForKeyFromCache(url, CFSTR("_NSURLTemporaryResourceValues"), &value) && !value);
        expect("a NULL out pointer is accepted and does not leak the value",
               _CFURLCopyResourcePropertyForKeyFromCache(url, CFSTR("DarlingTestKey"), NULL));

        CFURLRef web = CFURLCreateWithString(NULL, CFSTR("https://example.com/a"), NULL);
        expect("a non-file URL has nothing cached", !_CFURLCopyResourcePropertyForKeyFromCache(web, kCFURLNameKey, &value) && !value);
        CFURLSetTemporaryResourcePropertyForKey(web, CFSTR("DarlingTestKey"), CFSTR("temporary"));
        expect("a temporary value on a non-file URL is not kept (as on macOS)", !_CFURLCopyResourcePropertyForKeyFromCache(web, CFSTR("DarlingTestKey"), &value));
        CFURLClearResourcePropertyCache(web);
        CFRelease(web);

        expect("start accessing a security scope answers yes", CFURLStartAccessingSecurityScopedResource(url));
        CFURLStopAccessingSecurityScopedResource(url);

        CFFileSecurityRef sec = CFFileSecurityCreate(NULL);
        CFTypeID typeID = CFFileSecurityGetTypeID();
        expect("CFGetTypeID of a CFFileSecurity is CFFileSecurityGetTypeID",
              CFGetTypeID(sec) == typeID && typeID != CFNullGetTypeID() && typeID != CFStringGetTypeID() && typeID != CFDataGetTypeID());
        CFRelease(sec);

        CFStringRef text = CFSTR("hello world");
        CFStringTokenizerRef tokenizer = CFStringTokenizerCreate(NULL, text, CFRangeMake(0, CFStringGetLength(text)), kCFStringTokenizerUnitWord, NULL);
        CFRange sub[4];
        expect("a plain word token has no sub-tokens",
              CFStringTokenizerAdvanceToNextToken(tokenizer) != kCFStringTokenizerTokenNone
              && CFStringTokenizerGetCurrentSubTokens(tokenizer, sub, 4, NULL) == 0);
        CFRelease(tokenizer);
        CFRelease(url);
        unlink([file fileSystemRepresentation]);
        rmdir(root);
    }
    return failures ? 1 : 0;
}
