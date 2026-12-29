// Copyright (C) 2026 Lubos Dolezel
//
// The kind of an item is part of its directory entry: enumerating with one of the keys NSURLIsDirectoryKey,
// NSURLIsRegularFileKey and NSURLIsSymbolicLinkKey puts it into the resource values of the returned URLs, where it
// stays readable when the item is removed. The values agree with lstat, also next to other keys. A big directory and
// a deep tree are returned completely.
// The expected results were observed on Mac OS X 10.14.4, where the program runs unchanged. The argument is the directory
// to work in (/tmp without one), for example on a file system whose directory entries have no type.
#import <Foundation/Foundation.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;
#define CHECK(cond, what) do { int ok_ = !!(cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); failures += !ok_; } while (0)

static const char *parent = "/tmp";

static NSString *makeRoot(void)
{
    char name[1024];
    snprintf(name, sizeof name, "%s/enumtypes.XXXXXX", parent);
    return [NSString stringWithUTF8String:mkdtemp(name)];
}

static NSString *below(NSString *dir, NSString *name)
{
    return [dir stringByAppendingPathComponent:name];
}

static void touch(NSString *path, int bytes)
{
    FILE *f = fopen([path fileSystemRepresentation], "w");
    while (bytes-- > 0)
        fputc('x', f);
    fclose(f);
}

static int value(NSURL *url, NSString *key)
{
    NSNumber *n = nil;
    if (![url getResourceValue:&n forKey:key error:NULL] || n == nil)
        return -1;
    return [n boolValue];
}

static void checkTypes(NSArray *keys, const char *what)
{
    NSFileManager *fm = [NSFileManager defaultManager];
    NSString *root = makeRoot();
    touch(below(root, @"file"), 5);
    touch(below(root, @"tool.app"), 0);
    mkdir([below(root, @"dir") fileSystemRepresentation], 0755);
    mkdir([below(root, @"pack.app") fileSystemRepresentation], 0755);
    touch(below(root, @"pack.app/inside"), 0);
    mkfifo([below(root, @"pipe") fileSystemRepresentation], 0644);
    symlink("dir", [below(root, @"link") fileSystemRepresentation]);
    symlink("nothing", [below(root, @"dangling") fileSystemRepresentation]);

    int seen = 0, right = 1;
    for (NSURL *url in [fm enumeratorAtURL:[NSURL fileURLWithPath:root isDirectory:YES] includingPropertiesForKeys:keys
            options:NSDirectoryEnumerationSkipsPackageDescendants errorHandler:nil]) {
        struct stat st;
        seen++;
        if (lstat([[url path] fileSystemRepresentation], &st) != 0
            || value(url, NSURLIsDirectoryKey) != !!S_ISDIR(st.st_mode)
            || value(url, NSURLIsRegularFileKey) != !!S_ISREG(st.st_mode)
            || value(url, NSURLIsSymbolicLinkKey) != !!S_ISLNK(st.st_mode)
            || value(url, NSURLIsPackageKey) != [[url lastPathComponent] isEqualToString:@"pack.app"]) {
            printf("wrong values: %s\n", [[url lastPathComponent] UTF8String]);
            right = 0;
        }
        if (S_ISREG(st.st_mode)) {
            NSNumber *size = nil;
            [url getResourceValue:&size forKey:NSURLFileSizeKey error:NULL];
            if ([size longLongValue] != st.st_size)
                right = 0;
        }
    }
    CHECK(seen == 7 && right, what);
    [fm removeItemAtPath:root error:NULL];
}

// Every entry of a directory of the system: devices, mount points and links.
static void checkSystemDirectory(NSString *path)
{
    NSArray *keys = [NSArray arrayWithObjects:NSURLIsDirectoryKey, NSURLIsRegularFileKey, NSURLIsSymbolicLinkKey, nil];
    int seen = 0, wrong = 0;
    for (NSURL *url in [[NSFileManager defaultManager] enumeratorAtURL:[NSURL fileURLWithPath:path isDirectory:YES]
            includingPropertiesForKeys:keys options:NSDirectoryEnumerationSkipsSubdirectoryDescendants errorHandler:nil]) {
        struct stat st;
        if (lstat([[url path] fileSystemRepresentation], &st) != 0)
            continue;
        seen++;
        if (value(url, NSURLIsDirectoryKey) != !!S_ISDIR(st.st_mode)
            || value(url, NSURLIsRegularFileKey) != !!S_ISREG(st.st_mode)
            || value(url, NSURLIsSymbolicLinkKey) != !!S_ISLNK(st.st_mode)) {
            printf("wrong values: %s\n", [[url path] fileSystemRepresentation]);
            wrong++;
        }
    }
    CHECK(seen > 0 && wrong == 0, [[@"the entries of " stringByAppendingString:path] UTF8String]);
}

