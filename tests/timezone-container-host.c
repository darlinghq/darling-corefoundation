// Copyright (C) 2026 Darling Developers
// In a container whose /etc/localtime is a copy of a zone file (distrobox and toolbox bind-mount the host's),
// the system time zone is the one the host's own link names, found at /run/host/etc/localtime (the host's
// root as Darling sees it: /Volumes/SystemRoot/run/host). Skips anywhere else.
#include <CoreFoundation/CoreFoundation.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// The zone the link chain starting at path names (the part below its last "/zoneinfo/"), or NULL.
static const char *zoneOfChain(const char *path, char *zone, size_t size) {
    char current[PATH_MAX], target[PATH_MAX];
    strncpy(current, path, sizeof(current) - 1);
    current[sizeof(current) - 1] = '\0';
    for (int hops = 0; hops < 8; hops++) {
        ssize_t length = readlink(current, target, sizeof(target) - 1);
        if (length <= 0) return NULL;
        target[length] = '\0';
        const char *found = NULL, *at = target;
        while ((at = strstr(at, "/zoneinfo/")) != NULL) found = at += strlen("/zoneinfo/");
        if (found != NULL && *found) {
            snprintf(zone, size, "%s", found);
            return zone;
        }
        if (target[0] == '/') {
            strcpy(current, target);
        } else {
            char *slash = strrchr(current, '/');
            size_t directory = slash ? (size_t)(slash - current + 1) : 0;
            snprintf(current + directory, sizeof(current) - directory, "%s", target);
        }
    }
    return NULL;
}

int main(void) {
    unsetenv("TZ");
    unsetenv("TZFILE");
    char own[PATH_MAX], host[PATH_MAX];
    if (zoneOfChain("/etc/localtime", own, sizeof(own)) != NULL) {
        printf("SKIP /etc/localtime leads to a zoneinfo file (see timezone-system-link.c)\n");
        return 0;
    }
    const char *expected = zoneOfChain("/Volumes/SystemRoot/run/host/etc/localtime", host, sizeof(host));
    if (expected == NULL)
        expected = zoneOfChain("/run/host/etc/localtime", host, sizeof(host));
    if (expected == NULL) {
        printf("SKIP not in a container that shows the host's root at /run/host\n");
        return 0;
    }
    CFTimeZoneRef zone = CFTimeZoneCopySystem();
    char name[256] = "";
    CFStringGetCString(CFTimeZoneGetName(zone), name, sizeof(name), kCFStringEncodingUTF8);
    CFRelease(zone);
    int ok = strcmp(name, expected) == 0;
    printf("%s system time zone is \"%s\", the host's /etc/localtime names \"%s\"\n", ok ? "PASS" : "FAIL", name, expected);
    return ok ? 0 : 1;
}
