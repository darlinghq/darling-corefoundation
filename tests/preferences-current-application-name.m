// CFLAGS: -framework Foundation -fobjc-arc
// kCFPreferencesCurrentApplication and the application's own name are one preference domain: a value set through
// one is seen through the other at once, also without a synchronize.
//
// Build: clang -fobjc-arc -framework Foundation preferences-current-application-name.m
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static id copied(CFStringRef key, CFStringRef app) {
    return CFBridgingRelease(CFPreferencesCopyValue(key, app, kCFPreferencesCurrentUser, kCFPreferencesAnyHost));
}

static id appValue(CFStringRef key, CFStringRef app) {
    return CFBridgingRelease(CFPreferencesCopyAppValue(key, app));
}

int main(void) {
    @autoreleasepool {
        NSString *own = NSBundle.mainBundle.bundleIdentifier ?: NSProcessInfo.processInfo.processName;
        CFStringRef name = (__bridge CFStringRef) own, current = kCFPreferencesCurrentApplication;
        CFStringRef a = CFSTR("preferences-current-application-name-a"), b = CFSTR("preferences-current-application-name-b");
        NSUserDefaults *defaults = NSUserDefaults.standardUserDefaults;

        // Both are looked up before anything is set.
        CHECK(copied(a, name) == nil && copied(a, current) == nil);

        CFPreferencesSetValue(a, CFSTR("1"), current, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
        CHECK([copied(a, name) isEqual: @"1"]);
        CFPreferencesSetValue(b, CFSTR("2"), name, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
        CHECK([copied(b, current) isEqual: @"2"]);

        [defaults setObject: @"3" forKey: (__bridge NSString *) a];
        CHECK([[defaults persistentDomainForName: own][(__bridge NSString *) a] isEqual: @"3"]);

        CFPreferencesSetValue(a, NULL, name, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
        CHECK(copied(a, current) == nil);
        CFPreferencesSetValue(b, NULL, current, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
        CHECK(copied(b, name) == nil);

        // The same through the application's search list, whose values are cached.
        CHECK(appValue(a, name) == nil && appValue(a, current) == nil);
        CFPreferencesSetAppValue(a, CFSTR("4"), current);
        CHECK([appValue(a, name) isEqual: @"4"]);
        CFPreferencesSetAppValue(a, CFSTR("5"), name);
        CHECK([appValue(a, current) isEqual: @"5"]);

        // An application is no suite of its own that could be taken away.
        [defaults removeSuiteNamed: own];
        CHECK([[defaults objectForKey: (__bridge NSString *) a] isEqual: @"5"]);

        CFPreferencesSetAppValue(a, NULL, name);
        CHECK(appValue(a, current) == nil);
        CFPreferencesAppSynchronize(current);
        CHECK(copied(a, name) == nil && copied(b, name) == nil);
    }
    printf("%s\n", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}