int main(int argc, char **argv)
{
    if (argc > 1)
        parent = argv[1];
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    NSFileManager *fm = [NSFileManager defaultManager];

    checkTypes(nil, "types without keys");
    checkTypes([NSArray arrayWithObject:NSURLIsDirectoryKey], "types with one key");
    checkTypes([NSArray arrayWithObjects:NSURLIsDirectoryKey, NSURLIsRegularFileKey, NSURLIsSymbolicLinkKey, nil], "types with the three type keys");
    checkTypes([NSArray arrayWithObjects:NSURLIsPackageKey, NSURLFileSizeKey, NSURLIsRegularFileKey, NSURLContentModificationDateKey, nil], "types next to other keys");

    checkSystemDirectory(@"/");
    checkSystemDirectory(@"/dev");
    checkSystemDirectory(@"/Volumes");

    // Quirk: an item that goes away after its directory was read.
    NSString *root = makeRoot();
    touch(below(root, @"a"), 1);
    touch(below(root, @"b"), 1);
    __block int errors = 0;
    NSDirectoryEnumerator *e = [fm enumeratorAtURL:[NSURL fileURLWithPath:root isDirectory:YES]
        includingPropertiesForKeys:[NSArray arrayWithObject:NSURLIsDirectoryKey] options:0
        errorHandler:^BOOL(NSURL *url, NSError *error) { errors++; return YES; }];
    NSURL *first = [e nextObject];
    NSString *other = [[first lastPathComponent] isEqualToString:@"a"] ? @"b" : @"a";
    unlink([below(root, other) fileSystemRepresentation]);
    NSURL *second = [e nextObject];
    CHECK(errors == 0 && [[second lastPathComponent] isEqualToString:other], "a removed item is still returned");
    CHECK(second != nil && value(second, NSURLIsRegularFileKey) == 1 && value(second, NSURLIsDirectoryKey) == 0, "and its kind is known");
    [second removeAllCachedResourceValues];
    CHECK(second != nil && value(second, NSURLIsRegularFileKey) == -1, "until the cached values are removed");
    [fm removeItemAtPath:root error:NULL];

    // More entries than fit at first, and more levels.
    root = makeRoot();
    int i;
    for (i = 0; i < 300; i++)
        touch(below(root, [NSString stringWithFormat:@"f%03d", (i * 7) % 300]), 0);
    NSString *deep = root;
    for (i = 0; i < 40; i++) {
        deep = below(deep, @"z");
        mkdir([deep fileSystemRepresentation], 0755);
    }
    touch(below(deep, @"end"), 0);
    NSMutableArray *names = [NSMutableArray array];
    NSUInteger deepest = 0;
    e = [fm enumeratorAtURL:[NSURL fileURLWithPath:root isDirectory:YES] includingPropertiesForKeys:nil options:0 errorHandler:nil];
    for (NSURL *url in e) {
        [names addObject:[url lastPathComponent]];
        if ([e level] > deepest)
            deepest = [e level];
    }
    int found = [names count] == 341;
    for (i = 0; found && i < 300; i++)
        found = [names containsObject:[NSString stringWithFormat:@"f%03d", i]];
    CHECK(found, "300 files and 40 levels");
    CHECK([names containsObject:@"end"] && deepest == 41, "the deepest item");
    [fm removeItemAtPath:root error:NULL];

    // Which directories are entered when packages are skipped: not one that is a package by its type or by the PkgInfo in
    // it, but one with something else in Contents. The same with the package key asked for.
    int withKey;
    for (withKey = 0; withKey < 2; withKey++) {
        root = makeRoot();
        [fm createDirectoryAtPath:below(root, @"byType.app/Contents") withIntermediateDirectories:YES attributes:nil error:NULL];
        [fm createDirectoryAtPath:below(root, @"byInfo.vdunk/Contents") withIntermediateDirectories:YES attributes:nil error:NULL];
        touch(below(root, @"byInfo.vdunk/Contents/PkgInfo"), 8);
        [fm createDirectoryAtPath:below(root, @"folder.vdunk/Contents") withIntermediateDirectories:YES attributes:nil error:NULL];
        touch(below(root, @"folder.vdunk/Contents/PkgInfo"), 7);
        [fm createDirectoryAtPath:below(root, @"empty.vdunk") withIntermediateDirectories:YES attributes:nil error:NULL];
        names = [NSMutableArray array];
        for (NSURL *url in [fm enumeratorAtURL:[NSURL fileURLWithPath:root isDirectory:YES]
                includingPropertiesForKeys:withKey ? [NSArray arrayWithObject:NSURLIsPackageKey] : nil
                options:NSDirectoryEnumerationSkipsPackageDescendants errorHandler:nil])
            [names addObject:[[[url path] pathComponents] lastObject]];
        CHECK([names count] == 6 && [names containsObject:@"PkgInfo"] && [names containsObject:@"byInfo.vdunk"]
            && [names containsObject:@"byType.app"], withKey ? "packages are not entered, with the package key" : "packages are not entered");
        [fm removeItemAtPath:root error:NULL];
    }

    // Several keys of an item that is not there.
    NSError *error = nil;
    NSDictionary *values = [[NSURL fileURLWithPath:below(root, @"gone")] resourceValuesForKeys:
        [NSArray arrayWithObjects:NSURLFileSizeKey, NSURLIsDirectoryKey, nil] error:&error];
    CHECK(values == nil && [error code] == NSFileReadNoSuchFileError, "a missing item is an error");

    printf(failures ? "FAILED (%d)\n" : "PASSED\n", failures);
    [pool drain];
    return failures != 0;
}
