#import <CoreServices/CoreServices.h>
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures = 0;

static void check_result(const char *label, BOOL ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    if (!ok)
        failures++;
}

static void check_roundtrip(const char *label, NSString *path, BOOL expectedDir, NSString *expectedBasename)
{
    FSRef ref;
    OSStatus status = FSPathMakeRefWithOptions(
        (const UInt8 *)[path fileSystemRepresentation],
        kFSPathMakeRefDoNotFollowLeafSymlink,
        &ref,
        NULL);
    if (status != noErr)
    {
        printf("FAIL %s (FSPathMakeRefWithOptions failed: %d)\n", label, (int)status);
        failures++;
        return;
    }

    CFURLRef outURL = CFURLCreateFromFSRef(kCFAllocatorDefault, &ref);
    if (outURL == NULL)
    {
        printf("FAIL %s (CFURLCreateFromFSRef returned NULL)\n", label);
        failures++;
        return;
    }

    Boolean isDir = CFURLHasDirectoryPath(outURL);
    char buf[4096] = { 0 };
    Boolean gotPath = CFURLGetFileSystemRepresentation(outURL, true, (UInt8 *)buf, sizeof(buf) - 1);
    NSString *outStr = gotPath ? [NSString stringWithUTF8String:buf] : @"";
    BOOL nameOk = [outStr.lastPathComponent isEqualToString:expectedBasename];
    BOOL ok = (isDir == (Boolean)expectedDir) && gotPath && nameOk;

    printf("%s %s (isDir=%d expected=%d path=%s)\n",
        ok ? "PASS" : "FAIL",
        label,
        (int)isDir,
        (int)expectedDir,
        buf);
    if (!ok)
        failures++;

    CFRelease(outURL);
}

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    @autoreleasepool
    {
        char tmpl[] = "/tmp/cfurl-fsref-XXXXXX";
        if (mkdtemp(tmpl) == NULL)
        {
            perror("mkdtemp");
            return 2;
        }
        NSString *root = [NSString stringWithUTF8String:tmpl];
        NSFileManager *fm = [NSFileManager defaultManager];

        NSString *dirPath = [root stringByAppendingPathComponent:@"subdir"];
        [fm createDirectoryAtPath:dirPath withIntermediateDirectories:YES attributes:nil error:nil];

        NSString *filePath = [root stringByAppendingPathComponent:@"plain.txt"];
        [@"hello\n" writeToFile:filePath atomically:NO encoding:NSUTF8StringEncoding error:nil];

        NSString *linkToFile = [root stringByAppendingPathComponent:@"link-to-file"];
        symlink([filePath fileSystemRepresentation], [linkToFile fileSystemRepresentation]);

        NSString *linkToDir = [root stringByAppendingPathComponent:@"link-to-dir"];
        symlink([dirPath fileSystemRepresentation], [linkToDir fileSystemRepresentation]);

        NSString *danglingLink = [root stringByAppendingPathComponent:@"dangling-link"];
        symlink([[root stringByAppendingPathComponent:@"missing-target"] fileSystemRepresentation], [danglingLink fileSystemRepresentation]);

        NSString *stalePath = [root stringByAppendingPathComponent:@"stale.txt"];
        [@"bye\n" writeToFile:stalePath atomically:NO encoding:NSUTF8StringEncoding error:nil];

        check_roundtrip("directory sets directory path", dirPath, YES, @"subdir");
        check_roundtrip("regular file does not set directory path", filePath, NO, @"plain.txt");
        check_roundtrip("symlink to file preserves non-directory leaf", linkToFile, NO, @"link-to-file");
        check_roundtrip("symlink to directory preserves non-directory leaf", linkToDir, NO, @"link-to-dir");
        // Darling-specific: Darling's FSPathMakeRefWithOptions(..., kFSPathMakeRefDoNotFollowLeafSymlink)
        // creates an FSRef for dangling symlinks, whereas macOS Carbon may return fnfErr.
        check_roundtrip("dangling symlink preserves non-directory leaf", danglingLink, NO, @"dangling-link");

        check_result("NULL FSRef returns NULL", CFURLCreateFromFSRef(kCFAllocatorDefault, NULL) == NULL);

        FSRef staleRef;
        if (CFURLGetFSRef((__bridge CFURLRef)[NSURL fileURLWithPath:stalePath], &staleRef))
        {
            [fm removeItemAtPath:stalePath error:nil];
            check_result("deleted/stale FSRef returns NULL", CFURLCreateFromFSRef(kCFAllocatorDefault, &staleRef) == NULL);
        }
        else
        {
            check_result("CFURLGetFSRef for stalePath", NO);
        }

        [fm removeItemAtPath:root error:nil];
    }
    return failures != 0;
}
