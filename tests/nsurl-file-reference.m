// Guest test: file reference URLs (CFURLCreateFileReferenceURL, -[NSURL fileReferenceURL]) name a
// file system object by ID and keep naming it when it is renamed or moved.
//
// Expected behaviour is that of CFURL's documentation, observed on Mac OS X 10.14.4 and macOS 26.7.3,
// where this program passes. Objects are renamed by the process itself and references are resolved
// in the process that made them.
//
// Build: clang -framework Foundation -framework CoreFoundation nsurl-file-reference.m
#import <Foundation/Foundation.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;
#define CHECK(x) do { if (!(x)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

static BOOL isCocoaError(NSError* error, NSInteger code)
{
    return [[error domain] isEqual: NSCocoaErrorDomain] && [error code] == code;
}

static NSURL* reference(NSString* path)
{
    return [[NSURL fileURLWithPath: path] fileReferenceURL];
}

// the "file:///.file/id=V.I" form, with a trailing slash for a directory
static BOOL hasReferenceForm(NSURL* url, NSString* path)
{
    struct stat info;
    if (lstat([path fileSystemRepresentation], &info) != 0)
        return NO;
    NSString* string = [url absoluteString];
    if (![string hasPrefix: @"file:///.file/id="])
        return NO;
    NSString* tail = [NSString stringWithFormat: @".%llu%@", (unsigned long long)info.st_ino,
        S_ISDIR(info.st_mode) ? @"/" : @""];
    NSString* volume = [string substringFromIndex: [@"file:///.file/id=" length]];
    if (![volume hasSuffix: tail])
        return NO;
    volume = [volume substringToIndex: [volume length] - [tail length]];
    return [volume length] > 0 && [volume rangeOfCharacterFromSet: [[NSCharacterSet decimalDigitCharacterSet] invertedSet]].location == NSNotFound;
}

static id resourceValue(NSURL* url, NSURLResourceKey key, NSError** error)
{
    id value = nil;
    [url removeAllCachedResourceValues];
    if (![url getResourceValue: &value forKey: key error: error])
        return nil;
    return value;
}

static void checkForm(NSString* dir, NSString* file)
{
    NSURL* fileRef = reference(file);
    NSURL* dirRef = [[NSURL fileURLWithPath: dir isDirectory: NO] fileReferenceURL];
    CHECK(hasReferenceForm(fileRef, file));
    CHECK(hasReferenceForm(dirRef, dir));
    CHECK([dirRef hasDirectoryPath]);
    CHECK(![fileRef hasDirectoryPath]);
    CHECK([fileRef isFileReferenceURL] && [fileRef isFileURL]);
    CHECK(CFURLIsFileReferenceURL((CFURLRef)fileRef));
    CHECK(![[NSURL fileURLWithPath: file] isFileReferenceURL]);
    CHECK(![[NSURL URLWithString: @"http://example.invalid/.file/id=1.2"] isFileReferenceURL]);
    CHECK([[fileRef description] isEqual: [fileRef absoluteString]]);
    CHECK([[fileRef relativeString] isEqual: [fileRef absoluteString]]);
    CHECK([fileRef baseURL] == nil);
    CHECK([fileRef isEqual: reference(file)]);
    CHECK([fileRef hash] == [reference(file) hash]);
    CHECK(![fileRef isEqual: [NSURL fileURLWithPath: file]]);
    CHECK([[fileRef fileReferenceURL] isEqual: fileRef]);
    CHECK([[NSURL URLWithString: [fileRef absoluteString]] isFileReferenceURL]);
    CHECK([[[NSURL URLWithString: [fileRef absoluteString]] path] isEqual: file]);
    CHECK(hasReferenceForm(reference(@"/"), @"/"));
    CHECK([[reference(@"/") path] isEqual: @"/"]);
}

