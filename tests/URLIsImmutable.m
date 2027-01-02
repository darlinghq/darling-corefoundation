// Copyright (C) 2027 Lubos Dolezel
// CFLAGS: -framework Foundation -fobjc-arc
// NSURLIsUserImmutableKey and NSURLIsSystemImmutableKey are the UF_IMMUTABLE and SF_IMMUTABLE flags of st_flags,
// not the permissions; NSURLIsHiddenKey is set beside them.
//
// Observed on macOS 10.14.4 and 26.7.3 (black-box, the same on both), for a normal user:
//  - a file without write permission is not immutable;
//  - setting the user key sets or clears UF_IMMUTABLE and keeps the other flags; a number counts as a boolean;
//  - setting the system key succeeds and changes nothing;
//  - hiding an immutable file works;
//  - another user's file: setting fails with NSFileWriteNoPermissionError, unless nothing would change;
//  - a missing file: NSFileNoSuchFileError.
// This test passes unchanged on both.
#import <Foundation/Foundation.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;

static void expect(const char *label, BOOL ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    failures += !ok;
}

static unsigned flagsOf(NSString *path)
{
    struct stat info;
    return lstat([path fileSystemRepresentation], &info) == 0 ? info.st_flags : 0;
}

static BOOL get(NSString *path, NSURLResourceKey key)
{
    NSNumber *value = nil;
    [[NSURL fileURLWithPath: path] getResourceValue: &value forKey: key error: NULL];
    return [value boolValue];
}

static BOOL set(NSString *path, NSURLResourceKey key, id value, NSError **error)
{
    return [[NSURL fileURLWithPath: path] setResourceValue: value forKey: key error: error];
}

int main(void)
{
    @autoreleasepool {
        char name[] = "/tmp/darling-immutable.XXXXXX";
        if (mkdtemp(name) == NULL) {
            perror("mkdtemp");
            return 1;
        }
        NSString *dir = [NSString stringWithUTF8String: name];
        NSFileManager *manager = [NSFileManager defaultManager];
        NSString *file = [dir stringByAppendingPathComponent: @"file"];
        [[NSData data] writeToFile: file atomically: NO];
        const char *path = [file fileSystemRepresentation];

        expect("a plain file is not immutable",
               !get(file, NSURLIsUserImmutableKey) && !get(file, NSURLIsSystemImmutableKey));
        chmod(path, 0444);
        expect("a read-only file is not immutable",
               !get(file, NSURLIsUserImmutableKey) && !get(file, NSURLIsSystemImmutableKey));
        chmod(path, 0644);

        chflags(path, UF_IMMUTABLE);
        expect("UF_IMMUTABLE reads as user immutable", get(file, NSURLIsUserImmutableKey));
        expect("UF_IMMUTABLE is not system immutable", !get(file, NSURLIsSystemImmutableKey));
        chflags(path, UF_NODUMP);

        NSError *error = nil;
        expect("set user immutable", set(file, NSURLIsUserImmutableKey, @YES, &error));
        expect("it sets UF_IMMUTABLE and keeps UF_NODUMP", flagsOf(file) == (UF_IMMUTABLE | UF_NODUMP));
        expect("and reads back", get(file, NSURLIsUserImmutableKey));
        struct stat info;
        expect("the permissions stay", stat(path, &info) == 0 && (info.st_mode & 0777) == 0644);
        expect("setting it again succeeds", set(file, NSURLIsUserImmutableKey, @YES, &error));
        expect("an immutable file can be hidden", set(file, NSURLIsHiddenKey, @YES, &error) && get(file, NSURLIsHiddenKey));
        expect("clear user immutable", set(file, NSURLIsUserImmutableKey, @NO, &error));
        expect("UF_IMMUTABLE is gone", !(flagsOf(file) & UF_IMMUTABLE) && !get(file, NSURLIsUserImmutableKey));
        expect("and UF_NODUMP stays", (flagsOf(file) & UF_NODUMP) != 0);
        chflags(path, 0);

        expect("a number counts as a boolean", set(file, NSURLIsUserImmutableKey, @1, &error)
               && (flagsOf(file) & UF_IMMUTABLE));
        chflags(path, 0);

        if (geteuid() != 0) {
            expect("set system immutable succeeds", set(file, NSURLIsSystemImmutableKey, @YES, &error));
            expect("and changes nothing", flagsOf(file) == 0 && !get(file, NSURLIsSystemImmutableKey));
        }

        NSString *folder = [dir stringByAppendingPathComponent: @"folder"];
        [manager createDirectoryAtPath: folder withIntermediateDirectories: NO attributes: nil error: NULL];
        expect("a folder takes the flag", set(folder, NSURLIsUserImmutableKey, @YES, &error)
               && get(folder, NSURLIsUserImmutableKey));
        expect("and loses it", set(folder, NSURLIsUserImmutableKey, @NO, &error) && flagsOf(folder) == 0);

        error = nil;
        expect("a missing file", !set([dir stringByAppendingPathComponent: @"none"], NSURLIsUserImmutableKey, @YES, &error)
               && [error.domain isEqualToString: NSCocoaErrorDomain] && error.code == NSFileNoSuchFileError);

        struct stat other;
        if (geteuid() != 0 && stat("/bin/ls", &other) == 0 && other.st_uid != geteuid()) {
            expect("another user's file, nothing to change", set(@"/bin/ls", NSURLIsUserImmutableKey, @NO, &error));
            error = nil;
            expect("another user's file", !set(@"/bin/ls", NSURLIsUserImmutableKey, @YES, &error)
                   && [error.domain isEqualToString: NSCocoaErrorDomain] && error.code == NSFileWriteNoPermissionError);
        }

        [manager removeItemAtPath: dir error: NULL];
    }
    return failures != 0;
}
