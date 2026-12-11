// Run linked against the candidate CoreFoundation runtime.
// QUIRK test for the opaque constants at the end of CFURLConstants.c: each exists, is a non-empty string equal to the
// value the constant holds on macOS 26.7.3 (read through dlsym there), and all are distinct.
#include <CoreFoundation/CoreFoundation.h>
#include <assert.h>
#include <stdio.h>

extern const CFStringRef kCFManagedPreferencesMCXNotificationName;
extern const CFStringRef kCFPreferencesDidChangeNotificationName;
extern const CFStringRef kCFPreferencesWebServicesProviderChangedNotificationName;
extern const CFStringRef kCFServiceControllerServicesChangedNotification;
extern const CFStringRef _kCFStringFormatMetadataAddedIsolatesKey;
extern const CFStringRef kCFStringFormatValueTypeKey;
extern const CFStringRef _kCFSystemVersionShortVersionStringKey;
extern const CFStringRef _kCFURLApplicationIsIdentifiedGameKey;
extern const CFStringRef _kCFURLApplicationPrefersGameModeDisabledKey;
extern const CFStringRef _kCFURLCanSetApplicationIsIdentifiedGameKey;
extern const CFStringRef _kCFURLCanSetApplicationPrefersGameModeDisabledKey;
extern const CFStringRef _kCFURLDirectoryHasVisibleContentKey;
extern const CFStringRef _kCFURLIconEmojiKey;
extern const CFStringRef _kCFURLIconSymbolNameKey;
extern const CFStringRef _kCFURLTagColorIndexKey;
extern const CFStringRef _kCFURLVolumeIsIgnoringOwnershipKey;
extern const CFStringRef kCFUserNotificationHelpAnchorKey;
extern const CFStringRef kCFUserNotificationHelpBookKey;
extern const CFStringRef kCFWebServicesProviderIdentifierKey;

int main(void) {
    const struct { CFStringRef constant; const char *value; } keys[] = {
        { kCFManagedPreferencesMCXNotificationName, "com.apple.MCX.preferencesChanged" },
        { kCFPreferencesDidChangeNotificationName, "com.apple.CFPreferences._didChange" },
        { kCFPreferencesWebServicesProviderChangedNotificationName, "com.apple.CFPreferences.WebServices._didChange" },
        { kCFServiceControllerServicesChangedNotification, "NSServicesChangedNotification" },
        { _kCFStringFormatMetadataAddedIsolatesKey, "AddedIsolates" },
        { kCFStringFormatValueTypeKey, "NSStringFormatValueTypeKey" },
        { _kCFSystemVersionShortVersionStringKey, "ShortVersionString" },
        { _kCFURLApplicationIsIdentifiedGameKey, "_NSURLApplicationIsIdentifiedGameKey" },
        { _kCFURLApplicationPrefersGameModeDisabledKey, "_NSURLApplicationPrefersGameModeDisabledKey" },
        { _kCFURLCanSetApplicationIsIdentifiedGameKey, "_NSURLCanSetApplicationIsIdentifiedGameKey" },
        { _kCFURLCanSetApplicationPrefersGameModeDisabledKey, "_NSURLCanSetApplicationPrefersGameModeDisabledKey" },
        { _kCFURLDirectoryHasVisibleContentKey, "_NSURLDirectoryHasVisibleContentKey" },
        { _kCFURLIconEmojiKey, "_NSURLIconEmojiKey" },
        { _kCFURLIconSymbolNameKey, "_NSURLIconSymbolNameKey" },
        { _kCFURLTagColorIndexKey, "_NSURLTagColorIndexKey" },
        { _kCFURLVolumeIsIgnoringOwnershipKey, "_NSURLVolumeIsIgnoringOwnershipKey" },
        { kCFUserNotificationHelpAnchorKey, "HelpAnchor" },
        { kCFUserNotificationHelpBookKey, "HelpBook" },
        { kCFWebServicesProviderIdentifierKey, "NSProviderIdentifier" },
    };
    const size_t count = sizeof(keys) / sizeof(keys[0]);
    CFMutableSetRef seen = CFSetCreateMutable(kCFAllocatorDefault, 0, &kCFTypeSetCallBacks);
    for (size_t i = 0; i < count; i++) {
        CFStringRef key = keys[i].constant;
        assert(key != NULL && CFGetTypeID(key) == CFStringGetTypeID() && CFStringGetLength(key) > 0);
        CFStringRef expected = CFStringCreateWithCString(kCFAllocatorDefault, keys[i].value, kCFStringEncodingUTF8);
        if (!CFEqual(key, expected)) {
            char buffer[256];
            CFStringGetCString(key, buffer, sizeof(buffer), kCFStringEncodingUTF8);
            fprintf(stderr, "FAIL: constant %zu is \"%s\", expected \"%s\"\n", i, buffer, keys[i].value);
            return 1;
        }
        CFRelease(expected);
        assert(!CFSetContainsValue(seen, key));
        CFSetAddValue(seen, key);
    }
    CFRelease(seen);
    printf("PASS: %zu opaque constants exist, are distinct strings and hold the observed values\n", count);
    return 0;
}
