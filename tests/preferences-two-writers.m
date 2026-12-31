// Copyright (C) 2026 Lubos Dolezel
//
// Two processes set preferences of one application in turns. A change of one must not undo a change of the other, also when
// the first has values of that application in memory: CFPreferencesSetAppValue() changes one key. The test starts itself as
// the second process, which lives through all rounds and answers over pipes. The file is not read, so the test also holds
// where a daemon keeps the values.
#import <Foundation/Foundation.h>
#include <spawn.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

#define ROUNDS 60

static NSString *valueOf(int round, const char *who) {
    // the same length in every round, so that the file keeps its size
    return [NSString stringWithFormat: @"%s-%04d", who, round];
}

static void set(CFStringRef domain, NSString *key, NSString *value) {
    CFPreferencesSetAppValue((__bridge CFStringRef) key, (__bridge CFStringRef) value, domain);
}

static int second(CFStringRef domain, int in, int out) {
    int round;
    while (read(in, &round, sizeof(round)) == sizeof(round)) {
        @autoreleasepool {
            set(domain, @"second", valueOf(round, "b"));
            set(domain, [NSString stringWithFormat: @"second%d", round % 7], valueOf(round, "c"));
            CFPreferencesAppSynchronize(domain);
        }
        if (write(out, &round, sizeof(round)) != sizeof(round)) return 1;
    }
    return 0;
}

static NSString *fresh(CFStringRef domain, NSString *key) {
    CFPreferencesAppSynchronize(domain); // drops the values in memory once the changes are stored
    CFPreferencesAppSynchronize(domain);
    return CFBridgingRelease(CFPreferencesCopyAppValue((__bridge CFStringRef) key, domain));
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        if (argc == 5)
            return second((__bridge CFStringRef) [NSString stringWithUTF8String: argv[2]], atoi(argv[3]), atoi(argv[4]));
        NSString *name = [NSString stringWithFormat: @"org.darlinghq.test.two-writers.%d", getpid()];
        CFStringRef domain = (__bridge CFStringRef) name;
        int to[2], from[2], failures = 0, status = 0;
        pid_t pid;
        char in[16], out[16];
        if (pipe(to) != 0 || pipe(from) != 0) return 2;
        snprintf(in, sizeof(in), "%d", to[0]);
        snprintf(out, sizeof(out), "%d", from[1]);
        // the child must see the end of the pipe when this process closes it
        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_addclose(&actions, to[1]);
        char *arguments[] = { argv[0], "second", (char *) [name UTF8String], in, out, NULL };
        if (posix_spawn(&pid, argv[0], &actions, NULL, arguments, environ) != 0) return 2;

        for (int round = 0; round < ROUNDS; round++) {
            int answer = -1;
            set(domain, @"first", valueOf(round, "a"));
            if (write(to[1], &round, sizeof(round)) != sizeof(round) || read(from[0], &answer, sizeof(answer)) != sizeof(answer)) return 2;
            // not synchronized before: this process still has its values from before the other's change
            set(domain, @"firstAgain", valueOf(round, "d"));
            if (round % 3 != 0 && round != ROUNDS - 1) continue; // sometimes several rounds without a look at the result
            struct { NSString *key, *value; } expected[] = {
                { @"first", valueOf(round, "a") }, { @"firstAgain", valueOf(round, "d") }, { @"second", valueOf(round, "b") },
                { [NSString stringWithFormat: @"second%d", round % 7], valueOf(round, "c") },
            };
            for (int i = 0; i < 4; i++) {
                NSString *found = fresh(domain, expected[i].key);
                if (![found isEqual: expected[i].value]) {
                    fprintf(stderr, "FAIL round %d: %s is %s, not %s\n", round, [expected[i].key UTF8String],
                            [[found description] UTF8String], [expected[i].value UTF8String]);
                    failures++;
                }
            }
        }
        close(to[1]);
        waitpid(pid, &status, 0);
        if (status != 0) failures++;
        CFArrayRef keys = CFPreferencesCopyKeyList(domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
        CFPreferencesSetMultiple(NULL, keys, domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
        CFPreferencesAppSynchronize(domain);
        if (keys != NULL) CFRelease(keys);
        printf("%d failures\n", failures);
        return failures != 0;
    }
}
