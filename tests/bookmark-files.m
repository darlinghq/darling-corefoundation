// Bookmark files (alias files): CFURLWriteBookmarkDataToFile, CFURLCreateBookmarkDataFromFile, +[NSURL
// URLByResolvingAliasFileAtURL:], NSURLIsAliasFileKey and the type of an alias file, from the CFURL and NSURL
// references. The error codes, the Finder info written (type 'alis' or 'fdrp', creator 'MACS', the alias flag) and
// replacing an existing file are what macOS 26.7.3 does (black-box observation).
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static BOOL finderInfoIs(NSString *path, const char *typeAndCreator)
{
    unsigned char info[32] = { 0 };
    return getxattr([path fileSystemRepresentation], "com.apple.FinderInfo", info, sizeof info, 0, XATTR_NOFOLLOW) == 32
        && memcmp(info, typeAndCreator, 8) == 0 && (info[8] & 0x80) != 0;
}

static BOOL write_(NSData *data, NSString *path, NSInteger *code)
{
    CFErrorRef error = NULL;
    Boolean ok = CFURLWriteBookmarkDataToFile((CFDataRef)data, (CFURLRef)[NSURL fileURLWithPath: path], 0, &error);
    *code = error != NULL ? CFErrorGetCode(error) : 0;
    if (error != NULL)
        CFRelease(error);
    return ok;
}

static NSData *read_(NSString *path, NSInteger *code)
{
    CFErrorRef error = NULL;
    CFDataRef data = CFURLCreateBookmarkDataFromFile(NULL, (CFURLRef)[NSURL fileURLWithPath: path], &error);
    *code = error != NULL ? CFErrorGetCode(error) : 0;
    if (error != NULL)
        CFRelease(error);
    return [(NSData *)data autorelease];
}

int main(void)
{
    @autoreleasepool {
        char template[] = "/tmp/cfbookmarkfile.XXXXXX";
        if (mkdtemp(template) == NULL)
            return 2;
        NSFileManager *fm = [NSFileManager defaultManager];
        NSString *dir = [NSString stringWithUTF8String: template];
        NSString *file = [dir stringByAppendingPathComponent: @"t.txt"];
        NSString *folder = [dir stringByAppendingPathComponent: @"dir"];
        [@"hello" writeToFile: file atomically: NO encoding: NSUTF8StringEncoding error: NULL];
        [fm createDirectoryAtPath: folder withIntermediateDirectories: NO attributes: nil error: NULL];
        NSURL *fileURL = [NSURL fileURLWithPath: file];
        NSData *data = [fileURL bookmarkDataWithOptions: NSURLBookmarkCreationSuitableForBookmarkFile
                         includingResourceValuesForKeys: nil relativeToURL: nil error: NULL];
        NSData *plain = [fileURL bookmarkDataWithOptions: 0 includingResourceValuesForKeys: nil relativeToURL: nil error: NULL];
        CHECK(data != nil && plain != nil);
        NSInteger code = 0;

        NSString *alias = [dir stringByAppendingPathComponent: @"t.txt alias"];
        CHECK(write_(data, alias, &code) && code == 0);
        CHECK(finderInfoIs(alias, "alisMACS"));
        CHECK([read_(alias, &code) isEqual: data] && code == 0);
        NSURL *aliasURL = [NSURL fileURLWithPath: alias];
        NSNumber *isAlias = nil, *isRegular = nil;
        NSString *type = nil;
        [aliasURL getResourceValue: &isAlias forKey: NSURLIsAliasFileKey error: NULL];
        [aliasURL getResourceValue: &isRegular forKey: NSURLIsRegularFileKey error: NULL];
        [aliasURL getResourceValue: &type forKey: NSURLTypeIdentifierKey error: NULL];
        CHECK([isAlias boolValue] && [isRegular boolValue] && [type isEqual: @"com.apple.alias-file"]);
        [fileURL getResourceValue: &isAlias forKey: NSURLIsAliasFileKey error: NULL];
        CHECK(isAlias != nil && ![isAlias boolValue]);
        NSString *link = [dir stringByAppendingPathComponent: @"link"];
        symlink("t.txt", [link fileSystemRepresentation]);
        [[NSURL fileURLWithPath: link] getResourceValue: &isAlias forKey: NSURLIsAliasFileKey error: NULL];
        CHECK([isAlias boolValue]);
        NSURL *resolved = [NSURL URLByResolvingAliasFileAtURL: aliasURL options: 0 error: NULL];
        CHECK([[resolved path] isEqualToString: file]);

        // Replacing what is there
        CHECK(write_(data, alias, &code) && code == 0);
        NSString *other = [dir stringByAppendingPathComponent: @"other"];
        [@"other" writeToFile: other atomically: NO encoding: NSUTF8StringEncoding error: NULL];
        CHECK(write_(data, other, &code) && [read_(other, &code) isEqual: data]);

        // A folder
        NSData *folderData = [[NSURL fileURLWithPath: folder] bookmarkDataWithOptions: NSURLBookmarkCreationSuitableForBookmarkFile
                                                    includingResourceValuesForKeys: nil relativeToURL: nil error: NULL];
        NSString *folderAlias = [dir stringByAppendingPathComponent: @"dir alias"];
        CHECK(write_(folderData, folderAlias, &code) && finderInfoIs(folderAlias, "fdrpMACS"));
        resolved = [NSURL URLByResolvingAliasFileAtURL: [NSURL fileURLWithPath: folderAlias] options: 0 error: NULL];
        CHECK([[resolved path] isEqualToString: folder] && CFURLHasDirectoryPath((CFURLRef)resolved));

        // Refused writes
        CHECK(!write_(plain, [dir stringByAppendingPathComponent: @"plain"], &code) && code == 512);
        CHECK(!write_([@"garbage" dataUsingEncoding: NSUTF8StringEncoding], [dir stringByAppendingPathComponent: @"g"], &code) && code == 512);
        CHECK(!write_(data, folder, &code) && code == 512);
        CHECK(!write_(data, [dir stringByAppendingPathComponent: @"no/x"], &code) && code == 4);
        CHECK(![fm fileExistsAtPath: [dir stringByAppendingPathComponent: @"plain"]]);
        NSError *error = nil;
        CHECK(![NSURL writeBookmarkData: plain toURL: [NSURL fileURLWithPath: other] options: 0 error: &error] && [error code] == 512);
        CHECK([read_(other, &code) isEqual: data]);
        CHECK([[fm contentsOfDirectoryAtPath: dir error: NULL] count] == 6);

        // Not bookmark files
        CHECK(read_(file, &code) == nil && code == 256);
        CHECK(read_(folder, &code) == nil && code == 256);
        CHECK(read_([dir stringByAppendingPathComponent: @"nope"], &code) == nil && code == 260);
        CHECK([[[NSURL URLByResolvingAliasFileAtURL: fileURL options: 0 error: NULL] path] isEqualToString: file]);

        // The original is gone
        CHECK(unlink([file fileSystemRepresentation]) == 0);
        error = nil;
        CHECK([NSURL URLByResolvingAliasFileAtURL: aliasURL options: 0 error: &error] == nil && [error code] == 4);

        [fm removeItemAtPath: dir error: NULL];
        printf(failures ? "FAILED %d\n" : "PASS bookmark-files\n", failures);
    }
    return failures != 0;
}
