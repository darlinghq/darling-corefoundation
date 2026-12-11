// Run linked against the candidate CoreFoundation runtime.
// QUIRK test for _kCFURLApplicationHasSupportedFormatKey (see the QUIRK note in CFURLConstants.c): the constant exists and
// is a non-empty string, and reading it as a resource property of an existing file succeeds with no value (no value is
// computed for this key).
#include <CoreFoundation/CoreFoundation.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

extern const CFStringRef _kCFURLApplicationHasSupportedFormatKey;

int main(void) {
    assert(_kCFURLApplicationHasSupportedFormatKey != NULL);
    assert(CFGetTypeID(_kCFURLApplicationHasSupportedFormatKey) == CFStringGetTypeID());
    assert(CFStringGetLength(_kCFURLApplicationHasSupportedFormatKey) > 0);

    CFURLRef url = CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault, (const UInt8 *)"/tmp", 4, true);
    CFTypeRef value = (CFTypeRef)1;
    CFErrorRef error = NULL;
    assert(CFURLCopyResourcePropertyForKey(url, _kCFURLApplicationHasSupportedFormatKey, &value, &error));
    assert(value == NULL && error == NULL);
    CFRelease(url);

    puts("PASS: _kCFURLApplicationHasSupportedFormatKey exists and reads as no value");
    return 0;
}
