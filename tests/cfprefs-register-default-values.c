// Copyright (C) 2026 Lubos Dolezel
//
// Guest test (quirk): _CFXPreferencesRegisterDefaultValues. See cfprefs-register-default-values.md.
// A dictionary of defaults registered for the current application is read back through
// CFPreferencesCopyAppValue for any key that has no value set anywhere else, and every value that
// is set (in the application's own domain, in the global domain, in a domain added to the search list
// afterwards) wins over it. Registering again adds keys and replaces
// the value of a key registered before. The first registration is made before the process reads any
// preference, so the application's preferences object is created afterwards and must pick the
// registered defaults up; the application is also read under its process name, and another application
// must not see them.
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void _CFXPreferencesRegisterDefaultValues(CFDictionaryRef defaults);
// to add a domain to the search list after the registration domain is in it
extern void *_CFApplicationPreferencesCreateWithUser(CFStringRef userName, CFStringRef appName);
extern void _CFApplicationPreferencesSetStandardSearchList(void *prefs);
extern CFDictionaryRef _CFApplicationPreferencesCopyRepresentation(void *prefs);
extern void *_CFPreferencesDomainCreate(CFTypeRef context, const void *callBacks);
extern void _CFPreferencesDomainSet(void *domain, CFStringRef key, CFTypeRef value);
extern void _CFApplicationPreferencesAddDomain(void *prefs, void *domain, Boolean addAtTop);
extern const unsigned char __kCFVolatileDomainCallBacks;

static int failures;

static void report(const char *name, int ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok)
        failures++;
}

static int has(CFStringRef key, CFTypeRef expected)
{
    CFPropertyListRef value = CFPreferencesCopyAppValue(key, kCFPreferencesCurrentApplication);
    int ok = expected == NULL ? value == NULL : value != NULL && CFEqual(value, expected);
    if (value)
        CFRelease(value);
    return ok;
}

static CFDictionaryRef dict1(CFStringRef k1, CFTypeRef v1, CFStringRef k2, CFTypeRef v2)
{
    const void *keys[] = { k1, k2 };
    const void *values[] = { v1, v2 };
    return CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
}

static int hasFor(CFStringRef app, CFStringRef key, CFTypeRef expected)
{
    CFPropertyListRef value = CFPreferencesCopyAppValue(key, app);
    int ok = expected == NULL ? value == NULL : value != NULL && CFEqual(value, expected);
    if (value)
        CFRelease(value);
    return ok;
}

int main(void)
{
    CFStringRef a = CFSTR("RegisterDefaultsTestA"), b = CFSTR("RegisterDefaultsTestB"), c = CFSTR("RegisterDefaultsTestC");
    CFStringRef d = CFSTR("RegisterDefaultsTestD");
    int one = 1, two = 2;
    CFNumberRef n1 = CFNumberCreate(NULL, kCFNumberIntType, &one), n2 = CFNumberCreate(NULL, kCFNumberIntType, &two);

    // before any other preferences call: the preferences object of the application does not exist yet
    CFDictionaryRef first = dict1(a, CFSTR("first"), b, n1);
    _CFXPreferencesRegisterDefaultValues(first);
    report("a registered string default is read", has(a, CFSTR("first")));
    report("a registered number default is read", has(b, n1));

    CFStringRef processName = CFStringCreateWithCString(NULL, getprogname(), kCFStringEncodingUTF8);
    CFBundleRef mainBundle = CFBundleGetMainBundle();
    CFStringRef bundleId = mainBundle ? CFBundleGetIdentifier(mainBundle) : NULL;
    report("the application is also read under the name its preferences go by",
        hasFor(bundleId && CFStringGetLength(bundleId) ? bundleId : processName, a, CFSTR("first")));
    report("another application does not see the defaults", hasFor(CFSTR("org.darlinghq.test.other-app"), a, NULL));
    report("a key that was not registered has no value", has(c, NULL) && has(d, NULL));

    CFPreferencesSetAppValue(a, CFSTR("set"), kCFPreferencesCurrentApplication);
    report("a value set for the application wins over the default", has(a, CFSTR("set")));
    CFPreferencesSetAppValue(a, NULL, kCFPreferencesCurrentApplication);
    report("removing the set value brings the default back", has(a, CFSTR("first")));

    CFPreferencesSetValue(b, CFSTR("global"), kCFPreferencesAnyApplication, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    report("a value set in the global domain wins over the default", has(b, CFSTR("global")));
    CFPreferencesSetValue(b, NULL, kCFPreferencesAnyApplication, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    report("removing the global value brings the default back", has(b, n1));

    CFDictionaryRef second = dict1(b, n2, c, CFSTR("third"));
    _CFXPreferencesRegisterDefaultValues(second);
    report("registering again replaces the default of a key registered before", has(b, n2));
    report("registering again adds the new keys", has(c, CFSTR("third")));
    report("registering again keeps the keys it does not name", has(a, CFSTR("first")));

    _CFXPreferencesRegisterDefaultValues(NULL);
    report("registering NULL changes nothing", has(a, CFSTR("first")) && has(b, n2));

    // a domain appended to the search list after the registration domain is still above it
    void *prefs = _CFApplicationPreferencesCreateWithUser(kCFPreferencesCurrentUser, kCFPreferencesCurrentApplication);
    _CFApplicationPreferencesSetStandardSearchList(prefs);
    void *late = _CFPreferencesDomainCreate(NULL, &__kCFVolatileDomainCallBacks);
    _CFPreferencesDomainSet(late, a, CFSTR("late"));
    _CFApplicationPreferencesAddDomain(prefs, late, false);
    CFDictionaryRef representation = _CFApplicationPreferencesCopyRepresentation(prefs);
    CFTypeRef seen = representation ? CFDictionaryGetValue(representation, a) : NULL;
    report("a domain added after the registration domain wins over the default", seen && CFEqual(seen, CFSTR("late")));
    CFTypeRef other = representation ? CFDictionaryGetValue(representation, c) : NULL;
    report("the registration domain is still in the search list", other && CFEqual(other, CFSTR("third")));
    if (representation)
        CFRelease(representation);

    CFRelease(first);
    CFRelease(second);
    CFRelease(n1);
    CFRelease(n2);
    CFRelease(processName);
    printf(failures ? "FAILED: %d\n" : "OK\n", failures);
    return failures != 0;
}
