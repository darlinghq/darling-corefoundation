// Command-line arguments win over every other preference and are found for every application name. On macOS 26.7.3
// CoreFoundation finds the arguments itself, so the test starts itself again with one; in Darling, Foundation hands them over.
// Prints PASS, or the failures with a non-zero exit status.
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <unistd.h>

#define KEY CFSTR("DarlingTestArgument")
#define CURRENT kCFPreferencesCurrentApplication

extern CFPropertyListRef _CFPreferencesCopyAppValueWithContainer(CFStringRef key, CFStringRef appName, CFStringRef container);
extern void _CFXPreferencesRegisterDefaultValues(CFDictionaryRef defaults);
extern Boolean CFPreferencesAppValueIsForced(CFStringRef key, CFStringRef appName);
extern void CFPreferencesFlushCaches(void);

static int failures;
#define CHECK(condition) do { if (!(condition)) { printf("FAIL line %d: %s\n", __LINE__, #condition); failures++; } } while (0)

static Boolean is(CFPropertyListRef value, CFStringRef expected) {
    Boolean result = value && expected ? CFEqual(value, expected) : !value && !expected;
    if (value) CFRelease(value);
    return result;
}

static CFDictionaryRef entry(CFTypeRef key, CFTypeRef value) {
    return CFDictionaryCreate(NULL, (const void **)&key, (const void **)&value, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
}

static void checkEverywhere(CFStringRef expected) {
    CHECK(is(CFPreferencesCopyAppValue(KEY, CURRENT), expected));
    CHECK(is(CFPreferencesCopyAppValue(KEY, CFSTR("org.darlinghq.test.other-app")), expected));
    CHECK(is(_CFPreferencesCopyAppValueWithContainer(KEY, CFSTR("org.darlinghq.test.other-app"), CFSTR("/tmp/darling-no-container")), expected));
}

int main(int argc, char **argv) {
    if (argc == 1) {
        execv(argv[0], (char *[]){ argv[0], "-DarlingTestArgument", "given", NULL });
        perror("execv");
        return 1;
    }
    void (*replace)(CFDictionaryRef) = (void (*)(CFDictionaryRef))dlsym(RTLD_DEFAULT, "_CFPreferencesReplaceArguments");
    if (replace) {
        checkEverywhere(NULL); // the readers have cached that there is no value
        replace(entry(KEY, CFSTR("given")));
    }
    checkEverywhere(CFSTR("given"));

    CFPreferencesSetAppValue(KEY, CFSTR("stored"), CURRENT);
    _CFXPreferencesRegisterDefaultValues(entry(KEY, CFSTR("registered")));
    checkEverywhere(CFSTR("given"));
    CHECK(is(CFPreferencesCopyValue(KEY, CURRENT, kCFPreferencesCurrentUser, kCFPreferencesAnyHost), CFSTR("stored")));
    CHECK(!CFPreferencesAppValueIsForced(KEY, CURRENT));

    CFPreferencesSetAppValue(KEY, NULL, CURRENT);
    CFPreferencesAppSynchronize(CURRENT);
    CFPreferencesFlushCaches();
    checkEverywhere(CFSTR("given"));

    if (replace) {
        CFMutableStringRef text = CFStringCreateMutableCopy(NULL, 0, CFSTR("next"));
        replace(entry(KEY, text));
        CFStringAppend(text, CFSTR(" changed later"));
        checkEverywhere(CFSTR("next"));
        CFDictionaryRef numberKey = entry(kCFBooleanTrue, CFSTR("x")); // not a property list
        replace(entry(KEY, numberKey));
        CFPropertyListRef found = CFPreferencesCopyAppValue(KEY, CURRENT);
        CHECK(found && CFEqual(found, numberKey));
        replace(NULL);
        checkEverywhere(CFSTR("registered"));
        ((void (*)(CFDictionaryRef))dlsym(RTLD_DEFAULT, "_CFPreferencesReplaceRegisteredDefaults"))(entry(CFSTR("DarlingTestOther"), CFSTR("x")));
        checkEverywhere(NULL);
    }
    puts(failures ? "FAILED" : "PASS");
    return failures != 0;
}
