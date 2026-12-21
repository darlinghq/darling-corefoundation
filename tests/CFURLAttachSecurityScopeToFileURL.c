// Copyright (C) 2026 Lubos Dolezel
//
// _CFURLAttachSecurityScopeToFileURL(url, sandboxExtension) attaches a sandbox extension to a file URL; NULL removes it.
// Darling has no sandbox, so the call must be exported, accept a file URL with or without an extension, and
// return without crashing for a URL that is not a file URL (an error is logged).
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>

typedef void (*attach_fn)(CFURLRef, CFDataRef);

static int failures;

static void expect(int ok, const char *what)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    failures += !ok;
}

int main(void)
{
    attach_fn attach = (attach_fn)dlsym(RTLD_DEFAULT, "_CFURLAttachSecurityScopeToFileURL");
    expect(attach != NULL, "_CFURLAttachSecurityScopeToFileURL is exported");
    if (!attach)
        return 1;

    CFURLRef file = CFURLCreateWithFileSystemPath(NULL, CFSTR("/tmp"), kCFURLPOSIXPathStyle, true);
    CFURLRef web = CFURLCreateWithString(NULL, CFSTR("https://example.com/x"), NULL);
    const UInt8 bytes[] = { 1, 2, 3 };
    CFDataRef ext = CFDataCreate(NULL, bytes, sizeof bytes);

    // Darling keeps no scope state, so these calls can only be checked for returning
    // without a crash (the log for bad URLs is not captured here).
    attach(file, ext);
    attach(file, ext);
    attach(file, NULL);
    attach(web, ext);
    attach(NULL, NULL);
    expect(1, "attach, re-attach, remove, non-file URL and NULL URL all return");
    expect(CFGetRetainCount(file) == 1 && CFGetRetainCount(ext) == 1, "no retain or release imbalance");

    CFRelease(file);
    CFRelease(web);
    CFRelease(ext);
    if (failures == 0)
        printf("ALL PASSED\n");
    return failures != 0;
}