static void checkPaths(NSString* dir, NSString* file)
{
    NSURL* fileRef = reference(file);
    NSURL* dirRef = reference(dir);
    CHECK([[fileRef path] isEqual: file]);
    CHECK([[dirRef path] isEqual: dir]);
    CHECK([[fileRef lastPathComponent] isEqual: [file lastPathComponent]]);
    CHECK([[fileRef pathExtension] isEqual: [file pathExtension]]);
    CHECK([[fileRef pathComponents] isEqual: [file pathComponents]]);
    char buffer[4096];
    CHECK(CFURLGetFileSystemRepresentation((CFURLRef)fileRef, true, (UInt8*)buffer, sizeof(buffer)));
    CHECK(strcmp(buffer, [file fileSystemRepresentation]) == 0);
    CHECK(strcmp([fileRef fileSystemRepresentation], [file fileSystemRepresentation]) == 0);
    CFStringRef urlPath = CFURLCopyPath((CFURLRef)fileRef);
    CHECK([(NSString*)urlPath hasPrefix: @"/.file/id="]);
    CFRelease(urlPath);

    NSURL* filePath = [fileRef filePathURL];
    CHECK(filePath && ![filePath isFileReferenceURL] && [filePath isEqual: [NSURL fileURLWithPath: file]]);
    CHECK([[[dirRef filePathURL] absoluteString] hasSuffix: @"/"]);
    CFErrorRef cfError = NULL;
    CFURLRef created = CFURLCreateFilePathURL(NULL, (CFURLRef)fileRef, &cfError);
    CHECK(created && !cfError && [(NSURL*)created isEqual: filePath]);
    if (created)
        CFRelease(created);

    CHECK([[NSString stringWithContentsOfURL: fileRef encoding: NSUTF8StringEncoding error: NULL] isEqual: @"hello"]);
    CHECK([[[fileRef URLByDeletingLastPathComponent] path] isEqual: [file stringByDeletingLastPathComponent]]);
    CHECK(![[fileRef URLByDeletingLastPathComponent] isFileReferenceURL]);
    CHECK([[[fileRef URLByDeletingPathExtension] path] isEqual: [file stringByDeletingPathExtension]]);
    CHECK([[[fileRef URLByStandardizingPath] lastPathComponent] isEqual: [file lastPathComponent]]);
    CHECK(![[fileRef URLByStandardizingPath] isFileReferenceURL]);
    NSURL* appended = [dirRef URLByAppendingPathComponent: @"child"];
    CHECK(![appended isFileReferenceURL] && [[appended path] isEqual: [dir stringByAppendingPathComponent: @"child"]]);

    // relative to a reference, and components written after the ID: resolved, existing or not
    NSURL* relative = [NSURL URLWithString: @"child" relativeToURL: dirRef];
    CHECK([relative isFileReferenceURL]);
    CHECK([[relative relativePath] isEqual: @"child"]);
    CHECK([[relative path] isEqual: [dir stringByAppendingPathComponent: @"child"]]);
    NSURL* written = [NSURL URLWithString: [[dirRef absoluteString] stringByAppendingString: @"child"]];
    CHECK([[[written filePathURL] path] isEqual: [dir stringByAppendingPathComponent: @"child"]]);

    NSURL* query = [[NSURL URLWithString: [[[NSURL fileURLWithPath: file] absoluteString] stringByAppendingString: @"?q=1#f"]] fileReferenceURL];
    CHECK([[query absoluteString] hasSuffix: @"?q=1#f"]);
    CHECK([[query path] isEqual: file]);
}

static void checkResourceValues(NSString* dir, NSString* file)
{
    NSURL* fileRef = reference(file);
    NSError* error = nil;
    CHECK([resourceValue(fileRef, NSURLNameKey, &error) isEqual: [file lastPathComponent]]);
    CHECK([resourceValue(fileRef, NSURLFileSizeKey, &error) intValue] == 5);
    CHECK(![resourceValue(fileRef, NSURLIsDirectoryKey, &error) boolValue]);
    CHECK([resourceValue(reference(dir), NSURLIsDirectoryKey, &error) boolValue]);
    CHECK([fileRef checkResourceIsReachableAndReturnError: &error]);
    id byReference = resourceValue(fileRef, NSURLFileResourceIdentifierKey, &error);
    id byPath = resourceValue([NSURL fileURLWithPath: file], NSURLFileResourceIdentifierKey, &error);
    CHECK(byReference && [byReference isEqual: byPath]);
}

static void checkEnumeration(NSString* dir)
{
    NSFileManager* manager = [NSFileManager defaultManager];
    NSArray* contents = [manager contentsOfDirectoryAtURL: reference(dir) includingPropertiesForKeys: nil options: 0 error: NULL];
    CHECK([contents count] == 1 && [[contents objectAtIndex: 0] isFileReferenceURL]);
    NSURL* child = [[manager enumeratorAtURL: reference(dir) includingPropertiesForKeys: nil options: 0 errorHandler: nil] nextObject];
    CHECK([child isFileReferenceURL] && [[child lastPathComponent] isEqual: @"child"]);
    contents = [manager contentsOfDirectoryAtURL: [NSURL fileURLWithPath: dir] includingPropertiesForKeys: nil options: 0 error: NULL];
    CHECK([contents count] == 1 && ![[contents objectAtIndex: 0] isFileReferenceURL]);
}

