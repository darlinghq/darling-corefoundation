// Run linked against the candidate CoreFoundation runtime.
// QUIRK test for the private URL resource keys defined in CFURLConstants.c (see the QUIRK note there): each exists, is a
// non-empty string equal to the value the key holds on macOS 26.7.3 (read through dlsym there), and all are distinct.
#include <CoreFoundation/CoreFoundation.h>
#include <assert.h>
#include <stdio.h>

extern const CFStringRef _kCFURLApplicationDeviceManagementPolicyKey;
extern const CFStringRef _kCFURLApplicationIsAppletKey;
extern const CFStringRef _kCFURLApplicationIsBetaKey;
extern const CFStringRef _kCFURLApplicationIsPlaceholderKey;
extern const CFStringRef _kCFURLApplicationPrefersExternalGPUKey;
extern const CFStringRef _kCFURLApplicationPrefersSafeApertureAppFullScreenCompatibilityKey;
extern const CFStringRef _kCFURLApplicationPrefersSafeApertureSystemFullScreenCompatibilityKey;
extern const CFStringRef _kCFURLApplicationPrefersSafeApertureWindowedCompatibilityKey;
extern const CFStringRef _kCFURLArchitecturesValidOnCurrentSystemKey;
extern const CFStringRef _kCFURLCanSetApplicationPrefersExternalGPUKey;
extern const CFStringRef _kCFURLCanSetApplicationPrefersSafeApertureWindowedCompatibilityKey;
extern const CFStringRef _kCFURLCanSetStrongBindingKey;
extern const CFStringRef _kCFURLCloudDocsPlaceholderDictionaryKey;
extern const CFStringRef _kCFURLCloudDocsPlaceholderLogicalNameKey;
extern const CFStringRef _kCFURLContentTypeKey;
extern const CFStringRef _kCFURLDeviceRefNumKey;
extern const CFStringRef _kCFURLFaultLogicalFileIsHiddenKey;
extern const CFStringRef _kCFURLFileFlagsKey;
extern const CFStringRef _kCFURLGenerationCountKey;
extern const CFStringRef _kCFURLHFSTypeCodeKey;
extern const CFStringRef _kCFURLIsExcludedFromCloudBackupKey;
extern const CFStringRef _kCFURLIsExcludedFromUnencryptedBackupKey;
extern const CFStringRef _kCFURLIsRestrictedKey;
extern const CFStringRef _kCFURLIsSystemAppendKey;
extern const CFStringRef _kCFURLIsSystemArchivedKey;
extern const CFStringRef _kCFURLIsSystemDatalessFaultKey;
extern const CFStringRef _kCFURLIsSystemFirmlinkKey;
extern const CFStringRef _kCFURLIsSystemNoUnlinkKey;
extern const CFStringRef _kCFURLIsUserAppendKey;
extern const CFStringRef _kCFURLIsUserDataVaultKey;
extern const CFStringRef _kCFURLIsUserNoDumpKey;
extern const CFStringRef _kCFURLIsUserOpaqueKey;
extern const CFStringRef _kCFURLIsUserTrackedKey;
extern const CFStringRef _kCFURLLocalizedNameComponentsKey;
extern const CFStringRef _kCFURLLocalizedNameWithExtensionsHiddenDictionaryKey;
extern const CFStringRef _kCFURLPromisePhysicalURLKey;
extern const CFStringRef _kCFURLStrongBindingKey;
extern const CFStringRef kCFURLThumbnailDictionaryKey;
extern const CFStringRef kCFURLThumbnailKey;
extern const CFStringRef _kCFURLTypeBindingKey;
extern const CFStringRef kCFURLUbiquitousSharedItemPermissionsKey;
extern const CFStringRef kCFURLUbiquitousSharedItemRoleKey;
extern const CFStringRef _kCFURLVolumeDeviceIDKey;
extern const CFStringRef _kCFURLVolumeIsAirportKey;
extern const CFStringRef _kCFURLVolumeIsBDVideoKey;
extern const CFStringRef _kCFURLVolumeIsDVDVideoKey;
extern const CFStringRef _kCFURLVolumeIsMobileTimeMachineKey;
extern const CFStringRef _kCFURLVolumeIsNetworkOpticalKey;
extern const CFStringRef _kCFURLVolumeIsTimeMachineKey;
extern const CFStringRef _kCFURLVolumeIsVideoDiskKey;
extern const CFStringRef _kCFURLVolumeOpenFolderURLKey;
extern const CFStringRef _kCFURLVolumeQuarantinePropertiesKey;

