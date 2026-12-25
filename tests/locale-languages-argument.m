// Copyright (C) 2026 Lubos Dolezel
//
// +[NSLocale preferredLanguages] and CFLocaleCopyPreferredLanguages follow an -AppleLanguages argument, as on macOS;
// a value that is no array is ignored. Values observed on macOS 26.7.3. Run with no arguments.
// CFLAGS: -framework Foundation
#import <Foundation/Foundation.h>
#include <mach-o/dyld.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static int child(const char *argument, const char *expected) {
    char path[4096];
    uint32_t size = sizeof(path);
    if (_NSGetExecutablePath(path, &size) != 0)
        return 1;
    char *argv[] = {path, "-AppleLanguages", (char *)argument, "-expect", (char *)expected, NULL};
    pid_t pid;
    int status = 1;
    if (posix_spawn(&pid, path, NULL, NULL, argv, environ) != 0 || waitpid(pid, &status, 0) != pid)
        return 1;
    return !WIFEXITED(status) || WEXITSTATUS(status) != 0;
}

int main(int argc, char **argv) {
    @autoreleasepool {
        NSArray *languages = [NSLocale preferredLanguages];
        if (argc == 5 && strcmp(argv[3], "-expect") == 0) {
            NSString *got = [languages componentsJoinedByString:@","];
            NSString *cf = [[(NSArray *)CFLocaleCopyPreferredLanguages() autorelease] componentsJoinedByString:@","];
            NSString *expected = [NSString stringWithUTF8String:argv[4]];
            if (![got isEqualToString:expected] || ![cf isEqualToString:got]) {
                printf("FAIL %s: got %s, expected %s\n", argv[2], [got UTF8String], [expected UTF8String]);
                return 1;
            }
            return 0;
        }
        int failures = child("(fr-CA, de)", "fr-CA,de") + child("(en_GB)", "en-GB") + child("()", "");
        failures += child("fr", [[languages componentsJoinedByString:@","] UTF8String]);
        printf("%s\n", failures ? "FAIL" : "PASS");
        return failures != 0;
    }
}
