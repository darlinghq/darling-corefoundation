/* Copyright (C) 2026 Lubos Dolezel. */
#import <Foundation/NSArray.h>
#import <Foundation/NSError.h>
#import <Foundation/NSFileManager.h>
#import <Foundation/NSString.h>
#import <Foundation/NSValue.h>
#import <Foundation/NSURL.h>
#include <dirent.h>
#include <stdio.h>
#include <string.h>

// The root is a mounted filesystem that reports DT_UNKNOWN. Its direct child
// argv[2] contains the descendant named in argv[3].
int main(int argc, char **argv)
{
    if (argc != 4)
        return 2;

    @autoreleasepool {
        DIR *directory = opendir(argv[1]);
        if (!directory)
            return 3;
        BOOL unknownType = NO;
        struct dirent *entry;
        while ((entry = readdir(directory)) != NULL) {
            if (strcmp(entry->d_name, argv[2]) == 0) {
                unknownType = entry->d_type == DT_UNKNOWN;
                break;
            }
        }
        closedir(directory);
        if (!unknownType)
            return 4;

        NSURL *root = [NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[1]] isDirectory:YES];
        NSString *name = [NSString stringWithUTF8String:argv[3]];
        NSDirectoryEnumerator *enumerator = [[NSFileManager defaultManager] enumeratorAtURL:root
            includingPropertiesForKeys:@[NSURLIsDirectoryKey] options:(NSDirectoryEnumerationSkipsPackageDescendants |
                NSDirectoryEnumerationSkipsHiddenFiles) errorHandler:nil];
        for (NSURL *url in enumerator) {
            if (![url.lastPathComponent isEqualToString:name])
                continue;
            NSNumber *isDirectory = nil;
            if (![url getResourceValue:&isDirectory forKey:NSURLIsDirectoryKey error:NULL] ||
                !isDirectory.boolValue || !url.hasDirectoryPath)
                return 5;
            printf("Found directory %s below an entry with unknown type\n", argv[3]);
            return 0;
        }
        return 6;
    }
}