static void checkErrors(NSString* root, NSString* file)
{
    CFErrorRef error = NULL;
    NSURL* missing = [NSURL fileURLWithPath: [root stringByAppendingPathComponent: @"absent"]];
    CHECK(CFURLCreateFileReferenceURL(NULL, (CFURLRef)missing, &error) == NULL);
    CHECK(isCocoaError((NSError*)error, NSFileReadNoSuchFileError));
    NSDictionary* info = [(NSError*)error userInfo];
    CHECK([[info objectForKey: NSURLErrorKey] isEqual: missing]);
    CHECK([[info objectForKey: NSFilePathErrorKey] isEqual: [missing path]]);
    CHECK([[info objectForKey: NSUnderlyingErrorKey] code] == ENOENT);
    CHECK([missing fileReferenceURL] == nil);
    if (error)
        CFRelease(error);

    error = NULL;
    NSURL* below = [NSURL fileURLWithPath: [file stringByAppendingPathComponent: @"x"]];
    CHECK(CFURLCreateFileReferenceURL(NULL, (CFURLRef)below, &error) == NULL);
    CHECK(isCocoaError((NSError*)error, NSFileReadUnknownError));
    if (error)
        CFRelease(error);

    NSURL* others[] = { [NSURL URLWithString: @"http://example.invalid/a"], [NSURL URLWithString: @"a/b"] };
    for (int i = 0; i < 2; i++) {
        error = NULL;
        CHECK(CFURLCreateFileReferenceURL(NULL, (CFURLRef)others[i], &error) == NULL);
        CHECK(isCocoaError((NSError*)error, 262 /* NSFileReadUnsupportedSchemeError */));
        CHECK([others[i] fileReferenceURL] == nil && ![others[i] isFileReferenceURL]);
        if (error)
            CFRelease(error);
    }

    error = NULL;
    CHECK(CFURLCreateFileReferenceURL(NULL, (CFURLRef)[NSURL URLWithString: @"file:///.file/x"], &error) == NULL);
    CHECK(isCocoaError((NSError*)error, 258 /* NSFileReadInvalidFileNameError */));
    CHECK([[NSURL URLWithString: @"file:///.file/x"] fileReferenceURL] == nil);
    if (error)
        CFRelease(error);
    CHECK(CFURLCreateFileReferenceURL(NULL, NULL, NULL) == NULL);

    // an existing reference is copied without being looked up
    NSURL* junk = [NSURL URLWithString: @"file:///.file/id=1.2"];
    CFURLRef copy = CFURLCreateFileReferenceURL(NULL, (CFURLRef)junk, NULL);
    CHECK(copy && [(NSURL*)copy isEqual: junk]);
    if (copy)
        CFRelease(copy);
    CHECK([junk isFileReferenceURL] && [junk path] == nil && [junk filePathURL] == nil);
}

