/*
 * Regression test for double-escaped Unicode sequences (\\U201c, \\U201d,
 * \\U2019) in CFBundle error messages.
 *
 * Verifies that CFBundleLoadExecutableAndReturnError, CFBundlePreflightExecutable,
 * and -[NSBundle loadAndReturnError:] produce CFError/NSError descriptions and
 * failure reasons containing actual U+201C, U+201D, and U+2019 characters
 * rather than literal "\U201c", "\U201d", or "\U2019".
 */
#import <Foundation/Foundation.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach-o/loader.h>
#include <libkern/OSByteOrder.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;

static void check_result(const char *label, BOOL ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    fflush(stdout);
    failures += !ok;
}

static void make_dir(const char *path)
{
    if (mkdir(path, 0755) != 0) {
        perror(path);
        exit(2);
    }
}

static void write_bytes(const char *path, const void *data, size_t len, mode_t mode)
{
    FILE *f = fopen(path, "wb");
    if (!f) {
        perror(path);
        exit(2);
    }
    if (len > 0 && fwrite(data, 1, len, f) != len) {
        perror(path);
        fclose(f);
        exit(2);
    }
    fclose(f);
    if (chmod(path, mode) != 0) {
        perror(path);
        exit(2);
    }
}

static void write_info_plist(const char *plistPath, const char *bundleId, const char *bundleName, const char *executableName)
{
    char buf[1024];
    int n;
    if (executableName) {
        n = snprintf(buf, sizeof(buf),
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            "<plist version=\"1.0\"><dict>\n"
            "<key>CFBundleIdentifier</key><string>%s</string>\n"
            "<key>CFBundleName</key><string>%s</string>\n"
            "<key>CFBundleExecutable</key><string>%s</string>\n"
            "<key>CFBundlePackageType</key><string>BNDL</string>\n"
            "</dict></plist>\n",
            bundleId, bundleName, executableName);
    } else {
        n = snprintf(buf, sizeof(buf),
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            "<plist version=\"1.0\"><dict>\n"
            "<key>CFBundleIdentifier</key><string>%s</string>\n"
            "<key>CFBundleName</key><string>%s</string>\n"
            "<key>CFBundlePackageType</key><string>BNDL</string>\n"
            "</dict></plist>\n",
            bundleId, bundleName);
    }
    if (n <= 0 || (size_t)n >= sizeof(buf)) {
        fprintf(stderr, "plist buffer overflow\n");
        exit(2);
    }
    write_bytes(plistPath, buf, (size_t)n, 0644);
}

static CFStringRef create_utf16_string(const UniChar *chars, CFIndex len)
{
    return CFStringCreateWithCharacters(kCFAllocatorDefault, chars, len);
}

static BOOL string_contains_unichar(CFStringRef str, UniChar ch)
{
    if (!str) return NO;
    CFStringRef needle = CFStringCreateWithCharacters(kCFAllocatorDefault, &ch, 1);
    BOOL found = CFStringFind(str, needle, 0).location != kCFNotFound;
    CFRelease(needle);
    return found;
}

static BOOL string_has_literal_escape(CFStringRef str)
{
    if (!str) return NO;
    return CFStringFind(str, CFSTR("\\U201"), 0).location != kCFNotFound
        || CFStringFind(str, CFSTR("\\u201"), 0).location != kCFNotFound;
}

static void verify_error_strings(const char *label, CFErrorRef err, CFIndex expectedCode,
                                 const UniChar *expectedDesc, CFIndex expectedDescLen,
                                 const UniChar *expectedReason, CFIndex expectedReasonLen)
{
    char msg[256];

    snprintf(msg, sizeof(msg), "%s: error non-NULL", label);
    check_result(msg, err != NULL);
    if (!err) return;

    snprintf(msg, sizeof(msg), "%s: domain is NSCocoaErrorDomain and code is %ld", label, (long)expectedCode);
    check_result(msg, CFEqual(CFErrorGetDomain(err), kCFErrorDomainCocoa) && CFErrorGetCode(err) == expectedCode);

    CFStringRef desc = CFErrorCopyDescription(err);
    CFStringRef reason = CFErrorCopyFailureReason(err);
    CFStringRef wantDesc = create_utf16_string(expectedDesc, expectedDescLen);
    CFStringRef wantReason = expectedReason ? create_utf16_string(expectedReason, expectedReasonLen) : NULL;

    snprintf(msg, sizeof(msg), "%s: description matches expected UTF-16 string", label);
    check_result(msg, desc != NULL && CFEqual(desc, wantDesc));

    snprintf(msg, sizeof(msg), "%s: description contains U+201C, U+201D, U+2019", label);
    check_result(msg, string_contains_unichar(desc, 0x201C)
            && string_contains_unichar(desc, 0x201D)
            && string_contains_unichar(desc, 0x2019));

    snprintf(msg, sizeof(msg), "%s: description has no literal \\U201 escape", label);
    check_result(msg, !string_has_literal_escape(desc));

    if (wantReason) {
        snprintf(msg, sizeof(msg), "%s: failure reason matches expected UTF-16 string", label);
        check_result(msg, reason != NULL && CFEqual(reason, wantReason));

        snprintf(msg, sizeof(msg), "%s: failure reason contains U+2019", label);
        check_result(msg, string_contains_unichar(reason, 0x2019));

        snprintf(msg, sizeof(msg), "%s: failure reason has no literal \\U201 escape", label);
        check_result(msg, !string_has_literal_escape(reason));
    }

    if (desc) CFRelease(desc);
    if (reason) CFRelease(reason);
    CFRelease(wantDesc);
    if (wantReason) CFRelease(wantReason);
}

