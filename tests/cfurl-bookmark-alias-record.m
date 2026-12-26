/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * CFURLCreateBookmarkDataFromAliasRecord. The expected results are those of macOS 10.14.4.
 *
 *   clang -framework Foundation -framework CoreServices cfurl-bookmark-alias-record.m
 */
#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#include <unistd.h>

static int failures;

static void expectBookmark(const char *what, CFDataRef record, const char *expected)
{
	CFDataRef bookmark = CFURLCreateBookmarkDataFromAliasRecord(NULL, record);
	Boolean stale = false;
	CFErrorRef error = NULL;
	CFURLRef url = bookmark ? CFURLCreateByResolvingBookmarkData(NULL, bookmark, 0, NULL, NULL, &stale, &error) : NULL;
	BOOL ok = bookmark != NULL && stale &&
		(expected ? url != NULL && [[(NSURL *) url path] isEqualToString: @(expected)] : url == NULL && error != NULL);
	printf("%s %s\n", ok ? "ok  " : "FAIL", what);
	failures += !ok;
}

int main(void)
{
	@autoreleasepool {
		char path[1024], resolved[1024];
		snprintf(path, sizeof path, "/tmp/alias-bookmark-%d", getpid());
		fclose(fopen(path, "w"));
		realpath(path, resolved);

		FSRef ref;
		AliasHandle alias = NULL;
		if (FSPathMakeRef((const UInt8 *) resolved, &ref, NULL) != noErr || FSNewAlias(NULL, &ref, &alias) != noErr) {
			printf("FAIL FSNewAlias\n");
			return 1;
		}
		CFDataRef record = CFDataCreate(NULL, (const UInt8 *) *alias, GetHandleSize((Handle) alias));
		expectBookmark("the item of an alias record", record, resolved);
		unlink(path);
		expectBookmark("an item that is gone", record, NULL);
		expectBookmark("no data", CFDataCreate(NULL, (const UInt8 *) "", 0), NULL);
		expectBookmark("not an alias record", CFDataCreate(NULL, (const UInt8 *) "0123456789abcdef0123456789abcdef0123", 36), NULL);
		expectBookmark("a truncated record", CFDataCreate(NULL, CFDataGetBytePtr(record), 8), NULL);

		printf("%s\n", failures ? "FAIL" : "PASS");
		return failures != 0;
	}
}
