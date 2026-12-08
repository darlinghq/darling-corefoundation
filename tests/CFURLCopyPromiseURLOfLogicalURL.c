// Copyright (C) 2026 Lubos Dolezel
//
// _CFURLCopyPromiseURLOfLogicalURL(logicalURL) answers <parent>/.<name>.icloud for file URLs (an existing file, a
// directory with and without a trailing slash, a symlink, a missing path, a name with percent-escapes, a relative URL
// with a base) and NULL for a URL that is not a file URL and for NULL. The results are compared as paths: macOS
// adds "localhost" to the URLs it makes from paths, so the URL strings differ. QUIRK test for the SPI in CFURL.c;
// it gives the same results on macOS 10.14.4 and 26.7.3.
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern CFURLRef _CFURLCopyPromiseURLOfLogicalURL(CFURLRef logicalURL);

static int failures;

static void expect(int ok, const char *what)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok)
        failures++;
}

// Is the absolute path of url equal to expected? Canonically equivalent spellings count as equal: macOS answers
// file system paths decomposed.
static int path_is(CFURLRef url, const char *expected)
{
    if (!url)
        return 0;
    CFURLRef abs = CFURLCopyAbsoluteURL(url);
    CFStringRef path = abs ? CFURLCopyFileSystemPath(abs, kCFURLPOSIXPathStyle) : NULL;
    CFStringRef want = CFStringCreateWithCString(kCFAllocatorDefault, expected, kCFStringEncodingUTF8);
    int ok = path && CFStringCompare(path, want, kCFCompareNonliteral) == kCFCompareEqualTo;
    if (!ok) {
        char buf[2048] = "";
        if (path)
            CFStringGetCString(path, buf, sizeof buf, kCFStringEncodingUTF8);
        printf("  got \"%s\", expected \"%s\"\n", buf, expected);
    }
    CFRelease(want);
    if (path)
        CFRelease(path);
    if (abs)
        CFRelease(abs);
    return ok;
}

static CFURLRef path_url(const char *path, Boolean isDirectory)
{
    CFStringRef s = CFStringCreateWithCString(kCFAllocatorDefault, path, kCFStringEncodingUTF8);
    CFURLRef u = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, s, kCFURLPOSIXPathStyle, isDirectory);
    CFRelease(s);
    return u;
}

static void check_path(CFURLRef logical, const char *expected, const char *what)
{
    CFURLRef r = _CFURLCopyPromiseURLOfLogicalURL(logical);
    expect(r != NULL && r != logical && path_is(r, expected), what);
    if (r)
        CFRelease(r);
}

int main(void)
{
    char tmpl[] = "/tmp/cfurl-promise.XXXXXX";
    char *dir = mkdtemp(tmpl);
    if (!dir) {
        printf("FAIL mkdtemp\n");
        return 1;
    }

    char filePath[1024], symPath[1024], missingPath[1024], expected[1200];
    snprintf(filePath, sizeof(filePath), "%s/plain.txt", dir);
    snprintf(symPath, sizeof(symPath), "%s/link.txt", dir);
    snprintf(missingPath, sizeof(missingPath), "%s/missing.txt", dir);

    FILE *fp = fopen(filePath, "w");
    expect(fp != NULL, "fixture fopen succeeds");
    if (fp) {
        fputs("ok\n", fp);
        fclose(fp);
    }
    expect(symlink(filePath, symPath) == 0, "fixture symlink succeeds");

    CFURLRef uFile = path_url(filePath, false);
    snprintf(expected, sizeof(expected), "%s/.plain.txt.icloud", dir);
    check_path(uFile, expected, "existing file: .plain.txt.icloud next to it");

    CFURLRef uDir = path_url(dir, true);
    const char *base = strrchr(dir, '/') + 1;
    snprintf(expected, sizeof(expected), "/tmp/.%s.icloud", base);
    check_path(uDir, expected, "directory with a trailing slash: .<dir>.icloud next to it, no trailing slash");
    CFURLRef uDirNoSlash = path_url(dir, false);
    check_path(uDirNoSlash, expected, "directory without a trailing slash: the same");

    CFURLRef uSym = path_url(symPath, false);
    snprintf(expected, sizeof(expected), "%s/.link.txt.icloud", dir);
    check_path(uSym, expected, "symlink: named after the link, not its target");

    CFURLRef uMissing = path_url(missingPath, false);
    snprintf(expected, sizeof(expected), "%s/.missing.txt.icloud", dir);
    check_path(uMissing, expected, "missing path: the same form");
    expect(access(missingPath, F_OK) != 0 && access(expected, F_OK) != 0, "nothing is created");

    char urlUtf8[1200];
    snprintf(urlUtf8, sizeof(urlUtf8), "file://%s/caf%%C3%%A9%%20a.txt", dir);
    CFStringRef sUtf8 = CFStringCreateWithCString(kCFAllocatorDefault, urlUtf8, kCFStringEncodingUTF8);
    CFURLRef uUtf8 = CFURLCreateWithString(kCFAllocatorDefault, sUtf8, NULL);
    snprintf(expected, sizeof(expected), "%s/.caf\xC3\xA9 a.txt.icloud", dir);
    check_path(uUtf8, expected, "percent-encoded UTF-8 name is kept (decoded in the path)");

    CFStringRef sDirURL = CFStringCreateWithFormat(kCFAllocatorDefault, NULL, CFSTR("file://%s/"), dir);
    CFURLRef uBase = CFURLCreateWithString(kCFAllocatorDefault, sDirURL, NULL);
    CFURLRef uRel = CFURLCreateWithString(kCFAllocatorDefault, CFSTR("plain.txt"), uBase);
    snprintf(expected, sizeof(expected), "%s/.plain.txt.icloud", dir);
    check_path(uRel, expected, "relative URL: the name goes next to the file the base resolves it to");

    CFURLRef uHttps = CFURLCreateWithString(kCFAllocatorDefault, CFSTR("https://example.com/a.txt"), NULL);
    CFURLRef rHttps = _CFURLCopyPromiseURLOfLogicalURL(uHttps);
    expect(rHttps == NULL, "https URL answers NULL");
    if (rHttps)
        CFRelease(rHttps);

    CFURLRef rNull = _CFURLCopyPromiseURLOfLogicalURL(NULL);
    expect(rNull == NULL, "NULL answers NULL");
    if (rNull)
        CFRelease(rNull);

    CFRelease(uFile);
    CFRelease(uDir);
    CFRelease(uDirNoSlash);
    CFRelease(uSym);
    CFRelease(uMissing);
    CFRelease(sUtf8);
    CFRelease(uUtf8);
    CFRelease(sDirURL);
    CFRelease(uBase);
    CFRelease(uRel);
    CFRelease(uHttps);

    unlink(symPath);
    unlink(filePath);
    rmdir(dir);

    if (failures == 0)
        printf("ALL PASSED\n");
    return failures != 0;
}