static void create_bundle_skeleton(const char *bundlePath, const char *bundleId, const char *bundleName, const char *exeName)
{
    char p[1024];
    make_dir(bundlePath);
    snprintf(p, sizeof(p), "%s/Contents", bundlePath);
    make_dir(p);
    snprintf(p, sizeof(p), "%s/Contents/MacOS", bundlePath);
    make_dir(p);
    snprintf(p, sizeof(p), "%s/Contents/Info.plist", bundlePath);
    write_info_plist(p, bundleId, bundleName, exeName);
}

static CFBundleRef open_cf_bundle(const char *bundlePath)
{
    CFStringRef pathStr = CFStringCreateWithCString(kCFAllocatorDefault, bundlePath, kCFStringEncodingUTF8);
    CFURLRef url = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, pathStr, kCFURLPOSIXPathStyle, true);
    CFBundleRef bundle = CFBundleCreate(kCFAllocatorDefault, url);
    CFRelease(url);
    CFRelease(pathStr);
    return bundle;
}

int main(void)
{
    char root[] = "/tmp/darling-cfbundle-unicode-XXXXXX";
    if (!mkdtemp(root)) {
        perror("mkdtemp");
        return 2;
    }

    @autoreleasepool {
        char path[1024], exePath[1024];

        // 1. Missing executable -> CFBundleExecutableNotFoundError (4)
        snprintf(path, sizeof(path), "%s/Missing.bundle", root);
        create_bundle_skeleton(path, "org.darlinghq.test.missing", "TestPlugin", "NoSuchExe");

        CFBundleRef missingBundle = open_cf_bundle(path);
        check_result("missing bundle created", missingBundle != NULL);
        if (missingBundle) {
            CFErrorRef err = NULL;
            Boolean loaded = CFBundleLoadExecutableAndReturnError(missingBundle, &err);
            check_result("missing bundle load returns false", !loaded);

            const UniChar wantDesc4[] = {
                'T','h','e',' ','b','u','n','d','l','e',' ', 0x201C,
                'T','e','s','t','P','l','u','g','i','n', 0x201D,
                ' ','c','o','u','l','d','n', 0x2019, 't',' ','b','e',' ',
                'l','o','a','d','e','d',' ','b','e','c','a','u','s','e',' ',
                'i','t','s',' ','e','x','e','c','u','t','a','b','l','e',' ',
                'c','o','u','l','d','n', 0x2019, 't',' ','b','e',' ',
                'l','o','c','a','t','e','d','.'
            };
            const UniChar wantReason4[] = {
                'T','h','e',' ','b','u','n','d','l','e', 0x2019, 's',' ',
                'e','x','e','c','u','t','a','b','l','e',' ',
                'c','o','u','l','d','n', 0x2019, 't',' ','b','e',' ',
                'l','o','c','a','t','e','d','.'
            };
            verify_error_strings("NotFound (load)", err, NSFileNoSuchFileError,
                                 wantDesc4, sizeof(wantDesc4) / sizeof(wantDesc4[0]),
                                 wantReason4, sizeof(wantReason4) / sizeof(wantReason4[0]));
            if (err) CFRelease(err);

            err = NULL;
            Boolean preflight = CFBundlePreflightExecutable(missingBundle, &err);
            check_result("missing bundle preflight returns false", !preflight);
            verify_error_strings("NotFound (preflight)", err, NSFileNoSuchFileError,
                                 wantDesc4, sizeof(wantDesc4) / sizeof(wantDesc4[0]),
                                 wantReason4, sizeof(wantReason4) / sizeof(wantReason4[0]));
            if (err) CFRelease(err);
            CFRelease(missingBundle);
        }

        // Also check NSBundle/NSError bridge on the same missing-executable bundle
        NSBundle *nsBundle = [NSBundle bundleWithPath:[NSString stringWithUTF8String:path]];
        check_result("NSBundle created", nsBundle != nil);
        if (nsBundle) {
            NSError *nsErr = nil;
            BOOL ok = [nsBundle loadAndReturnError:&nsErr];
            check_result("NSBundle loadAndReturnError returns NO", !ok);
            check_result("NSBundle NSError non-nil", nsErr != nil);
            if (nsErr) {
                NSString *desc = [nsErr localizedDescription];
                NSString *reason = [nsErr localizedFailureReason];
                check_result("NSError localizedDescription contains U+201C",
                      string_contains_unichar((__bridge CFStringRef)desc, 0x201C));
                check_result("NSError localizedDescription contains U+201D",
                      string_contains_unichar((__bridge CFStringRef)desc, 0x201D));
                check_result("NSError localizedDescription contains U+2019",
                      string_contains_unichar((__bridge CFStringRef)desc, 0x2019));
                check_result("NSError localizedDescription has no literal \\U201",
                      !string_has_literal_escape((__bridge CFStringRef)desc));
                check_result("NSError localizedFailureReason contains U+2019",
                      string_contains_unichar((__bridge CFStringRef)reason, 0x2019));
                check_result("NSError localizedFailureReason has no literal \\U201",
                      !string_has_literal_escape((__bridge CFStringRef)reason));
            }
        }

        // 2. MH_EXECUTE binary -> CFBundleExecutableNotLoadableError (3584)
        snprintf(path, sizeof(path), "%s/NotLoadable.bundle", root);
        create_bundle_skeleton(path, "org.darlinghq.test.notloadable", "TestPlugin", "NotLoadable");
        snprintf(exePath, sizeof(exePath), "%s/Contents/MacOS/NotLoadable", path);
        struct mach_header_64 mhExec = {
            .magic = MH_MAGIC_64,
            .cputype = CPU_TYPE_ARM64,
            .cpusubtype = CPU_SUBTYPE_ARM64_ALL,
            .filetype = MH_EXECUTE,
            .ncmds = 0,
            .sizeofcmds = 0,
            .flags = 0,
            .reserved = 0
        };
        write_bytes(exePath, &mhExec, sizeof(mhExec), 0755);

        CFBundleRef notLoadableBundle = open_cf_bundle(path);
        check_result("not-loadable bundle created", notLoadableBundle != NULL);
        if (notLoadableBundle) {
            CFErrorRef err = NULL;
            Boolean loaded = CFBundleLoadExecutableAndReturnError(notLoadableBundle, &err);
            check_result("not-loadable bundle load returns false", !loaded);

            const UniChar wantDesc3584[] = {
                'T','h','e',' ','b','u','n','d','l','e',' ', 0x201C,
                'T','e','s','t','P','l','u','g','i','n', 0x201D,
                ' ','c','o','u','l','d','n', 0x2019, 't',' ','b','e',' ',
                'l','o','a','d','e','d',' ','b','e','c','a','u','s','e',' ',
                'i','t','s',' ','e','x','e','c','u','t','a','b','l','e',' ',
                'i','s','n', 0x2019, 't',' ','l','o','a','d','a','b','l','e','.'
            };
            const UniChar wantReason3584[] = {
                'T','h','e',' ','b','u','n','d','l','e', 0x2019, 's',' ',
                'e','x','e','c','u','t','a','b','l','e',' ',
                'i','s','n', 0x2019, 't',' ','l','o','a','d','a','b','l','e','.'
            };
            verify_error_strings("NotLoadable", err, NSExecutableNotLoadableError,
                                 wantDesc3584, sizeof(wantDesc3584) / sizeof(wantDesc3584[0]),
                                 wantReason3584, sizeof(wantReason3584) / sizeof(wantReason3584[0]));
            if (err) CFRelease(err);
            CFRelease(notLoadableBundle);
        }

        // 3. PPC MH_BUNDLE -> CFBundleExecutableArchitectureMismatchError (3585)
        // Padded to 64 bytes so length >= sizeof(struct mach_header_64) in _CFBundleGrokFileType.
        snprintf(path, sizeof(path), "%s/ArchMismatch.bundle", root);
        create_bundle_skeleton(path, "org.darlinghq.test.archmismatch", "TestPlugin", "ArchMismatch");
        snprintf(exePath, sizeof(exePath), "%s/Contents/MacOS/ArchMismatch", path);
        uint8_t ppcBuf[64] = {0};
        struct mach_header mhPpc = {
            .magic = OSSwapHostToBigInt32(MH_MAGIC),
            .cputype = OSSwapHostToBigInt32(CPU_TYPE_POWERPC),
            .cpusubtype = OSSwapHostToBigInt32(CPU_SUBTYPE_POWERPC_ALL),
            .filetype = OSSwapHostToBigInt32(MH_BUNDLE),
            .ncmds = 0,
            .sizeofcmds = 0,
            .flags = 0
        };
        memcpy(ppcBuf, &mhPpc, sizeof(mhPpc));
        write_bytes(exePath, ppcBuf, sizeof(ppcBuf), 0755);

        CFBundleRef archBundle = open_cf_bundle(path);
        check_result("arch-mismatch bundle created", archBundle != NULL);
        if (archBundle) {
            CFErrorRef err = NULL;
            Boolean loaded = CFBundleLoadExecutableAndReturnError(archBundle, &err);
            check_result("arch-mismatch bundle load returns false", !loaded);

            const UniChar wantDesc3585[] = {
                'T','h','e',' ','b','u','n','d','l','e',' ', 0x201C,
                'T','e','s','t','P','l','u','g','i','n', 0x201D,
                ' ','c','o','u','l','d','n', 0x2019, 't',' ','b','e',' ',
                'l','o','a','d','e','d',' ','b','e','c','a','u','s','e',' ',
                'i','t',' ','d','o','e','s','n', 0x2019, 't',' ',
                'c','o','n','t','a','i','n',' ','a',' ','v','e','r','s','i','o','n',' ',
                'f','o','r',' ','t','h','e',' ','c','u','r','r','e','n','t',' ',
                'a','r','c','h','i','t','e','c','t','u','r','e','.'
            };
            const UniChar wantReason3585[] = {
                'T','h','e',' ','b','u','n','d','l','e',' ',
                'd','o','e','s','n', 0x2019, 't',' ',
                'c','o','n','t','a','i','n',' ','a',' ','v','e','r','s','i','o','n',' ',
                'f','o','r',' ','t','h','e',' ','c','u','r','r','e','n','t',' ',
                'a','r','c','h','i','t','e','c','t','u','r','e','.'
            };
            verify_error_strings("ArchMismatch", err, NSExecutableArchitectureMismatchError,
                                 wantDesc3585, sizeof(wantDesc3585) / sizeof(wantDesc3585[0]),
                                 wantReason3585, sizeof(wantReason3585) / sizeof(wantReason3585[0]));
            if (err) CFRelease(err);
            CFRelease(archBundle);
        }

        // 4. Non-Mach-O dummy executable -> CFBundleExecutableLoadError (3587)
        snprintf(path, sizeof(path), "%s/Damaged.bundle", root);
        create_bundle_skeleton(path, "org.darlinghq.test.damaged", "TestPlugin", "Damaged");
        snprintf(exePath, sizeof(exePath), "%s/Contents/MacOS/Damaged", path);
        const char garbage[] = "not a valid mach-o executable";
        write_bytes(exePath, garbage, sizeof(garbage) - 1, 0755);

        CFBundleRef damagedBundle = open_cf_bundle(path);
        check_result("damaged bundle created", damagedBundle != NULL);
        if (damagedBundle) {
            CFErrorRef err = NULL;
            Boolean loaded = CFBundleLoadExecutableAndReturnError(damagedBundle, &err);
            check_result("damaged bundle load returns false", !loaded);

            const UniChar wantDesc3587[] = {
                'T','h','e',' ','b','u','n','d','l','e',' ', 0x201C,
                'T','e','s','t','P','l','u','g','i','n', 0x201D,
                ' ','c','o','u','l','d','n', 0x2019, 't',' ','b','e',' ',
                'l','o','a','d','e','d',' ','b','e','c','a','u','s','e',' ',
                'i','t',' ','i','s',' ','d','a','m','a','g','e','d',' ',
                'o','r',' ','m','i','s','s','i','n','g',' ',
                'n','e','c','e','s','s','a','r','y',' ',
                'r','e','s','o','u','r','c','e','s','.'
            };
            verify_error_strings("LoadError", err, NSExecutableLoadError,
                                 wantDesc3587, sizeof(wantDesc3587) / sizeof(wantDesc3587[0]),
                                 NULL, 0);
            if (err) CFRelease(err);
            CFRelease(damagedBundle);
        }
    }

    char rmCmd[1100];
    snprintf(rmCmd, sizeof(rmCmd), "rm -rf '%s'", root);
    if (system(rmCmd) != 0) {
        fprintf(stderr, "warning: cleanup failed for %s\n", root);
    }

    printf("failures=%d\n", failures);
    return failures ? 1 : 0;
}
