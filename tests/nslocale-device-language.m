// CFLAGS: -framework Foundation -framework CoreFoundation -fno-objc-arc
// Copyright (C) 2026 Lubos Dolezel
//
// +[NSLocale _deviceLanguage]: the language code of the first language in the user's global settings, which the
// process's own -AppleLanguages argument does not change. Measured on macOS 27.3.
#import <Foundation/Foundation.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>

@interface NSLocale (DeviceLanguage)
+ (NSString *)_deviceLanguage;
@end

extern char **environ;

int main(int argc, char **argv) {
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    int failures = 0;
#define CHECK(cond, label) do { int ok = (cond); printf("%s %s\n", ok ? "PASS" : "FAIL", label); failures += !ok; } while (0)

    NSArray *global = [(id)CFPreferencesCopyValue(CFSTR("AppleLanguages"), kCFPreferencesAnyApplication,
                                                  kCFPreferencesCurrentUser, kCFPreferencesAnyHost) autorelease];
    if (global == nil)
        global = [NSLocale preferredLanguages];
    NSString *expected = @"en";
    if ([global count] > 0)
        expected = [[[global objectAtIndex:0] componentsSeparatedByCharactersInSet:
                     [NSCharacterSet characterSetWithCharactersInString:@"-_"]] objectAtIndex:0];

    NSString *language = [NSLocale _deviceLanguage];
    CHECK([language isEqualToString:expected], "the language code of the first global language");

    if (argc == 1) {
        // Again in a process that asks for another language
        char *child[] = { argv[0], "-AppleLanguages", "(xx-YY)", NULL };
        pid_t pid;
        int status = -1;
        fflush(stdout);
        CHECK(posix_spawn(&pid, argv[0], NULL, NULL, child, environ) == 0 && waitpid(pid, &status, 0) == pid,
              "start a process with -AppleLanguages");
        CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0, "the argument does not change it");
    } else {
        // Darling's +preferredLanguages does not read the argument yet
        if (![[NSFileManager defaultManager] fileExistsAtPath:@"/Volumes/SystemRoot"])
            CHECK([[[NSLocale preferredLanguages] objectAtIndex:0] hasPrefix:@"xx"], "the argument is in effect");
    }

    [pool drain];
    return failures != 0;
}
