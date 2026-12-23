// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: whether a bundle's development region is one of its localizations when the bundle has
// no Base.lproj, and so which table CFBundleCopyLocalizedString() reads. Expected values were observed
// on macOS 26.7.3 (x86_64) and macOS 10.14.4. See BundleDevelopmentRegion.md.
#include <CoreFoundation/CoreFoundation.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

extern uint32_t dyld_get_program_sdk_version(void);

static int failures;
static char root[] = "/tmp/darling-devregion-XXXXXX";

static void writeFile(const char *relative, const char *contents)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", root, relative);
    FILE *file = fopen(path, "w");
    if (!file || fputs(contents, file) < 0 || fclose(file) != 0) {
        printf("cannot write %s\n", path);
        exit(2);
    }
}

static void makeDirectory(const char *relative)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", root, relative);
    if (mkdir(path, 0700) != 0) {
        printf("cannot create %s\n", path);
        exit(2);
    }
}

static void removeAll(void)
{
    static const char *const files[] = {
        "A.bundle/Contents/Resources/es.lproj/Localizable.strings",
        "A.bundle/Contents/Resources/zh-Hans.lproj/Localizable.strings",
        "A.bundle/Contents/Info.plist",
        "B.bundle/Contents/Resources/es.lproj/Localizable.strings",
        "B.bundle/Contents/Resources/zh-Hans.lproj/Localizable.strings",
        "B.bundle/Contents/Info.plist",
    };
    static const char *const directories[] = {
        "A.bundle/Contents/Resources/es.lproj", "A.bundle/Contents/Resources/zh-Hans.lproj",
        "A.bundle/Contents/Resources", "A.bundle/Contents", "A.bundle",
        "B.bundle/Contents/Resources/es.lproj", "B.bundle/Contents/Resources/zh-Hans.lproj",
        "B.bundle/Contents/Resources/Base.lproj", "B.bundle/Contents/Resources", "B.bundle/Contents", "B.bundle",
    };
    char path[1024];
    for (size_t i = 0; i < sizeof files / sizeof *files; i++) {
        snprintf(path, sizeof path, "%s/%s", root, files[i]);
        unlink(path);
    }
    for (size_t i = 0; i < sizeof directories / sizeof *directories; i++) {
        snprintf(path, sizeof path, "%s/%s", root, directories[i]);
        rmdir(path);
    }
    rmdir(root);
}

static void makeBundle(const char *name, int withBase)
{
    char path[256];
    snprintf(path, sizeof path, "%s.bundle", name);
    makeDirectory(path);
    snprintf(path, sizeof path, "%s.bundle/Contents", name);
    makeDirectory(path);
    snprintf(path, sizeof path, "%s.bundle/Contents/Resources", name);
    makeDirectory(path);
    snprintf(path, sizeof path, "%s.bundle/Contents/Resources/es.lproj", name);
    makeDirectory(path);
    snprintf(path, sizeof path, "%s.bundle/Contents/Resources/zh-Hans.lproj", name);
    makeDirectory(path);
    if (withBase) {
        snprintf(path, sizeof path, "%s.bundle/Contents/Resources/Base.lproj", name);
        makeDirectory(path);
    }
    snprintf(path, sizeof path, "%s.bundle/Contents/Info.plist", name);
    writeFile(path,
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
        "<plist version=\"1.0\"><dict>\n"
        "<key>CFBundleIdentifier</key><string>org.darlinghq.test.devregion</string>\n"
        "<key>CFBundleDevelopmentRegion</key><string>English</string>\n"
        "</dict></plist>\n");
    snprintf(path, sizeof path, "%s.bundle/Contents/Resources/es.lproj/Localizable.strings", name);
    writeFile(path, "\"Continue\" = \"Continuar\";\n");
    snprintf(path, sizeof path, "%s.bundle/Contents/Resources/zh-Hans.lproj/Localizable.strings", name);
    writeFile(path, "\"Continue\" = \"Jixu\";\n");
}

static CFBundleRef openBundle(const char *name)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s.bundle", root, name);
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)path, strlen(path), true);
    CFBundleRef bundle = CFBundleCreate(NULL, url);
    CFRelease(url);
    if (!bundle) {
        printf("cannot open %s\n", path);
        removeAll();
        exit(2);
    }
    return bundle;
}

static void check(const char *label, int ok, CFTypeRef got)
{
    char text[256] = "(null)";
    if (got) {
        CFStringRef description = CFGetTypeID(got) == CFStringGetTypeID() ? CFRetain(got) : CFCopyDescription(got);
        CFStringGetCString(description, text, sizeof text, kCFStringEncodingUTF8);
        CFRelease(description);
        for (char *p = text; *p; p++)
            if (*p == '\n')
                *p = ' ';
    }
    printf("%s: %s (got %s)\n", ok ? "PASS" : "FAIL", label, text);
    failures += !ok;
}

static int containsString(CFArrayRef array, CFStringRef string)
{
    return array && CFArrayContainsValue(array, CFRangeMake(0, CFArrayGetCount(array)), string);
}

int main(void)
{
    CFArrayRef user = CFLocaleCopyPreferredLanguages();
    if (user && CFArrayGetCount(user) > 0) {
        CFStringRef first = CFArrayGetValueAtIndex(user, 0);
        if (CFStringHasPrefix(first, CFSTR("es")) || CFStringHasPrefix(first, CFSTR("zh"))) {
            printf("SKIP: the preferred language is one of the test bundle's localizations\n");
            return 77;
        }
    }

    if (!mkdtemp(root))
        return 2;
    makeBundle("A", 0);
    makeBundle("B", 1);

    uint32_t sdk = dyld_get_program_sdk_version();
    int newSDK = sdk != 0 && sdk >= 0x000d0000;
    printf("linked SDK 0x%x: %s behaviour expected\n", sdk, newSDK ? "macOS 13 SDK and later" : "older SDK");

    // Without Base.lproj
    CFBundleRef a = openBundle("A");
    CFArrayRef localizations = CFBundleCopyBundleLocalizations(a);
    CFStringRef string = CFBundleCopyLocalizedString(a, CFSTR("Continue"), NULL, NULL);
    if (newSDK) {
        check("no Base.lproj: the development region is a localization",
            CFArrayGetCount(localizations) == 3 && containsString(localizations, CFSTR("English")), localizations);
        check("no Base.lproj: the string falls back to its key",
            string && CFEqual(string, CFSTR("Continue")), string);
    } else {
        check("no Base.lproj: the development region is not a localization",
            CFArrayGetCount(localizations) == 2 && !containsString(localizations, CFSTR("English")), localizations);
        // the first localization is used
        CFStringRef expected = CFEqual(CFArrayGetValueAtIndex(localizations, 0), CFSTR("es")) ? CFSTR("Continuar") : CFSTR("Jixu");
        check("no Base.lproj: the string comes from the first localization",
            string && CFEqual(string, expected), string);
    }
    CFRelease(string);
    CFRelease(localizations);
    CFRelease(a);

    // With Base.lproj the development region is a localization for every program
    CFBundleRef b = openBundle("B");
    localizations = CFBundleCopyBundleLocalizations(b);
    string = CFBundleCopyLocalizedString(b, CFSTR("Continue"), NULL, NULL);
    check("Base.lproj: the development region is a localization", containsString(localizations, CFSTR("English")), localizations);
    check("Base.lproj: the string falls back to its key", string && CFEqual(string, CFSTR("Continue")), string);
    CFRelease(string);
    CFRelease(localizations);
    CFRelease(b);

    removeAll();
    printf("%s\n", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}
