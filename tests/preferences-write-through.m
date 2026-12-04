// Copyright (C) 2026 Lubos Dolezel
//
// A preference set with CFPreferencesSetAppValue(), CFPreferencesSetMultiple() or -[NSUserDefaults setObject:forKey:]
// reaches the application's preferences file without any synchronize call, and stays there when the process dies
// abruptly: with _exit() or with SIGKILL, so no exit handler runs. macOS keeps the change in its preferences daemon,
// which another process sees at once and which writes the file soon after (observed on 26.7.3 and 10.14.4: a child
// that sets values and dies leaves them to a second program and, within seconds, in the file). The test starts
// itself as children that set values and die, then checks the file and the values that a further child reads. Keys that another writer put in the file earlier must stay.
#import <Foundation/Foundation.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

// Every run uses a domain of its own, named by the first process's pid: a daemon that holds a domain's state (as
// macOS's does) would otherwise apply an earlier run's values to a file that was deleted behind its back.
static CFStringRef kDomain;

static NSString *preferencesFile(void) {
    return [NSHomeDirectory() stringByAppendingFormat: @"/Library/Preferences/%@.plist", (__bridge NSString *) kDomain];
}

// Runs a child; returns its exit status, or 128 + signal when the signal ended it.
static int run(const char *self, const char *mode) {
    char *argv[] = { (char *) self, (char *) mode, (char *) [(__bridge NSString *) kDomain UTF8String], NULL };
    pid_t pid;
    int status = -1;
    if (posix_spawn(&pid, self, NULL, NULL, argv, environ) != 0)
        return -1;
    waitpid(pid, &status, 0);
    if (WIFSIGNALED(status))
        return 128 + WTERMSIG(status);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static id value(NSString *key) {
    return CFBridgingRelease(CFPreferencesCopyAppValue((__bridge CFStringRef) key, kDomain));
}

// The file as it is once ok() holds. Where a preferences daemon writes the files (macOS) the file follows the change
// after a delay (about ten seconds when several changes come together on 26.7.3), while every process reads the new
// values at once; so this waits, but only until a wait has run out once: later ones then just look.
static BOOL waitExpired;
static NSDictionary *storedWhen(NSString *file, BOOL (^ok)(NSDictionary *d)) {
    NSDictionary *d = nil;
    for (int waited = 0;; waited += 10) {
        d = [NSDictionary dictionaryWithContentsOfFile: file];
        if (d && ok(d))
            break;
        if (waitExpired || waited >= 20000) {
            waitExpired = YES;
            break;
        }
        usleep(10000);
    }
    return d;
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        const char *mode = argc > 1 ? argv[1] : "";
        kDomain = (__bridge_retained CFStringRef) (argc > 2 ? [NSString stringWithUTF8String: argv[2]]
            : [NSString stringWithFormat: @"org.example.preferences-write-through.%d", getpid()]);
        if (!strcmp(mode, "seed")) {
            CFPreferencesSetAppValue(CFSTR("other"), CFSTR("kept"), kDomain);
            CFPreferencesAppSynchronize(kDomain);
            return 0;
        }
        if (!strcmp(mode, "set-exit")) {
            CFPreferencesSetAppValue(CFSTR("exitA"), CFSTR("a"), kDomain);
            CFPreferencesSetAppValue(CFSTR("exitB"), (__bridge CFNumberRef) @2, kDomain);
            _exit(0); // nothing synchronizes, no exit handler runs
        }
        if (!strcmp(mode, "set-kill")) {
            CFPreferencesSetAppValue(CFSTR("killed"), CFSTR("k"), kDomain);
            kill(getpid(), SIGKILL);
            _exit(99);
        }
        if (!strcmp(mode, "set-multiple")) {
            CFPreferencesSetMultiple((__bridge CFDictionaryRef) @{ @"multi1": @"m1", @"multi2": @[ @1, @2 ] },
                                     (__bridge CFArrayRef) @[ @"exitA" ], kDomain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
            _exit(0);
        }
        if (!strcmp(mode, "remove")) {
            CFPreferencesSetAppValue(CFSTR("killed"), NULL, kDomain);
            kill(getpid(), SIGKILL);
            _exit(99);
        }
        if (!strcmp(mode, "defaults")) {
            NSUserDefaults *defaults = [[NSUserDefaults alloc] initWithSuiteName: (__bridge NSString *) kDomain];
            [defaults setObject: @"ud" forKey: @"defaultsKey"];
            [defaults setInteger: 7 forKey: @"defaultsInt"];
            _exit(0);
        }
        if (!strcmp(mode, "read-all")) {
            int bad = 0;
            bad += ![value(@"other") isEqual: @"kept"];
            bad += ![value(@"exitB") isEqual: @2];
            bad += ![value(@"multi1") isEqual: @"m1"];
            bad += ![value(@"multi2") isEqual: (@[ @1, @2 ])];
            bad += value(@"exitA") != nil;
            bad += value(@"killed") != nil;
            return bad;
        }

        NSFileManager *fm = [NSFileManager defaultManager];
        NSString *file = preferencesFile();
        [fm removeItemAtPath: file error: nil];
        // another writer's key, present before any of the children run
        CHECK(run(argv[0], "seed") == 0);

        CHECK(run(argv[0], "set-exit") == 0);
        NSDictionary *stored = storedWhen(file, ^BOOL(NSDictionary *d) { return d[@"exitB"] != nil; });
        CHECK([stored[@"exitA"] isEqual: @"a"]);
        CHECK([stored[@"exitB"] isEqual: @2]);
        CHECK([stored[@"other"] isEqual: @"kept"]);

        CHECK(run(argv[0], "set-kill") == 128 + SIGKILL);
        stored = storedWhen(file, ^BOOL(NSDictionary *d) { return d[@"killed"] != nil; });
        CHECK([stored[@"killed"] isEqual: @"k"]);
        CHECK([stored[@"exitA"] isEqual: @"a"]);

        // a batch is stored as a whole, removals included
        CHECK(run(argv[0], "set-multiple") == 0);
        stored = storedWhen(file, ^BOOL(NSDictionary *d) { return d[@"multi1"] != nil && d[@"multi2"] != nil; });
        CHECK([stored[@"multi1"] isEqual: @"m1"]);
        CHECK([stored[@"multi2"] isEqual: (@[ @1, @2 ])]);
        CHECK(stored[@"exitA"] == nil);
        CHECK([stored[@"exitB"] isEqual: @2]);

        // removing a value is stored too
        CHECK(run(argv[0], "remove") == 128 + SIGKILL);
        stored = storedWhen(file, ^BOOL(NSDictionary *d) { return d[@"killed"] == nil; });
        CHECK(stored[@"killed"] == nil);
        CHECK([stored[@"other"] isEqual: @"kept"]);

        // what a later process reads
        CHECK(run(argv[0], "read-all") == 0);

        // NSUserDefaults goes through the same path
        CHECK(run(argv[0], "defaults") == 0);
        stored = storedWhen(file, ^BOOL(NSDictionary *d) { return d[@"defaultsKey"] != nil && d[@"defaultsInt"] != nil; });
        CHECK([stored[@"defaultsKey"] isEqual: @"ud"]);
        CHECK([stored[@"defaultsInt"] isEqual: @7]);
        CHECK([stored[@"other"] isEqual: @"kept"]);

        [fm removeItemAtPath: file error: nil];
    }
    if (failures == 0)
        puts("PASS");
    return failures ? 1 : 0;
}
