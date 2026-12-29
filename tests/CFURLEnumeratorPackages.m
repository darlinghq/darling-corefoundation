// Copyright (C) 2026 Lubos Dolezel
//
// Skipping the contents of packages while a tree is enumerated: a directory is a package by its name extension, by the
// Finder's bundle bit, or by Contents/PkgInfo inside, each time it is met. A directory that cannot be read is
// reported to the error handler and the enumeration goes on.
// The argument is the directory to work in (/tmp without one).
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

static int failures;

static void expect(NSString *what, id got, id wanted)
{
    BOOL ok = [got isEqual:wanted];
    printf("%s %s\n", ok ? "PASS" : "FAIL", [what UTF8String]);
    if (!ok)
        printf("  got    %s\n  wanted %s\n", [[got description] UTF8String], [[wanted description] UTF8String]);
    failures += !ok;
}

static void makeDirectory(NSString *root, NSString *name, BOOL bundleBit, NSUInteger pkgInfoSize)
{
    NSFileManager *fm = [NSFileManager defaultManager];
    NSString *path = [root stringByAppendingPathComponent:name];
    [fm createDirectoryAtPath:path withIntermediateDirectories:YES attributes:nil error:NULL];
    [[NSData data] writeToFile:[path stringByAppendingPathComponent:@"in"] atomically:NO];
    if (bundleBit) {
        unsigned char info[32] = { 0 };
        info[8] = 0x20;
        if (setxattr([path fileSystemRepresentation], XATTR_FINDERINFO_NAME, info, sizeof info, 0, 0) != 0)
            perror("setxattr");
    }
    if (pkgInfoSize != 0) {
        [fm createDirectoryAtPath:[path stringByAppendingPathComponent:@"Contents"] withIntermediateDirectories:YES attributes:nil error:NULL];
        [[NSMutableData dataWithLength:pkgInfoSize] writeToFile:[path stringByAppendingPathComponent:@"Contents/PkgInfo"] atomically:NO];
    }
}

static NSArray *enumerate(NSString *root, NSArray *keys, NSDirectoryEnumerationOptions options, NSMutableArray *errors)
{
    NSMutableArray *names = [NSMutableArray array];
    NSString *prefix = [[[[NSURL fileURLWithPath:root] URLByResolvingSymlinksInPath] path] stringByAppendingString:@"/"];
    NSDirectoryEnumerator *e = [[NSFileManager defaultManager] enumeratorAtURL:[NSURL fileURLWithPath:root] includingPropertiesForKeys:keys
        options:options errorHandler:^BOOL(NSURL *url, NSError *error) {
            [errors addObject:[NSString stringWithFormat:@"%@ %ld", [url lastPathComponent], (long)[error code]]];
            return YES;
        }];
    for (NSURL *url in e) {
        NSString *path = [url path];
        if ([path hasPrefix:@"/private/"])
            path = [path substringFromIndex:8];
        NSString *start = [prefix hasPrefix:@"/private/"] ? [prefix substringFromIndex:8] : prefix;
        [names addObject:[path hasPrefix:start] ? [path substringFromIndex:[start length]] : path];
    }
    [names sortUsingSelector:@selector(compare:)];
    return names;
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        char name[1024];
        snprintf(name, sizeof name, "%s/enumpack.XXXXXX", argc > 1 ? argv[1] : "/tmp");
        NSString *root = [NSString stringWithUTF8String:mkdtemp(name)];
        makeDirectory(root, @"one.app", NO, 0);
        makeDirectory(root, @"sub/two.APP", NO, 0);
        makeDirectory(root, @"sub/three.app", NO, 0);
        makeDirectory(root, @"plain", NO, 0);
        makeDirectory(root, @"plain/v1.2", NO, 0);
        makeDirectory(root, @"sub/v1.2", NO, 0);
        makeDirectory(root, @".app", NO, 0);
        makeDirectory(root, @"dot.", NO, 0);
        makeDirectory(root, @"bit", YES, 0);
        makeDirectory(root, @"bit.v", YES, 0);
        makeDirectory(root, @"info.vdunk", NO, 8);
        makeDirectory(root, @"short.vdunk", NO, 7);

        NSArray *skipped = @[ @".app", @".app/in", @"bit", @"bit.v", @"dot.", @"dot./in", @"info.vdunk", @"one.app", @"plain", @"plain/in",
            @"plain/v1.2", @"plain/v1.2/in", @"short.vdunk", @"short.vdunk/Contents", @"short.vdunk/Contents/PkgInfo", @"short.vdunk/in",
            @"sub", @"sub/three.app", @"sub/two.APP", @"sub/v1.2", @"sub/v1.2/in" ];
        NSMutableArray *errors = [NSMutableArray array];
        NSDirectoryEnumerationOptions skip = NSDirectoryEnumerationSkipsPackageDescendants;
        expect(@"without keys", enumerate(root, nil, skip, errors), skipped);
        expect(@"with NSURLIsDirectoryKey", enumerate(root, @[ NSURLIsDirectoryKey ], skip, errors), skipped);
        expect(@"with NSURLIsPackageKey", enumerate(root, @[ NSURLIsPackageKey ], skip, errors), skipped);
        expect(@"everything", @([enumerate(root, nil, 0, errors) count]), @29);
        expect(@"no errors", errors, @[]);

        if (geteuid() != 0 || access("/Volumes/SystemRoot", F_OK) == 0) {
            NSString *closed = [root stringByAppendingPathComponent:@"plain"];
            chmod([closed fileSystemRepresentation], 0);
            NSPredicate *outside = [NSPredicate predicateWithFormat:@"NOT SELF BEGINSWITH 'plain/'"];
            expect(@"a directory that cannot be read", enumerate(root, nil, skip, errors), [skipped filteredArrayUsingPredicate:outside]);
            expect(@"its error", errors, @[ @"plain 257" ]);
            chmod([closed fileSystemRepresentation], 0755);
        }
        [[NSFileManager defaultManager] removeItemAtPath:root error:NULL];
        printf("%d failures\n", failures);
    }
    return failures != 0;
}
