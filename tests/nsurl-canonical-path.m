// Copyright (C) 2026 Lubos Dolezel

#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(condition) do { \
    if (!(condition)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); failures++; } \
} while (0)

static void CheckCanonicalPath(NSString *path, NSString *expected)
{
    id value = nil;
    NSError *error = nil;
    CHECK([[NSURL fileURLWithPath:path] getResourceValue:&value forKey:NSURLCanonicalPathKey error:&error]);
    CHECK([value isEqualToString:expected]);
    CHECK(error == nil);
}

int main(void)
{
    @autoreleasepool {
        char scratch[] = "/tmp/nsurl-canonical.XXXXXX";
        if (!mkdtemp(scratch))
            return 2;

        NSFileManager *manager = [NSFileManager defaultManager];
        NSString *dir = [manager stringWithFileSystemRepresentation:scratch length:strlen(scratch)];
        char *rootPath = realpath(scratch, NULL);
        if (!rootPath) {
            rmdir(scratch);
            return 2;
        }
        NSString *resolved = [manager stringWithFileSystemRepresentation:rootPath length:strlen(rootPath)];
        free(rootPath);
        NSString *tree = [dir stringByAppendingPathComponent:@"tree"];
        NSString *file = [tree stringByAppendingPathComponent:@"file"];
        NSString *link = [dir stringByAppendingPathComponent:@"link"];
        NSString *missing = [dir stringByAppendingPathComponent:@"missing"];
        NSString *dangling = [dir stringByAppendingPathComponent:@"dangling"];
        CHECK([manager createDirectoryAtPath:tree withIntermediateDirectories:NO attributes:nil error:NULL]);
        CHECK([manager createFileAtPath:file contents:[NSData data] attributes:nil]);
        CHECK([manager createSymbolicLinkAtPath:link withDestinationPath:tree error:NULL]);
        CHECK([manager createSymbolicLinkAtPath:dangling withDestinationPath:missing error:NULL]);

        CheckCanonicalPath(file, [resolved stringByAppendingPathComponent:@"tree/file"]);
        CheckCanonicalPath([tree stringByAppendingString:@"/"], [resolved stringByAppendingPathComponent:@"tree"]);
        CheckCanonicalPath(link, [resolved stringByAppendingPathComponent:@"link"]);
        CheckCanonicalPath([link stringByAppendingPathComponent:@"file"], [resolved stringByAppendingPathComponent:@"tree/file"]);
        CheckCanonicalPath(dangling, [resolved stringByAppendingPathComponent:@"dangling"]);

        id value = nil;
        NSError *error = nil;
        CHECK(![[NSURL fileURLWithPath:missing] getResourceValue:&value forKey:NSURLCanonicalPathKey error:&error]);
        CHECK(value == nil);
        CHECK([[error domain] isEqualToString:NSCocoaErrorDomain] && [error code] == 260);

        error = nil;
        CHECK([[NSURL URLWithString:@"https://example.invalid/path"] getResourceValue:&value forKey:NSURLCanonicalPathKey error:&error]);
        CHECK(value == nil && error == nil);
        CHECK([manager removeItemAtPath:dir error:NULL]);
    }
    if (!failures)
        puts("NSURL canonical path passed");
    return failures != 0;
}
