// Run linked against the candidate CoreFoundation runtime.
// QUIRK test (inference tier) for the opaque constants at the end of CFURLConstants.c: each exists, is a non-empty
// string, and all are distinct. No behaviour is claimed for them.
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
    const CFStringRef keys[] = {
        kCFManagedPreferencesMCXNotificationName,
        kCFPreferencesDidChangeNotificationName,
        kCFPreferencesWebServicesProviderChangedNotificationName,
        kCFServiceControllerServicesChangedNotification,
        _kCFStringFormatMetadataAddedIsolatesKey,
        kCFStringFormatValueTypeKey,
        _kCFSystemVersionShortVersionStringKey,
        _kCFURLApplicationIsIdentifiedGameKey,
        _kCFURLApplicationPrefersGameModeDisabledKey,
        _kCFURLCanSetApplicationIsIdentifiedGameKey,
        _kCFURLCanSetApplicationPrefersGameModeDisabledKey,
        _kCFURLDirectoryHasVisibleContentKey,
        _kCFURLIconEmojiKey,
        _kCFURLIconSymbolNameKey,
        _kCFURLTagColorIndexKey,
        _kCFURLVolumeIsIgnoringOwnershipKey,
        kCFUserNotificationHelpAnchorKey,
        kCFUserNotificationHelpBookKey,
        kCFWebServicesProviderIdentifierKey,
    };
    const size_t count = sizeof(keys) / sizeof(keys[0]);
    CFMutableSetRef seen = CFSetCreateMutable(kCFAllocatorDefault, 0, &kCFTypeSetCallBacks);
    for (size_t i = 0; i < count; i++) {
        assert(keys[i] != NULL && CFGetTypeID(keys[i]) == CFStringGetTypeID() && CFStringGetLength(keys[i]) > 0);
        assert(!CFSetContainsValue(seen, keys[i]));
        CFSetAddValue(seen, keys[i]);
    }
    CFRelease(seen);
    printf("PASS: %zu opaque constants exist and are distinct strings\n", count);
    return 0;
}
