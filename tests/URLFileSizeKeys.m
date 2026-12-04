/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// The size resource keys of a file URL. macOS 26.7.3 and 10.14.4 answer all four for a regular file and answer
// "no value" (success, nil) for a directory.
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int failures;

static void check_result(const char *label, BOOL ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    failures += !ok;
}

static BOOL value(NSURL *url, NSString *key, id *out)
{
    id v = nil;
    NSError *error = nil;
    BOOL ok = [url getResourceValue:&v forKey:key error:&error];
    *out = v;
    return ok;
}

int main(void)
{
    @autoreleasepool
    {
        char tmpl[] = "/tmp/url-size-keys.XXXXXX";
        if (!mkdtemp(tmpl))
        {
            perror("mkdtemp");
            return 2;
        }
        NSString *dir = [NSString stringWithUTF8String:tmpl];
        NSString *path = [dir stringByAppendingPathComponent:@"f"];
        [[NSMutableData dataWithLength:5000] writeToFile:path atomically:NO];
        NSURL *file = [NSURL fileURLWithPath:path];
        NSURL *folder = [NSURL fileURLWithPath:dir];

        id v;
        check_result("file size is 5000", value(file, NSURLFileSizeKey, &v) && [v isEqual:@5000]);
        check_result("total file size is 5000", value(file, NSURLTotalFileSizeKey, &v) && [v isEqual:@5000]);
        BOOL ok = value(file, NSURLFileAllocatedSizeKey, &v);
        check_result("allocated size covers the contents", ok && [v isKindOfClass:[NSNumber class]] && [v unsignedLongLongValue] >= 5000);
        ok = value(file, NSURLTotalFileAllocatedSizeKey, &v);
        check_result("total allocated size covers the contents", ok && [v isKindOfClass:[NSNumber class]] && [v unsignedLongLongValue] >= 5000);

        NSDictionary *both = [file resourceValuesForKeys:@[NSURLFileSizeKey, NSURLTotalFileSizeKey] error:NULL];
        check_result("resourceValuesForKeys: returns both sizes", [both count] == 2);

        NSString *keys[] = {NSURLFileSizeKey, NSURLTotalFileSizeKey, NSURLFileAllocatedSizeKey, NSURLTotalFileAllocatedSizeKey};
        BOOL dirOk = YES;
        for (int i = 0; i < 4; i++)
            dirOk = dirOk && value(folder, keys[i], &v) && v == nil;
        check_result("directory: every size key succeeds with no value", dirOk);
        NSDictionary *none = [folder resourceValuesForKeys:@[NSURLFileSizeKey, NSURLTotalFileSizeKey] error:NULL];
        check_result("directory: resourceValuesForKeys: has no size entries", [none count] == 0);

        NSError *error = nil;
        v = (id)1;
        NSURL *missing = [NSURL fileURLWithPath:[dir stringByAppendingPathComponent:@"missing"]];
        ok = [missing getResourceValue:&v forKey:NSURLFileSizeKey error:&error];
        check_result("missing file: fails with NSFileReadNoSuchFileError", !ok && [error code] == NSFileReadNoSuchFileError);

        unlink([path fileSystemRepresentation]);
        rmdir(tmpl);
    }
    printf(failures ? "FAILED %d\n" : "ALL PASSED\n", failures);
    return failures != 0;
}
