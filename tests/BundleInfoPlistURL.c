/*
 * Copyright (C) 2027 Lubos Dolezel
 *
 * _CFBundleCopyInfoPlistURL() returns a URL relative to the bundle URL, as macOS 10.14.4 and 26.7.3 do, so that its path has
 * no "." component even if the bundle URL has one. The code signing verification depends on that.
 */

#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

extern CFBundleRef _CFBundleCreateUnique(CFAllocatorRef allocator, CFURLRef url);
extern CFURLRef _CFBundleCopyInfoPlistURL(CFBundleRef bundle);

static int failures;
static char directory[] = "/tmp/info-plist-url-XXXXXX";

static void check(const char* bundlePath, const char* expectedRelative, const char* expectedSuffix)
{
	char path[1024];
	snprintf(path, sizeof(path), "%s/%s", directory, bundlePath);
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) path, strlen(path), true);
	CFBundleRef bundle = _CFBundleCreateUnique(NULL, url);
	CFURLRef info = bundle ? _CFBundleCopyInfoPlistURL(bundle) : NULL;
	char relative[1024] = "", resolved[1024] = "";

	if (info) {
		CFStringGetCString(CFURLGetString(info), relative, sizeof(relative), kCFStringEncodingUTF8);
		CFURLRef absolute = CFURLCopyAbsoluteURL(info);
		CFStringRef string = CFURLCopyFileSystemPath(absolute, kCFURLPOSIXPathStyle);
		CFStringGetCString(string, resolved, sizeof(resolved), kCFStringEncodingUTF8);
		CFRelease(string);
		CFRelease(absolute);
	}

	size_t length = strlen(resolved), suffix = strlen(expectedSuffix);
	if (!info || !CFURLGetBaseURL(info) || strcmp(relative, expectedRelative) != 0 ||
		length < suffix || strcmp(resolved + length - suffix, expectedSuffix) != 0 || strstr(resolved, "/./")) {
		printf("FAIL %s: relative \"%s\", path \"%s\"\n", bundlePath, relative, resolved);
		failures++;
	}

	if (info)
		CFRelease(info);
	if (bundle)
		CFRelease(bundle);
	CFRelease(url);
}

int main(void)
{
	mkdir("/tmp", 0777);
	if (!mkdtemp(directory) || chdir(directory) != 0)
		return 1;
	mkdir("V.framework", 0755);
	mkdir("V.framework/Versions", 0755);
	mkdir("V.framework/Versions/A", 0755);
	mkdir("V.framework/Versions/A/Resources", 0755);
	symlink("A", "V.framework/Versions/Current");
	symlink("Versions/Current/Resources", "V.framework/Resources");
	FILE* file = fopen("V.framework/Versions/A/Resources/Info.plist", "w");
	if (!file)
		return 1;
	fputs("<plist version=\"1.0\"><dict><key>CFBundlePackageType</key><string>FMWK</string></dict></plist>", file);
	fclose(file);

	check("V.framework", "Resources/Info.plist", "/V.framework/Resources/Info.plist");
	check("V.framework/Versions/Current", "Resources/Info.plist", "/V.framework/Versions/Current/Resources/Info.plist");
	check("V.framework/Versions/Current/.", "Resources/Info.plist", "/V.framework/Versions/Current/Resources/Info.plist");

	mkdir("A.app", 0755);
	mkdir("A.app/Contents", 0755);
	mkdir("F.bundle", 0755);
	const char* const plists[] = {"A.app/Contents/Info.plist", "F.bundle/Info.plist"};
	for (int i = 0; i < 2; i++) {
		file = fopen(plists[i], "w");
		if (!file)
			return 1;
		fputs("<plist version=\"1.0\"><dict/></plist>", file);
		fclose(file);
	}
	check("A.app", "Contents/Info.plist", "/A.app/Contents/Info.plist");
	check("F.bundle", "Info.plist", "/F.bundle/Info.plist");
	unlink(plists[0]);
	unlink(plists[1]);
	rmdir("A.app/Contents");
	rmdir("A.app");
	rmdir("F.bundle");

	unlink("V.framework/Versions/A/Resources/Info.plist");
	unlink("V.framework/Resources");
	unlink("V.framework/Versions/Current");
	rmdir("V.framework/Versions/A/Resources");
	rmdir("V.framework/Versions/A");
	rmdir("V.framework/Versions");
	rmdir("V.framework");
	chdir("/");
	rmdir(directory);

	printf("%s: _CFBundleCopyInfoPlistURL\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