int main(void) {
    const struct { CFStringRef constant; const char *value; } keys[] = {
        { _kCFURLApplicationDeviceManagementPolicyKey, "_NSURLApplicationDeviceManagementPolicyKey" },
        { _kCFURLApplicationIsAppletKey, "_NSURLApplicationIsAppletKey" },
        { _kCFURLApplicationIsBetaKey, "_NSURLApplicationIsBetaKey" },
        { _kCFURLApplicationIsPlaceholderKey, "_NSURLApplicationIsPlaceholderKey" },
        { _kCFURLApplicationPrefersExternalGPUKey, "_NSURLApplicationPrefersExternalGPUKey" },
        { _kCFURLApplicationPrefersSafeApertureAppFullScreenCompatibilityKey, "_NSURLApplicationPrefersSafeApertureAppFullScreenCompatKey" },
        { _kCFURLApplicationPrefersSafeApertureSystemFullScreenCompatibilityKey, "_NSURLApplicationPrefersSafeApertureSystemFullScreenCompatKey" },
        { _kCFURLApplicationPrefersSafeApertureWindowedCompatibilityKey, "_NSURLApplicationPrefersSafeApertureWindowedCompatKey" },
        { _kCFURLArchitecturesValidOnCurrentSystemKey, "_NSURLArchitecturesValidOnCurrentSystemKey" },
        { _kCFURLCanSetApplicationPrefersExternalGPUKey, "_NSURLCanSetApplicationPrefersExternalGPUKey" },
        { _kCFURLCanSetApplicationPrefersSafeApertureWindowedCompatibilityKey, "_NSURLCanSetApplicationPrefersSafeApertureWindowedCompatKey" },
        { _kCFURLCanSetStrongBindingKey, "_NSURLCanSetStrongBindingKey" },
        { _kCFURLCloudDocsPlaceholderDictionaryKey, "_NSURLCloudDocsPlaceholderDictionaryKey" },
        { _kCFURLCloudDocsPlaceholderLogicalNameKey, "_NSURLCloudDocsPlaceholderLogicalNameKey" },
        { _kCFURLContentTypeKey, "NSURLContentTypeKey" },
        { _kCFURLDeviceRefNumKey, "_NSURLDeviceRefNumKey" },
        { _kCFURLFaultLogicalFileIsHiddenKey, "_NSURLFaultLogicalFileIsHiddenKey" },
        { _kCFURLFileFlagsKey, "_NSURLFileFlagsKey" },
        { _kCFURLGenerationCountKey, "_NSURLGenerationCountKey" },
        { _kCFURLHFSTypeCodeKey, "_NSURLHFSTypeCodeKey" },
        { _kCFURLIsExcludedFromCloudBackupKey, "_NSURLIsExcludedFromCloudBackupKey" },
        { _kCFURLIsExcludedFromUnencryptedBackupKey, "_NSURLIsExcludedFromUnencryptedBackupKey" },
        { _kCFURLIsRestrictedKey, "_NSURLIsRestrictedKey" },
        { _kCFURLIsSystemAppendKey, "_NSURLIsSystemAppendKey" },
        { _kCFURLIsSystemArchivedKey, "_NSURLIsSystemArchivedKey" },
        { _kCFURLIsSystemDatalessFaultKey, "_NSURLIsSystemDatalessFaultKey" },
        { _kCFURLIsSystemFirmlinkKey, "_NSURLIsSystemFirmlinkKey" },
        { _kCFURLIsSystemNoUnlinkKey, "_NSURLIsSystemNoUnlinkKey" },
        { _kCFURLIsUserAppendKey, "_NSURLIsUserAppendKey" },
        { _kCFURLIsUserDataVaultKey, "_NSURLIsUserDataVaultKey" },
        { _kCFURLIsUserNoDumpKey, "_NSURLIsUserNoDumpKey" },
        { _kCFURLIsUserOpaqueKey, "_NSURLIsUserOpaqueKey" },
        { _kCFURLIsUserTrackedKey, "_NSURLIsUserTrackedKey" },
        { _kCFURLLocalizedNameComponentsKey, "_NSURLLocalizedNameComponentsKey" },
        { _kCFURLLocalizedNameWithExtensionsHiddenDictionaryKey, "_NSURLLocalizedNameWithExtensionsHiddenDictionaryKey" },
        { _kCFURLPromisePhysicalURLKey, "_NSURLPromisePhysicalURLKey" },
        { _kCFURLStrongBindingKey, "_NSURLStrongBindingKey" },
        { kCFURLThumbnailDictionaryKey, "NSURLThumbnailDictionaryKey" },
        { kCFURLThumbnailKey, "NSURLThumbnailKey" },
        { _kCFURLTypeBindingKey, "_NSURLTypeBindingKey" },
        { kCFURLUbiquitousSharedItemPermissionsKey, "NSURLUbiquitousSharedItemPermissionsKey" },
        { kCFURLUbiquitousSharedItemRoleKey, "NSURLUbiquitousSharedItemRoleKey" },
        { _kCFURLVolumeDeviceIDKey, "_NSURLVolumeDeviceIDKey" },
        { _kCFURLVolumeIsAirportKey, "_NSURLVolumeIsAirportKey" },
        { _kCFURLVolumeIsBDVideoKey, "_NSURLVolumeIsBDVideoKey" },
        { _kCFURLVolumeIsDVDVideoKey, "_NSURLVolumeIsDVDVideoKey" },
        { _kCFURLVolumeIsMobileTimeMachineKey, "_NSURLVolumeIsMobileTimeMachineKey" },
        { _kCFURLVolumeIsNetworkOpticalKey, "_NSURLVolumeIsNetworkOpticalKey" },
        { _kCFURLVolumeIsTimeMachineKey, "_NSURLVolumeIsTimeMachineKey" },
        { _kCFURLVolumeIsVideoDiskKey, "_NSURLVolumeIsVideoDiskKey" },
        { _kCFURLVolumeOpenFolderURLKey, "_NSURLVolumeOpenFolderURLKey" },
        { _kCFURLVolumeQuarantinePropertiesKey, "_NSURLVolumeQuarantinePropertiesKey" },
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
            fprintf(stderr, "FAIL: key %zu is \"%s\", expected \"%s\"\n", i, buffer, keys[i].value);
            return 1;
        }
        CFRelease(expected);
        assert(!CFSetContainsValue(seen, key));
        CFSetAddValue(seen, key);
    }
    CFRelease(seen);
    printf("PASS: %zu private URL resource keys exist, are distinct strings and hold the observed values\n", count);
    return 0;
}
