// _CFURLPromiseCopyPhysicalURL answers the value set for _kCFURLPromisePhysicalURLKey. Also passes on macOS 26.7.3.
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <string.h>

extern const CFStringRef _kCFURLPromisePhysicalURLKey;
extern CFURLRef _CFURLPromiseCopyPhysicalURL(CFURLRef url);
extern void CFURLSetTemporaryResourcePropertyForKey(CFURLRef url, CFStringRef key, CFTypeRef propertyValue);

static int failures;
static void expect(const char *label, Boolean ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    failures += !ok;
}

static Boolean answers(CFURLRef url, CFTypeRef expected)
{
    CFTypeRef value = _CFURLPromiseCopyPhysicalURL(url);
    Boolean same = expected && value ? CFEqual(value, expected) : value == expected;
    if (value)
        CFRelease(value);
    return same;
}

int main(void)
{
    CFURLRef physical = CFURLCreateWithFileSystemPath(NULL, CFSTR("/tmp/physical"), kCFURLPOSIXPathStyle, false);
    static const char *const paths[] = { "/etc/hosts", "/nonexistent/promised" };
    for (int i = 0; i < 2; i++) {
        CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)paths[i], (CFIndex)strlen(paths[i]), false);
        printf("%s\n", paths[i]);
        expect("nothing was promised", answers(url, NULL));
        CFURLSetTemporaryResourcePropertyForKey(url, _kCFURLPromisePhysicalURLKey, physical);
        expect("the URL that was set", answers(url, physical));
        expect("the same again: the caller's release leaves it alone", answers(url, physical));
        CFURLSetTemporaryResourcePropertyForKey(url, _kCFURLPromisePhysicalURLKey, CFSTR("text"));
        expect("a value that is not a URL", answers(url, CFSTR("text")));
        CFRelease(url);
    }
    CFURLRef web = CFURLCreateWithString(NULL, CFSTR("https://example.com/a"), NULL);
    CFURLSetTemporaryResourcePropertyForKey(web, _kCFURLPromisePhysicalURLKey, physical);
    expect("nothing for a URL that is not a file URL", answers(web, NULL));
    CFRelease(web);
    CFRelease(physical);
    puts(failures ? "FAILED" : "PASS: all");
    return failures != 0;
}
