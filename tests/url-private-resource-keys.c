// Run linked against the candidate CoreFoundation runtime.
// QUIRK test for the private URL resource keys defined in CFURLConstants.c (see the QUIRK note there): each exists, is a
// non-empty string, and all are distinct.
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
    const CFStringRef keys[] = {
        _kCFURLApplicationDeviceManagementPolicyKey,
        _kCFURLApplicationIsAppletKey,
        _kCFURLApplicationIsBetaKey,
        _kCFURLApplicationIsPlaceholderKey,
        _kCFURLApplicationPrefersExternalGPUKey,
        _kCFURLApplicationPrefersSafeApertureAppFullScreenCompatibilityKey,
        _kCFURLApplicationPrefersSafeApertureSystemFullScreenCompatibilityKey,
        _kCFURLApplicationPrefersSafeApertureWindowedCompatibilityKey,
        _kCFURLArchitecturesValidOnCurrentSystemKey,
        _kCFURLCanSetApplicationPrefersExternalGPUKey,
        _kCFURLCanSetApplicationPrefersSafeApertureWindowedCompatibilityKey,
        _kCFURLCanSetStrongBindingKey,
        _kCFURLCloudDocsPlaceholderDictionaryKey,
        _kCFURLCloudDocsPlaceholderLogicalNameKey,
        _kCFURLContentTypeKey,
        _kCFURLDeviceRefNumKey,
        _kCFURLFaultLogicalFileIsHiddenKey,
        _kCFURLFileFlagsKey,
        _kCFURLGenerationCountKey,
        _kCFURLHFSTypeCodeKey,
        _kCFURLIsExcludedFromCloudBackupKey,
        _kCFURLIsExcludedFromUnencryptedBackupKey,
        _kCFURLIsRestrictedKey,
        _kCFURLIsSystemAppendKey,
        _kCFURLIsSystemArchivedKey,
        _kCFURLIsSystemDatalessFaultKey,
        _kCFURLIsSystemFirmlinkKey,
        _kCFURLIsSystemNoUnlinkKey,
        _kCFURLIsUserAppendKey,
        _kCFURLIsUserDataVaultKey,
        _kCFURLIsUserNoDumpKey,
        _kCFURLIsUserOpaqueKey,
        _kCFURLIsUserTrackedKey,
        _kCFURLLocalizedNameComponentsKey,
        _kCFURLLocalizedNameWithExtensionsHiddenDictionaryKey,
        _kCFURLPromisePhysicalURLKey,
        _kCFURLStrongBindingKey,
        kCFURLThumbnailDictionaryKey,
        kCFURLThumbnailKey,
        _kCFURLTypeBindingKey,
        kCFURLUbiquitousSharedItemPermissionsKey,
        kCFURLUbiquitousSharedItemRoleKey,
        _kCFURLVolumeDeviceIDKey,
        _kCFURLVolumeIsAirportKey,
        _kCFURLVolumeIsBDVideoKey,
        _kCFURLVolumeIsDVDVideoKey,
        _kCFURLVolumeIsMobileTimeMachineKey,
        _kCFURLVolumeIsNetworkOpticalKey,
        _kCFURLVolumeIsTimeMachineKey,
        _kCFURLVolumeIsVideoDiskKey,
        _kCFURLVolumeOpenFolderURLKey,
        _kCFURLVolumeQuarantinePropertiesKey,
    };
    const size_t count = sizeof(keys) / sizeof(keys[0]);
    CFMutableSetRef seen = CFSetCreateMutable(kCFAllocatorDefault, 0, &kCFTypeSetCallBacks);
    for (size_t i = 0; i < count; i++) {
        assert(keys[i] != NULL && CFGetTypeID(keys[i]) == CFStringGetTypeID() && CFStringGetLength(keys[i]) > 0);
        assert(!CFSetContainsValue(seen, keys[i]));
        CFSetAddValue(seen, keys[i]);
    }
    CFRelease(seen);
    printf("PASS: %zu private URL resource keys exist and are distinct strings\n", count);
    return 0;
}
