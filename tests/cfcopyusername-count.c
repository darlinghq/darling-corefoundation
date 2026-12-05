// Copyright (C) 2026 Lubos Dolezel
//
// CFCopyUserName looks the user up in the password database once per user ID, not once per call,
// and returns the name of the current effective user after the effective user changes (run as root
// to cover the change; otherwise that part is skipped). The test counts getpwuid calls (through an interposing library) instead of timing reads, so it does not depend on the load of the machine.
#include <CoreFoundation/CoreFoundation.h>
#include <pthread.h>
#include <pwd.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

CF_EXPORT CFStringRef CFCopyUserName(void);

#include <dlfcn.h>
// getpwuid calls are counted by an interposing library (DYLD_INSERT_LIBRARIES=cfcopyusername-count-interposer.dylib).
static volatile int *counter;
#define lookups (*counter)

static int failures;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL %s\n", m); failures++; } } while (0)

static int nameIs(CFStringRef s, const char *expected) {
    char buf[256] = "";
    return s && CFStringGetCString(s, buf, sizeof buf, kCFStringEncodingUTF8) && strcmp(buf, expected) == 0;
}

static volatile int threadFailures;

static void *thread(void *arg) {
    for (int i = 0; i < 2000; i++) { CFStringRef s = CFCopyUserName(); if (s == NULL) __sync_fetch_and_add(&threadFailures, 1); else CFRelease(s); }
    return NULL;
}

int main(void) {
    counter = dlsym(RTLD_DEFAULT, "host2_getpwuid_calls");
    if (counter == NULL) { printf("SKIP no interposing library (run with DYLD_INSERT_LIBRARIES)\n"); return 77; }
    struct passwd *me = getpwuid(geteuid() ? geteuid() : getuid());
    char name[256]; strncpy(name, me ? me->pw_name : "", sizeof name - 1); name[sizeof name - 1] = 0;
    lookups = 0;
    for (int i = 0; i < 1000; i++) { CFStringRef s = CFCopyUserName(); CHECK(nameIs(s, name), "name"); if (s) CFRelease(s); }
    printf("1000 calls: %d getpwuid calls\n", lookups);
    CHECK(lookups <= 2, "the password database is read once, not per call");

    pthread_t t[4];
    for (int i = 0; i < 4; i++) pthread_create(&t[i], NULL, thread, NULL);
    for (int i = 0; i < 4; i++) pthread_join(t[i], NULL);
    CHECK(threadFailures == 0, "CFCopyUserName returns a name on every thread");

    if (getuid() == 0) {
        // become each other user in turn: the name must follow the effective user (all of them
        // that the system lets this process become, at least one)
        int changed = 0;
        setpwent();
        struct passwd *other;
        while ((other = getpwent()) != NULL) {
            char o[256]; strncpy(o, other->pw_name, sizeof o - 1); o[sizeof o - 1] = 0;
            uid_t ouid = other->pw_uid;
            if (ouid == 0 || seteuid(ouid) != 0) continue;
            CFStringRef s = CFCopyUserName(); CHECK(nameIs(s, o), "name after the effective user changed"); if (s) CFRelease(s);
            seteuid(0);
            s = CFCopyUserName(); CHECK(nameIs(s, "root"), "name after returning to root"); if (s) CFRelease(s);
            changed++;
        }
        endpwent();
        printf("effective user changed %d times\n", changed);
        if (changed == 0) printf("SKIP effective user change (seteuid failed)\n");
    } else printf("SKIP effective user change (not root)\n");
    printf(failures ? "FAIL\n" : "PASS\n");
    return failures != 0;
}
