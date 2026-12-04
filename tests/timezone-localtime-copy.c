// Copyright (C) 2026 Darling Developers
// When /etc/localtime leads (through links) to a regular file that is a copy of a zone file and not into a
// zoneinfo directory, the system time zone is a zone whose file has the same contents (the first Region/City
// name in alphabetical order among identical files), not GMT. Skips when /etc/localtime leads to a zoneinfo path.
// To run it, make /etc/localtime a link to a copy of a zone file outside zoneinfo, for example a link to
// /Volumes/SystemRoot/<dir>/copy where copy is a copy of /usr/share/zoneinfo/Europe/Prague.
#include <CoreFoundation/CoreFoundation.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char *slurp(const char *path, size_t *length)
{
	FILE *file = fopen(path, "rb");
	if (!file)
		return NULL;
	char *data = malloc(1 << 20);
	*length = data ? fread(data, 1, 1 << 20, file) : 0;
	fclose(file);
	return data;
}

int main(void)
{
	unsetenv("TZ");
	unsetenv("TZFILE");
	char resolved[PATH_MAX];
	if (realpath("/etc/localtime", resolved) == NULL) {
		printf("SKIP no /etc/localtime\n");
		return 0;
	}
	if (strstr(resolved, "/zoneinfo/") != NULL) {
		printf("SKIP /etc/localtime leads to a zoneinfo file (%s)\n", resolved);
		return 0;
	}
	CFTimeZoneRef zone = CFTimeZoneCopySystem();
	char name[256] = "";
	CFStringGetCString(CFTimeZoneGetName(zone), name, sizeof(name), kCFStringEncodingUTF8);
	CFRelease(zone);

	size_t localLength = 0, zoneLength = 0;
	char *local = slurp("/etc/localtime", &localLength);
	char path[PATH_MAX];
	snprintf(path, sizeof(path), "/usr/share/zoneinfo/%s", name);
	char *file = slurp(path, &zoneLength);
	int ok = local && file && localLength > 0 && localLength == zoneLength && memcmp(local, file, localLength) == 0 &&
	         strchr(name, '/') != NULL;
	printf("%s system time zone is \"%s\"; /etc/localtime resolves to %s\n", ok ? "PASS" : "FAIL", name, resolved);
	free(local);
	free(file);
	return ok ? 0 : 1;
}
