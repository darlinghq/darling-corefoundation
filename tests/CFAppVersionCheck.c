// Copyright (C) 2026 Lubos Dolezel
//
// _CFAppVersionCheck(bundleID, ...) is true when the running application has
// the bundle identifier. _CFAppVersionLessThan(bundleID, version) is true when
// it has and its CFBundleShortVersionString is below the version. Values are
// those a black-box probe saw on macOS 26.1, where the program builds and runs
// too. Only what the probe saw is asserted: a program outside a bundle, the
// case of the identifier and other version strings were not probed.
//
// The answer depends on the main bundle, so the program runs itself inside an
// application bundle it builds in a mkdtemp directory under /tmp.
#include <CoreFoundation/CoreFoundation.h>
#include <mach-o/dyld.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

Boolean _CFAppVersionCheck(CFStringRef bundleID, void *secondArgument, int thirdArgument);
Boolean _CFAppVersionLessThan(CFStringRef bundleID, double versionNumberLessThan);

static int failures;

static void expect(int ok, const char *what)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok)
        failures++;
}

#define ID "org.darlinghq.test.appversion"
#define LESS(id, version) _CFAppVersionLessThan(id, version)

// Run inside the bundle: CFBundleIdentifier ID, CFBundleShortVersionString 2.5.3.
static void checkInBundle(void)
{
    expect(_CFAppVersionCheck(CFSTR(ID), NULL, 0), "the application has its own identifier");
    expect(_CFAppVersionCheck(CFSTR(ID), NULL, -1), "the third argument 0 or -1 gives the same answer");
    expect(!_CFAppVersionCheck(CFSTR("org.darlinghq.test.other"), NULL, 0), "another identifier is not this application");
    expect(!_CFAppVersionCheck(CFSTR("com.apple.FinalCut"), NULL, 0), "another application's identifier");
    expect(!_CFAppVersionCheck(CFSTR(""), NULL, 0), "the empty identifier");
    // macOS dereferences the second argument when the identifier matches (-1, 1
    // and 100000 crashed it there), so only a non-matching call may pass one.
    expect(!_CFAppVersionCheck(CFSTR("org.darlinghq.test.other"), (void *) 100000, 0), "a second argument with another identifier");

    expect(LESS(CFSTR(ID), 2.51) && LESS(CFSTR(ID), 3) && LESS(CFSTR(ID), 100), "a version above the leading number of 2.5.3");
    expect(!LESS(CFSTR(ID), 2.5) && !LESS(CFSTR(ID), 1) && !LESS(CFSTR(ID), 0), "a version at or below the leading number of 2.5.3");
    expect(!LESS(CFSTR("org.darlinghq.test.other"), 100) && !LESS(CFSTR("com.apple.FinalCut"), 100) && !LESS(CFSTR(""), 100),
           "another identifier is never older than the version");
}

static int runInBundle(const char *dir, const char *self)
{
    char path[1200], command[2600];
    snprintf(path, sizeof path, "%s/appversion.app/Contents/MacOS", dir);
    snprintf(command, sizeof command, "mkdir -p '%s' && cp '%s' '%s/appversion'", path, self, path);
    if (system(command) != 0)
        return 1;

    snprintf(path, sizeof path, "%s/appversion.app/Contents/Info.plist", dir);
    FILE *plist = fopen(path, "w");
    if (plist == NULL)
        return 1;
    fprintf(plist,
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            "<plist version=\"1.0\"><dict>\n"
            "<key>CFBundleIdentifier</key><string>" ID "</string>\n"
            "<key>CFBundleExecutable</key><string>appversion</string>\n"
            "<key>CFBundleShortVersionString</key><string>2.5.3</string>\n"
            "<key>CFBundleVersion</key><string>1</string>\n"
            "</dict></plist>\n");
    fclose(plist);

    snprintf(path, sizeof path, "%s/appversion.app/Contents/MacOS/appversion", dir);
    fflush(stdout);
    pid_t child = fork();
    if (child == 0) {
        execl(path, path, "--in-bundle", (char *) NULL);
        _exit(127);
    }
    int status = 0;
    waitpid(child, &status, 0);
    return !WIFEXITED(status) || WEXITSTATUS(status) != 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--in-bundle") == 0) {
        checkInBundle();
        return failures != 0;
    }

    char self[1024];
    uint32_t size = sizeof self;
    char dir[] = "/tmp/cfappversion.XXXXXX";
    if (_NSGetExecutablePath(self, &size) != 0 || mkdtemp(dir) == NULL) {
        perror("setup");
        return 1;
    }
    if (runInBundle(dir, self))
        failures++;

    char command[100];
    snprintf(command, sizeof command, "rm -rf '%s'", dir);
    system(command);

    printf("%s\n", failures ? "FAILED" : "ALL PASSED");
    return failures != 0;
}
