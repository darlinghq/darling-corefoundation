/*
 * Copyright (C) 2026 Darling developers
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Verify CFURLGetFSRef guards non-file URLs (even with existing disk paths),
// empty POSIX paths, missing paths, valid ASCII paths, URLs that are relative to a base URL, and relative pure 3-byte UTF-8 BMP
// filenames where UTF-8 byte length equals CFStringGetMaximumSizeForEncoding().
#import <CoreFoundation/CoreFoundation.h>
#import <CoreServices/CoreServices.h>
#import <Foundation/Foundation.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures;

static void check_result(const char *label, BOOL ok) {
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    failures += !ok;
}

int main(void) {
    @autoreleasepool {
        FSRef ref;
        memset(&ref, 0, sizeof(ref));

        CFURLRef validUrl = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, CFSTR("/tmp"), kCFURLPOSIXPathStyle, true);
        if (validUrl) {
            CFRelease(validUrl);
        }

        CFURLRef httpTmpUrl = CFURLCreateWithString(kCFAllocatorDefault, CFSTR("https://example.com/tmp"), NULL);
        check_result("non-file URL with existing /tmp path returns false", httpTmpUrl != NULL && !CFURLGetFSRef(httpTmpUrl, &ref));
        if (httpTmpUrl) {
            CFRelease(httpTmpUrl);
        }

        CFURLRef emptyPosixUrl = CFURLCreateWithString(kCFAllocatorDefault, CFSTR("file://localhost"), NULL);
        check_result("file://localhost empty POSIX path returns false without crash", emptyPosixUrl != NULL && !CFURLGetFSRef(emptyPosixUrl, &ref));
        if (emptyPosixUrl) {
            CFRelease(emptyPosixUrl);
        }

        char tmpl[] = "/tmp/cfurl-fsref-guards.XXXXXX";
        if (!mkdtemp(tmpl)) {
            perror("mkdtemp");
            return 2;
        }
        NSString *dir = [NSString stringWithUTF8String:tmpl];
        NSString *missingPath = [dir stringByAppendingPathComponent:@"does-not-exist"];
        CFURLRef missingUrl = (CFURLRef)[NSURL fileURLWithPath:missingPath];
        check_result("missing file path returns false", !CFURLGetFSRef(missingUrl, &ref));

        NSString *asciiPath = [dir stringByAppendingPathComponent:@"ascii.txt"];
        [@"hello" writeToFile:asciiPath atomically:NO encoding:NSUTF8StringEncoding error:NULL];
        CFURLRef asciiUrl = (CFURLRef)[NSURL fileURLWithPath:asciiPath];
        memset(&ref, 0, sizeof(ref));
        BOOL asciiOk = CFURLGetFSRef(asciiUrl, &ref);
        check_result("valid ASCII file path succeeds", asciiOk);
        if (asciiOk) {
            CFURLRef roundtrip = CFURLCreateFromFSRef(kCFAllocatorDefault, &ref);
            check_result("ASCII FSRef roundtrip produces non-NULL URL", roundtrip != NULL);
            if (roundtrip) {
                CFRelease(roundtrip);
            }
        }

        // A URL that is relative to a base URL is the file that the two name together, wherever the working directory is
        CFURLRef baseUrl = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, (CFStringRef)dir, kCFURLPOSIXPathStyle, true);
        CFURLRef partUrl = CFURLCreateWithFileSystemPathRelativeToBase(kCFAllocatorDefault, CFSTR("ascii.txt"), kCFURLPOSIXPathStyle, false, baseUrl);
        FSRef absoluteRef;
        check_result("relative URL with a base succeeds", CFURLGetFSRef(partUrl, &ref) && CFURLGetFSRef(asciiUrl, &absoluteRef));
        check_result("relative URL with a base names the same file", FSCompareFSRefs(&ref, &absoluteRef) == noErr);
        CFRelease(partUrl);
        partUrl = CFURLCreateWithFileSystemPathRelativeToBase(kCFAllocatorDefault, CFSTR("missing.txt"), kCFURLPOSIXPathStyle, false, baseUrl);
        check_result("missing file relative to a base returns false", !CFURLGetFSRef(partUrl, &ref));
        CFRelease(partUrl);
        CFRelease(baseUrl);

        // Pure 3-byte UTF-8 BMP relative filename: length=3, max UTF-8 size=9, actual bytes=9.
        // Fails if bufferSize is len (9 -> bufferSize-1=8 in __CFStringEncodeByteStream), succeeds with len+1 (10).
        NSString *relName = @"\u65e5\u672c\u8a9e";
        NSString *utf8Path = [dir stringByAppendingPathComponent:relName];
        [@"utf8" writeToFile:utf8Path atomically:NO encoding:NSUTF8StringEncoding error:NULL];

        int origCwd = open(".", O_RDONLY);
        if (origCwd >= 0 && chdir(tmpl) == 0) {
            CFURLRef relUrl = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, (CFStringRef)relName, kCFURLPOSIXPathStyle, false);
            memset(&ref, 0, sizeof(ref));
            BOOL utf8Ok = relUrl != NULL && CFURLGetFSRef(relUrl, &ref);
            check_result("relative pure 3-byte UTF-8 filename succeeds", utf8Ok);
            if (utf8Ok) {
                CFURLRef roundtrip = CFURLCreateFromFSRef(kCFAllocatorDefault, &ref);
                NSString *roundtripPath = roundtrip ? [(NSURL *)roundtrip path] : nil;
                check_result("relative 3-byte UTF-8 FSRef roundtrip matches filename",
                             roundtripPath != nil && [[roundtripPath lastPathComponent] isEqualToString:relName]);
                if (roundtrip) {
                    CFRelease(roundtrip);
                }
            }
            if (relUrl) {
                CFRelease(relUrl);
            }
            fchdir(origCwd);
        } else {
            check_result("chdir to temp dir for relative UTF-8 test", NO);
        }
        if (origCwd >= 0) {
            close(origCwd);
        }

        [[NSFileManager defaultManager] removeItemAtPath:dir error:NULL];
    }
    printf(failures ? "FAILED\n" : "OK\n");
    return failures ? 1 : 0;
}