static void checkMoves(NSString* root, NSString* dir, NSString* file)
{
    NSURL* dirRef = reference(dir);
    NSURL* fileRef = reference(file);
    NSString* string = [fileRef absoluteString];

    NSString* renamed = [root stringByAppendingPathComponent: @"renamed"];
    CHECK(rename([file fileSystemRepresentation], [renamed fileSystemRepresentation]) == 0);
    CHECK([[fileRef path] isEqual: renamed]);
    CHECK([[fileRef lastPathComponent] isEqual: @"renamed"]);
    CHECK([resourceValue(fileRef, NSURLNameKey, NULL) isEqual: @"renamed"]);
    CHECK([[fileRef absoluteString] isEqual: string]);

    NSString* moved = [dir stringByAppendingPathComponent: @"moved"];
    CHECK([[NSFileManager defaultManager] moveItemAtPath: renamed toPath: moved error: NULL]);
    CHECK([[[fileRef filePathURL] path] isEqual: moved]);

    NSString* dir2 = [root stringByAppendingPathComponent: @"dir2"];
    CHECK(rename([dir fileSystemRepresentation], [dir2 fileSystemRepresentation]) == 0);
    moved = [dir2 stringByAppendingPathComponent: @"moved"];
    CHECK([[dirRef path] isEqual: dir2]);
    CHECK([[fileRef path] isEqual: moved]);

    // an archive holds the path the reference stands for
    NSData* archive = [NSKeyedArchiver archivedDataWithRootObject: fileRef];
    NSURL* unarchived = [NSKeyedUnarchiver unarchiveObjectWithData: archive];
    CHECK(![unarchived isFileReferenceURL] && [[unarchived path] isEqual: moved]);

    // a bookmark of a reference resolves to a reference, one of a path to a path
    NSData* bookmark = [fileRef bookmarkDataWithOptions: 0 includingResourceValuesForKeys: nil relativeToURL: nil error: NULL];
    BOOL stale = NO;
    NSURL* resolved = [NSURL URLByResolvingBookmarkData: bookmark options: 0 relativeToURL: nil bookmarkDataIsStale: &stale error: NULL];
    CHECK([resolved isFileReferenceURL] && [[resolved path] isEqual: moved] && !stale);
    bookmark = [[NSURL fileURLWithPath: moved] bookmarkDataWithOptions: 0 includingResourceValuesForKeys: nil relativeToURL: nil error: NULL];
    resolved = [NSURL URLByResolvingBookmarkData: bookmark options: 0 relativeToURL: nil bookmarkDataIsStale: &stale error: NULL];
    CHECK(resolved && ![resolved isFileReferenceURL]);

    // replaced by another file under the same name: the object referred to is gone
    CHECK([@"new" writeToFile: moved atomically: YES encoding: NSUTF8StringEncoding error: NULL]);
    NSError* error = nil;
    CHECK([fileRef filePathURL] == nil);
    CHECK([fileRef path] == nil);
    CHECK([fileRef lastPathComponent] == nil);
    CHECK([fileRef URLByDeletingLastPathComponent] == nil);
    CHECK([fileRef URLByStandardizingPath] == nil);
    CHECK([fileRef isFileReferenceURL]);
    CHECK([[fileRef absoluteString] isEqual: string]);
    CHECK(![fileRef checkResourceIsReachableAndReturnError: &error] && isCocoaError(error, NSFileNoSuchFileError));
    error = nil;
    CHECK(resourceValue(fileRef, NSURLNameKey, &error) == nil && isCocoaError(error, 258));
    error = nil;
    CHECK(resourceValue(fileRef, NSURLPathKey, &error) == nil && isCocoaError(error, NSFileNoSuchFileError));
    CFErrorRef cfError = NULL;
    CHECK(CFURLCreateFilePathURL(NULL, (CFURLRef)fileRef, &cfError) == NULL);
    CHECK(isCocoaError((NSError*)cfError, NSFileNoSuchFileError));
    if (cfError)
        CFRelease(cfError);
    error = nil;
    CHECK([fileRef bookmarkDataWithOptions: 0 includingResourceValuesForKeys: nil relativeToURL: nil error: &error] == nil);
    CHECK(isCocoaError(error, NSFileReadNoSuchFileError));
    unarchived = [NSKeyedUnarchiver unarchiveObjectWithData: [NSKeyedArchiver archivedDataWithRootObject: fileRef]];
    CHECK([[unarchived absoluteString] isEqual: @"com-apple-unresolvable-file-reference-url:"]);

    // and so for what was relative to a removed directory
    NSURL* relative = [NSURL URLWithString: @"moved" relativeToURL: dirRef];
    CHECK([[relative path] isEqual: moved]);
    CHECK(unlink([moved fileSystemRepresentation]) == 0 && rmdir([dir2 fileSystemRepresentation]) == 0);
    CHECK([relative path] == nil && [relative filePathURL] == nil);
    CHECK([dirRef path] == nil);
}

static void checkSymbolicLink(NSString* root, NSString* file)
{
    NSString* link = [root stringByAppendingPathComponent: @"link"];
    CHECK(symlink([file fileSystemRepresentation], [link fileSystemRepresentation]) == 0);
    NSURL* linkRef = reference(link);
    CHECK(hasReferenceForm(linkRef, link));
    CHECK([[linkRef path] isEqual: link]);
    CHECK(unlink([link fileSystemRepresentation]) == 0);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    @autoreleasepool {
        char template[] = "/tmp/nsurl-file-reference.XXXXXX";
        char resolved[4096];
        if (!mkdtemp(template) || !realpath(template, resolved))
            return 2;
        NSFileManager* manager = [NSFileManager defaultManager];
        NSString* root = [manager stringWithFileSystemRepresentation: resolved length: strlen(resolved)];
        NSString* dir = [root stringByAppendingPathComponent: @"dir"];
        NSString* file = [root stringByAppendingPathComponent: @"file name.txt"];
        CHECK([manager createDirectoryAtPath: dir withIntermediateDirectories: NO attributes: nil error: NULL]);
        CHECK([@"hello" writeToFile: file atomically: NO encoding: NSUTF8StringEncoding error: NULL]);
        CHECK([@"child" writeToFile: [dir stringByAppendingPathComponent: @"child"] atomically: NO encoding: NSUTF8StringEncoding error: NULL]);

        checkForm(dir, file);
        checkPaths(dir, file);
        checkResourceValues(dir, file);
        checkEnumeration(dir);
        checkSymbolicLink(root, file);
        checkErrors(root, file);
        CHECK(unlink([[dir stringByAppendingPathComponent: @"child"] fileSystemRepresentation]) == 0);
        checkMoves(root, dir, file);
        [manager removeItemAtPath: root error: NULL];
    }
    printf("%s (%d failures)\n", failures ? "FAIL" : "PASS", failures);
    return failures != 0;
}
