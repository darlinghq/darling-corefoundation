// CFLAGS: -framework CoreFoundation -framework CoreGraphics -lobjc
// CFCopyTypeIDDescription() names CoreFoundation's own types, types registered at run time, and types whose ID is a
// class, as CoreGraphics has them in Darling. It used to crash for the last kind.
#include <CoreFoundation/CoreFoundation.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

CFTypeID CGGradientGetTypeID(void);
CFTypeID CGImageGetTypeID(void);
CFTypeID CGColorGetTypeID(void);
CFTypeID CGColorSpaceGetTypeID(void);
CFTypeID CGFontGetTypeID(void);

static int failures;

static void expectName(const char *what, CFTypeID type, const char *expected)
{
	char name[128] = "";
	CFStringRef description = CFCopyTypeIDDescription(type);
	int ok = description != NULL && CFStringGetCString(description, name, sizeof(name), kCFStringEncodingUTF8) && strcmp(name, expected) == 0;
	printf("%s: %s is \"%s\"\n", ok ? "PASS" : "FAIL", what, name);
	failures += !ok;
	if (description != NULL) CFRelease(description);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	expectName("CFString", CFStringGetTypeID(), "CFString");
	expectName("CFArray", CFArrayGetTypeID(), "CFArray");
	expectName("CGGradient", CGGradientGetTypeID(), "CGGradient");
	expectName("CGImage", CGImageGetTypeID(), class_getName((Class)CGImageGetTypeID()));
	expectName("CGColor", CGColorGetTypeID(), class_getName((Class)CGColorGetTypeID()));
	expectName("CGColorSpace", CGColorSpaceGetTypeID(), class_getName((Class)CGColorSpaceGetTypeID()));
	expectName("CGFont", CGFontGetTypeID(), class_getName((Class)CGFontGetTypeID()));
	printf("%d failures\n", failures);
	return failures != 0;
}
