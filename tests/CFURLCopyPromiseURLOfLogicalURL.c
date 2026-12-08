// Copyright (C) 2026 Lubos Dolezel
//
// _CFURLCopyPromiseURLOfLogicalURL(logicalURL) returns <parent>/.<name>.icloud
// for file:// URLs (existing file, directory, symlink, missing file) and NULL
// for non-file URLs or NULL. Values match black-box observation on macOS 26.1.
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

static int url_equals_cstr(CFURLRef url, const char *expected)
{
    if (!url)
        return 0;
    CFStringRef exp = CFStringCreateWithCString(kCFAllocatorDefault, expected, kCFStringEncodingUTF8);
    Boolean eq = CFEqual(CFURLGetString(url), exp);
    CFRelease(exp);
    return eq ? 1 : 0;
}

static void *custom_alloc(CFIndex allocSize, CFOptionFlags hint, void *info)
{
    (void)hint;
    (void)info;
    return malloc((size_t)allocSize);
}

static void *custom_realloc(void *ptr, CFIndex newsize, CFOptionFlags hint, void *info)
{
    (void)hint;
    (void)info;
    return realloc(ptr, (size_t)newsize);
}

static void custom_dealloc(void *ptr, void *info)
{
    (void)info;
    free(ptr);
}

int main(void)
{
    char tmpl[] = "/tmp/cfurl-promise.XXXXXX";
    char *dir = mkdtemp(tmpl);
    if (!dir) {
        printf("FAIL mkdtemp\n");
        return 1;
    }

    char filePath[1024], symPath[1024], missingPath[1024];
    char expFile[1200], expDir[1200], expSym[1200], expMissing[1200];
    char expUtf8[1200], urlUtf8[1200], urlSlash[1200];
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

    const char *base = strrchr(dir, '/');
    base = base ? base + 1 : dir;
    snprintf(expFile, sizeof(expFile), "file://%s/.plain.txt.icloud", dir);
    snprintf(expDir, sizeof(expDir), "file:///tmp/.%s.icloud", base);
    snprintf(expSym, sizeof(expSym), "file://%s/.link.txt.icloud", dir);
    snprintf(expMissing, sizeof(expMissing), "file://%s/.missing.txt.icloud", dir);
    snprintf(urlUtf8, sizeof(urlUtf8), "file://%s/caf%%C3%%A9%%20a.txt", dir);
    snprintf(expUtf8, sizeof(expUtf8), "file://%s/.caf%%C3%%A9%%20a.txt.icloud", dir);
    snprintf(urlSlash, sizeof(urlSlash), "file://%s/a%%2Fb.txt", dir);

    CFStringRef sFile = CFStringCreateWithCString(kCFAllocatorDefault, filePath, kCFStringEncodingUTF8);
    CFStringRef sDir = CFStringCreateWithCString(kCFAllocatorDefault, dir, kCFStringEncodingUTF8);
    CFStringRef sSym = CFStringCreateWithCString(kCFAllocatorDefault, symPath, kCFStringEncodingUTF8);
    CFStringRef sMissing = CFStringCreateWithCString(kCFAllocatorDefault, missingPath, kCFStringEncodingUTF8);
    CFStringRef sUtf8 = CFStringCreateWithCString(kCFAllocatorDefault, urlUtf8, kCFStringEncodingUTF8);
    CFStringRef sSlash = CFStringCreateWithCString(kCFAllocatorDefault, urlSlash, kCFStringEncodingUTF8);

    CFURLRef uFile = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, sFile, kCFURLPOSIXPathStyle, false);
    CFURLRef uDir = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, sDir, kCFURLPOSIXPathStyle, true);
    CFURLRef uSym = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, sSym, kCFURLPOSIXPathStyle, false);
    CFURLRef uMissing = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, sMissing, kCFURLPOSIXPathStyle, false);
    CFURLRef uHttps = CFURLCreateWithString(kCFAllocatorDefault, CFSTR("https://example.com/"), NULL);
    CFURLRef uRoot = CFURLCreateWithString(kCFAllocatorDefault, CFSTR("file:///"), NULL);
    CFURLRef uEmpty = CFURLCreateWithString(kCFAllocatorDefault, CFSTR("file://"), NULL);
    CFURLRef uLocalhost = CFURLCreateWithString(kCFAllocatorDefault, CFSTR("file://localhost/tmp/x"), NULL);
    CFURLRef uRel = CFURLCreateWithString(kCFAllocatorDefault, CFSTR("plain.txt"), uDir);
    CFURLRef uRelEmpty = CFURLCreateWithString(kCFAllocatorDefault, CFSTR(""), uFile);
    CFURLRef uDot = CFURLCreateWithString(kCFAllocatorDefault, CFSTR("file:///tmp/."), NULL);
    CFURLRef uDotDot = CFURLCreateWithString(kCFAllocatorDefault, CFSTR("file:///tmp/.."), NULL);
    CFURLRef uUtf8 = CFURLCreateWithString(kCFAllocatorDefault, sUtf8, NULL);
    CFURLRef uSlash = CFURLCreateWithString(kCFAllocatorDefault, sSlash, NULL);

    CFURLRef rFile = _CFURLCopyPromiseURLOfLogicalURL(uFile);
    expect(rFile != uFile && url_equals_cstr(rFile, expFile), "existing file returns distinct .plain.txt.icloud");
    if (rFile) CFRelease(rFile);

    CFURLRef rDir = _CFURLCopyPromiseURLOfLogicalURL(uDir);
    expect(url_equals_cstr(rDir, expDir), "directory returns .<dir>.icloud without trailing slash");
    if (rDir) CFRelease(rDir);

    CFURLRef rSym = _CFURLCopyPromiseURLOfLogicalURL(uSym);
    expect(url_equals_cstr(rSym, expSym), "symlink returns .link.txt.icloud");
    if (rSym) CFRelease(rSym);

    CFURLRef rMissing = _CFURLCopyPromiseURLOfLogicalURL(uMissing);
    expect(url_equals_cstr(rMissing, expMissing), "missing file returns .missing.txt.icloud");
    if (rMissing) CFRelease(rMissing);

    CFURLRef rHttps = _CFURLCopyPromiseURLOfLogicalURL(uHttps);
    expect(rHttps == NULL, "https URL returns NULL");
    if (rHttps) CFRelease(rHttps);

    CFURLRef rNull = _CFURLCopyPromiseURLOfLogicalURL(NULL);
    expect(rNull == NULL, "NULL returns NULL");
    if (rNull) CFRelease(rNull);

    CFURLRef rRoot = _CFURLCopyPromiseURLOfLogicalURL(uRoot);
    expect(rRoot == NULL, "root file:/// returns NULL");
    if (rRoot) CFRelease(rRoot);

    CFURLRef rEmpty = _CFURLCopyPromiseURLOfLogicalURL(uEmpty);
    expect(rEmpty == NULL, "empty file:// returns NULL");
    if (rEmpty) CFRelease(rEmpty);

    CFURLRef rLocalhost = _CFURLCopyPromiseURLOfLogicalURL(uLocalhost);
    expect(url_equals_cstr(rLocalhost, "file://localhost/tmp/.x.icloud"), "file://localhost/tmp/x preserves host");
    if (rLocalhost) CFRelease(rLocalhost);

    CFURLRef rRel = _CFURLCopyPromiseURLOfLogicalURL(uRel);
    expect(url_equals_cstr(rRel, expFile), "relative file URL resolves against base");
    if (rRel) CFRelease(rRel);

    CFURLRef rRelEmpty = _CFURLCopyPromiseURLOfLogicalURL(uRelEmpty);
    expect(url_equals_cstr(rRelEmpty, expFile), "empty relative URL resolves against base");
    if (rRelEmpty) CFRelease(rRelEmpty);

    CFURLRef rDot = _CFURLCopyPromiseURLOfLogicalURL(uDot);
    expect(rDot == NULL, "dot component returns NULL");
    if (rDot) CFRelease(rDot);

    CFURLRef rDotDot = _CFURLCopyPromiseURLOfLogicalURL(uDotDot);
    expect(rDotDot == NULL, "dot-dot component returns NULL");
    if (rDotDot) CFRelease(rDotDot);

    CFURLRef rUtf8 = _CFURLCopyPromiseURLOfLogicalURL(uUtf8);
    expect(url_equals_cstr(rUtf8, expUtf8), "percent-encoded UTF-8 name preserved");
    if (rUtf8) CFRelease(rUtf8);

    CFURLRef rSlash = _CFURLCopyPromiseURLOfLogicalURL(uSlash);
    expect(rSlash == NULL, "percent-encoded slash in last component returns NULL");
    if (rSlash) CFRelease(rSlash);

    CFAllocatorContext ctx = {0, NULL, NULL, NULL, NULL, custom_alloc, custom_realloc, custom_dealloc, NULL};
    CFAllocatorRef customAlloc = CFAllocatorCreate(kCFAllocatorDefault, &ctx);
    CFURLRef uCustom = CFURLCreateWithFileSystemPath(customAlloc, sFile, kCFURLPOSIXPathStyle, false);
    CFURLRef rCustom = _CFURLCopyPromiseURLOfLogicalURL(uCustom);
    expect(rCustom != NULL && CFGetAllocator(rCustom) == customAlloc, "custom allocator propagates to result");
    if (rCustom) CFRelease(rCustom);
    CFRelease(uCustom);
    CFRelease(customAlloc);

    CFRelease(uFile);
    CFRelease(uDir);
    CFRelease(uSym);
    CFRelease(uMissing);
    CFRelease(uHttps);
    CFRelease(uRoot);
    CFRelease(uEmpty);
    CFRelease(uLocalhost);
    CFRelease(uRel);
    CFRelease(uRelEmpty);
    CFRelease(uDot);
    CFRelease(uDotDot);
    CFRelease(uUtf8);
    CFRelease(uSlash);
    CFRelease(sFile);
    CFRelease(sDir);
    CFRelease(sSym);
    CFRelease(sMissing);
    CFRelease(sUtf8);
    CFRelease(sSlash);

    unlink(symPath);
    unlink(filePath);
    rmdir(dir);

    if (failures == 0)
        printf("ALL PASSED\n");
    return failures != 0;
}
