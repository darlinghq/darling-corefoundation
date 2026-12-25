// Copyright (C) 2026 Lubos Dolezel

#import <Foundation/NSLocale.h>
#import <Foundation/NSString.h>
#import <CoreFoundation/CFLocale.h>
#import <CoreFoundation/CFPreferences.h>
#include <string.h>

@implementation NSLocale (DeviceLanguage)

// Private selector called by system frameworks: the language of the machine, as a bare language code.
// QUIRK: it is the first language of the user's global settings without its region, and neither the
// process's own AppleLanguages (an -AppleLanguages argument) nor an override of +preferredLanguages changes
// it. Observed on macOS 27.3 (black box, tier 2): "cs" with cs-CZ set globally, whatever the process asked for.
// GUESS: a language with a script (zh-Hans) was not measured; only the language code is returned.
// Test: tests/nslocale-device-language.m
+ (NSString *)_deviceLanguage
{
    // CoreFoundation does not link Foundation, so the strings are made with CF calls
    CFStringRef language = NULL;
    CFTypeRef list = CFPreferencesCopyValue(CFSTR("AppleLanguages"), kCFPreferencesAnyApplication,
                                            kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    // Nothing set: what the session's locale gives
    if (list == NULL)
        list = CFLocaleCopyPreferredLanguages();
    if (list != NULL && CFGetTypeID(list) == CFArrayGetTypeID() && CFArrayGetCount(list) > 0) {
        CFTypeRef first = CFArrayGetValueAtIndex(list, 0);
        if (CFGetTypeID(first) == CFStringGetTypeID()) {
            char code[32];
            if (CFStringGetCString(first, code, sizeof(code), kCFStringEncodingUTF8)) {
                code[strcspn(code, "-_")] = '\0';
                if (code[0] != '\0')
                    language = CFStringCreateWithCString(kCFAllocatorDefault, code, kCFStringEncodingUTF8);
            }
        }
    }
    if (list != NULL)
        CFRelease(list);
    return language != NULL ? [(NSString *)language autorelease] : (NSString *)CFSTR("en");
}

@end
