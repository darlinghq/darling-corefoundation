// CFCopyUserName returns the name of the process's user, and a preferences call for the current user, which needs that name,
// costs about as much as one for any user (reported, not asserted; see cfcopyusername-count.c for the check that
// the name is not looked up in the password database on every call).
#include <CoreFoundation/CoreFoundation.h>
#include <math.h>
#include <pwd.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

CF_EXPORT CFStringRef CFCopyUserName(void);

static int failures;

static void expect(int condition, const char *message) {
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", message);
        failures++;
    }
}

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}

// The fastest of 5 runs of 500 reads of a value no domain holds.
static double timeReads(CFStringRef user) {
    double best = INFINITY;

    for (int run = 0; run < 5; run++) {
        double start = now();
        for (int i = 0; i < 500; i++) {
            CFPropertyListRef value = CFPreferencesCopyValue(CFSTR("CFCopyUserNameKeptTestKey"),
                                                             kCFPreferencesAnyApplication, user, kCFPreferencesAnyHost);
            if (value != NULL)
                CFRelease(value);
        }
        best = fmin(best, now() - start);
    }
    return best;
}

int main(void) {
    struct passwd *pw = getpwuid(geteuid());
    char name[256] = "";

    if (pw != NULL && pw->pw_name != NULL)
        strncpy(name, pw->pw_name, sizeof name - 1);

    for (int i = 0; i < 3; i++) {
        CFStringRef user = CFCopyUserName();
        char copied[256] = "";

        expect(user != NULL && CFStringGetCString(user, copied, sizeof copied, kCFStringEncodingUTF8),
               "CFCopyUserName returns a name");
        expect(name[0] == '\0' || strcmp(copied, name) == 0, "CFCopyUserName returns the name of the effective user");
        if (user != NULL)
            CFRelease(user);
    }

    double currentUser = timeReads(kCFPreferencesCurrentUser);
    double anyUser = timeReads(kCFPreferencesAnyUser);
    printf("a read for the current user takes %.2f times as long as one for any user (%.1f us)\n",
           currentUser / anyUser, currentUser / 500 * 1e6);
    // The ratio is only reported: a wall-clock ratio depends on the load of the machine, so the
    // assertion that the name is not looked up again is in cfcopyusername-count.c.

    if (failures)
        return 1;
    printf("PASS\n");
    return 0;
}
