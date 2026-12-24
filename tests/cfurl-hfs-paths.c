// CFURL and kCFURLHFSPathStyle. Expected values were observed on macOS 10.14.4, except where the comment says
// they follow the HFS path rules instead. See cfurl-hfs-paths.md.
#include <CoreFoundation/CoreFoundation.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

static int failures;
static char volume[256];

static void expect(const char *what, const char *input, CFStringRef got, const char *format)
{
    char want[2048], text[2048] = "(null)";
    snprintf(want, sizeof(want), format ? format : "(null)", volume);
    if (got)
        CFStringGetCString(got, text, sizeof(text), kCFStringEncodingUTF8);
    if (strcmp(text, want) != 0) {
        printf("FAIL: %s \"%s\": got \"%s\", want \"%s\"\n", what, input, text, want);
        failures++;
    }
}

static void toHFS(const char *path, const char *format)
{
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *) path, strlen(path), false);
    CFStringRef hfs = CFURLCopyFileSystemPath(url, kCFURLHFSPathStyle);
    expect("HFS path of", path, hfs, format);
    if (hfs)
        CFRelease(hfs);
    CFRelease(url);
}

static void fromHFS(const char *format, const char *posix, Boolean directory)
{
    char input[1024];
    snprintf(input, sizeof(input), format, volume);
    CFStringRef string = CFStringCreateWithCString(NULL, input, kCFStringEncodingUTF8);
    CFURLRef url = CFURLCreateWithFileSystemPath(NULL, string, kCFURLHFSPathStyle, false);
    CFStringRef path = url ? CFURLCopyFileSystemPath(url, kCFURLPOSIXPathStyle) : NULL;
    expect("POSIX path of", input, path, posix);
    // macOS keeps a trailing colon as a trailing slash of the URL string
    if (url && CFStringHasSuffix(CFURLGetString(url), CFSTR("/")) != directory) {
        printf("FAIL: \"%s\": the URL string %s with a slash\n", input, directory ? "does not end" : "ends");
        failures++;
    }
    if (path)
        CFRelease(path);
    if (url)
        CFRelease(url);
    CFRelease(string);
}

int main(void)
{
    CFURLRef root = CFURLCreateWithFileSystemPath(NULL, CFSTR("/"), kCFURLPOSIXPathStyle, true);
    CFStringRef name = CFURLCopyFileSystemPath(root, kCFURLHFSPathStyle);
    if (!name || !CFStringGetCString(name, volume, sizeof(volume), kCFStringEncodingUTF8) || strchr(volume, ':')) {
        printf("FAIL: the HFS path of / is not a volume name\n");
        return 1;
    }

    char directory[] = "/tmp/cfurl-hfs.XXXXXX", real[1024], path[2048], format[2048], tail[1024];
    if (!mkdtemp(directory) || !realpath(directory, real))
        return 2;
    // the HFS form of the test folder: its links resolved, ':' between the components
    strlcpy(tail, real, sizeof(tail));
    for (char *c = tail; *c; c++)
        if (*c == '/')
            *c = ':';

    toHFS("/", "%s");
    toHFS("/Users", "%s:Users");
    toHFS("/Users/", "%s:Users");
    toHFS("/usr//bin", "%s:usr:bin");
    snprintf(path, sizeof(path), "%s/a:b", directory);
    close(open(path, O_CREAT | O_WRONLY, 0644));
    snprintf(format, sizeof(format), "%%s%s:a/b", tail);
    toHFS(path, format);
    snprintf(path, sizeof(path), "%s/missing/x y", directory);
    snprintf(format, sizeof(format), "%%s%s:missing:x y", tail);
    toHFS(path, format);
    unlink(path);
    snprintf(path, sizeof(path), "%s/link", directory);
    symlink("a:b", path);
    snprintf(format, sizeof(format), "%%s%s:a/b", tail);
    toHFS(path, format);
    unlink(path);
    snprintf(path, sizeof(path), "%s/a:b", directory);
    unlink(path);
    rmdir(directory);
    toHFS("rel/x", ":rel:x");
    toHFS("../x", ":..:x");

    fromHFS("%s", "/", true);
    fromHFS("%s:", "/", true);
    fromHFS("%s:Users", "/Users", false);
    fromHFS("%s:Users:", "/Users", true);
    fromHFS("%s:a/b:c", "/a:b/c", false);
    fromHFS("%s::x", "/x", false);
    fromHFS("%s:a::b", "/b", false);
    fromHFS("a:b", "/a/b", false);
    fromHFS("NoSuchVolume:x", "/NoSuchVolume/x", false);
    fromHFS("/a/b", "/:a:b", false);
    fromHFS(":a:b", "a/b", false);
    fromHFS(":a::b", "b", false);
    fromHFS(":a:", "a", true);
    // the HFS rule that "::" is the parent folder; macOS 10.14.4 drops it at the start of a path
    fromHFS("::a", "../a", false);
    fromHFS("", NULL, false);

    // a relative URL keeps its HFS form
    CFURLRef base = CFURLCreateWithFileSystemPath(NULL, CFSTR("/Users"), kCFURLPOSIXPathStyle, true);
    CFURLRef relative = CFURLCreateWithFileSystemPathRelativeToBase(NULL, CFSTR(":a:b"), kCFURLHFSPathStyle,
                                                                    false, base);
    CFStringRef hfs = CFURLCopyFileSystemPath(relative, kCFURLHFSPathStyle);
    expect("HFS path of", ":a:b relative to /Users", hfs, ":a:b");
    CFURLRef absolute = CFURLCopyAbsoluteURL(relative);
    hfs = CFURLCopyFileSystemPath(absolute, kCFURLHFSPathStyle);
    expect("HFS path of", "the same, absolute", hfs, "%s:Users:a:b");

    if (failures)
        printf("%d failures\n", failures);
    else
        printf("PASS\n");
    return failures != 0;
}
