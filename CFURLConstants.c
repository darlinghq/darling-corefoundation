#include <CoreFoundation/CFString.h>

const CFStringRef kCFURLNameKey = CFSTR("NSURLNameKey");
const CFStringRef kCFURLLocalizedNameKey = CFSTR("NSURLLocalizedNameKey");
const CFStringRef kCFURLIsRegularFileKey = CFSTR("NSURLIsRegularFileKey");
const CFStringRef kCFURLIsDirectoryKey = CFSTR("NSURLIsDirectoryKey");
const CFStringRef kCFURLIsSymbolicLinkKey = CFSTR("NSURLIsSymbolicLinkKey");
const CFStringRef kCFURLIsVolumeKey = CFSTR("NSURLIsVolumeKey");
const CFStringRef kCFURLIsPackageKey = CFSTR("NSURLIsPackageKey");
const CFStringRef kCFURLIsSystemImmutableKey = CFSTR("NSURLIsSystemImmutableKey");
const CFStringRef kCFURLIsUserImmutableKey = CFSTR("NSURLIsUserImmutableKey");
const CFStringRef kCFURLIsHiddenKey = CFSTR("NSURLIsHiddenKey");
const CFStringRef kCFURLHasHiddenExtensionKey = CFSTR("NSURLHasHiddenExtensionKey");
const CFStringRef kCFURLCreationDateKey = CFSTR("NSURLCreationDateKey");
const CFStringRef kCFURLContentAccessDateKey = CFSTR("NSURLContentAccessDateKey");
const CFStringRef kCFURLContentModificationDateKey = CFSTR("NSURLContentModificationDateKey");
const CFStringRef kCFURLAttributeModificationDateKey = CFSTR("NSURLAttributeModificationDateKey");
const CFStringRef kCFURLLinkCountKey = CFSTR("NSURLLinkCountKey");
const CFStringRef kCFURLParentDirectoryURLKey = CFSTR("NSURLParentDirectoryURLKey");
const CFStringRef kCFURLVolumeURLKey = CFSTR("NSURLVolumeURLKey");
const CFStringRef kCFURLTypeIdentifierKey = CFSTR("NSURLTypeIdentifierKey");
const CFStringRef kCFURLLocalizedTypeDescriptionKey = CFSTR("NSURLLocalizedTypeDescriptionKey");
const CFStringRef kCFURLLabelNumberKey = CFSTR("NSURLLabelNumberKey");
const CFStringRef kCFURLLabelColorKey = CFSTR("kCFURLLabelColorKey");
const CFStringRef kCFURLLocalizedLabelKey = CFSTR("NSURLLocalizedLabelKey");
const CFStringRef kCFURLEffectiveIconKey = CFSTR("kCFURLEffectiveIconKey");
const CFStringRef kCFURLCustomIconKey = CFSTR("kCFURLCustomIconKey");
const CFStringRef kCFURLFileResourceIdentifierKey = CFSTR("NSURLFileResourceIdentifierKey");
// Value printed from the constant of macOS's own CoreFoundation; name from the public CFURL.h.
const CFStringRef kCFURLCanonicalPathKey = CFSTR("NSURLCanonicalPathKey");
const CFStringRef kCFURLVolumeIdentifierKey = CFSTR("NSURLVolumeIdentifierKey");
const CFStringRef kCFURLPreferredIOBlockSizeKey = CFSTR("NSURLPreferredIOBlockSizeKey");
const CFStringRef kCFURLIsReadableKey = CFSTR("NSURLIsReadableKey");
const CFStringRef kCFURLIsWritableKey = CFSTR("NSURLIsWritableKey");
const CFStringRef kCFURLIsExecutableKey = CFSTR("NSURLIsExecutableKey");
const CFStringRef kCFURLFileSecurityKey = CFSTR("NSURLFileSecurityKey");
const CFStringRef kCFURLIsExcludedFromBackupKey = CFSTR("NSURLIsExcludedFromBackupKey");
const CFStringRef kCFURLPathKey = CFSTR("_NSURLPathKey");
const CFStringRef kCFURLIsMountTriggerKey = CFSTR("NSURLIsMountTriggerKey");
const CFStringRef kCFURLFileResourceTypeKey = CFSTR("NSURLFileResourceTypeKey");
const CFStringRef kCFURLFileResourceTypeNamedPipe = CFSTR("NSURLFileResourceTypeNamedPipe");
const CFStringRef kCFURLFileResourceTypeCharacterSpecial = CFSTR("NSURLFileResourceTypeCharacterSpecial");
const CFStringRef kCFURLFileResourceTypeDirectory = CFSTR("NSURLFileResourceTypeDirectory");
const CFStringRef kCFURLFileResourceTypeBlockSpecial = CFSTR("NSURLFileResourceTypeBlockSpecial");
const CFStringRef kCFURLFileResourceTypeRegular = CFSTR("NSURLFileResourceTypeRegular");
const CFStringRef kCFURLFileResourceTypeSymbolicLink = CFSTR("NSURLFileResourceTypeSymbolicLink");
const CFStringRef kCFURLFileResourceTypeSocket = CFSTR("NSURLFileResourceTypeSocket");
const CFStringRef kCFURLFileResourceTypeUnknown = CFSTR("NSURLFileResourceTypeUnknown");
const CFStringRef kCFURLFileSizeKey = CFSTR("NSURLFileSizeKey");
const CFStringRef kCFURLFileAllocatedSizeKey = CFSTR("NSURLFileAllocatedSizeKey");
const CFStringRef kCFURLTotalFileSizeKey = CFSTR("NSURLTotalFileSizeKey");
const CFStringRef kCFURLTotalFileAllocatedSizeKey = CFSTR("NSURLTotalFileAllocatedSizeKey");
const CFStringRef kCFURLIsAliasFileKey = CFSTR("NSURLIsAliasFileKey");
const CFStringRef kCFURLVolumeLocalizedFormatDescriptionKey = CFSTR("NSURLVolumeLocalizedFormatDescriptionKey");
const CFStringRef kCFURLVolumeTotalCapacityKey = CFSTR("NSURLVolumeTotalCapacityKey");
const CFStringRef kCFURLVolumeAvailableCapacityKey = CFSTR("NSURLVolumeAvailableCapacityKey");
const CFStringRef kCFURLVolumeAvailableCapacityForImportantUsageKey = CFSTR("NSURLVolumeAvailableCapacityForImportantUsageKey");
const CFStringRef kCFURLVolumeResourceCountKey = CFSTR("NSURLVolumeResourceCountKey");
const CFStringRef kCFURLVolumeSupportsPersistentIDsKey = CFSTR("NSURLVolumeSupportsPersistentIDsKey");
const CFStringRef kCFURLVolumeSupportsSymbolicLinksKey = CFSTR("NSURLVolumeSupportsSymbolicLinksKey");
const CFStringRef kCFURLVolumeSupportsHardLinksKey = CFSTR("NSURLVolumeSupportsHardLinksKey");
const CFStringRef kCFURLVolumeSupportsJournalingKey = CFSTR("NSURLVolumeSupportsJournalingKey");
const CFStringRef kCFURLVolumeIsJournalingKey = CFSTR("NSURLVolumeIsJournalingKey");
const CFStringRef kCFURLVolumeSupportsSparseFilesKey = CFSTR("NSURLVolumeSupportsSparseFilesKey");
const CFStringRef kCFURLVolumeSupportsZeroRunsKey = CFSTR("NSURLVolumeSupportsZeroRunsKey");
const CFStringRef kCFURLVolumeSupportsCaseSensitiveNamesKey = CFSTR("NSURLVolumeSupportsCaseSensitiveNamesKey");
const CFStringRef kCFURLVolumeSupportsCasePreservedNamesKey = CFSTR("NSURLVolumeSupportsCasePreservedNamesKey");
const CFStringRef kCFURLVolumeSupportsRootDirectoryDatesKey = CFSTR("NSURLVolumeSupportsRootDirectoryDatesKey");
const CFStringRef kCFURLVolumeSupportsVolumeSizesKey = CFSTR("NSURLVolumeSupportsVolumeSizesKey");
const CFStringRef kCFURLVolumeSupportsRenamingKey = CFSTR("NSURLVolumeSupportsRenamingKey");
const CFStringRef kCFURLVolumeSupportsAdvisoryFileLockingKey = CFSTR("NSURLVolumeSupportsAdvisoryFileLockingKey");
const CFStringRef kCFURLVolumeSupportsExtendedSecurityKey = CFSTR("NSURLVolumeSupportsExtendedSecurityKey");
const CFStringRef kCFURLVolumeSupportsCompressionKey = CFSTR("NSURLVolumeSupportsCompressionKey");
const CFStringRef kCFURLVolumeSupportsFileCloningKey = CFSTR("NSURLVolumeSupportsFileCloningKey");
const CFStringRef kCFURLVolumeSupportsSwapRenamingKey = CFSTR("NSURLVolumeSupportsSwapRenamingKey");
const CFStringRef kCFURLVolumeSupportsExclusiveRenamingKey = CFSTR("NSURLVolumeSupportsExclusiveRenamingKey");
const CFStringRef kCFURLVolumeSupportsImmutableFilesKey = CFSTR("NSURLVolumeSupportsImmutableFilesKey");
const CFStringRef kCFURLVolumeSupportsAccessPermissionsKey = CFSTR("NSURLVolumeSupportsAccessPermissionsKey");
const CFStringRef kCFURLVolumeSupportsFileProtectionKey = CFSTR("NSURLVolumeSupportsFileProtectionKey");
const CFStringRef kCFURLVolumeIsBrowsableKey = CFSTR("NSURLVolumeIsBrowsableKey");
const CFStringRef kCFURLVolumeMaximumFileSizeKey = CFSTR("NSURLVolumeMaximumFileSizeKey");
const CFStringRef kCFURLVolumeIsEjectableKey = CFSTR("NSURLVolumeIsEjectableKey");
const CFStringRef kCFURLVolumeIsRemovableKey = CFSTR("NSURLVolumeIsRemovableKey");
const CFStringRef kCFURLVolumeIsInternalKey = CFSTR("NSURLVolumeIsInternalKey");
const CFStringRef kCFURLVolumeIsAutomountedKey = CFSTR("NSURLVolumeIsAutomountedKey");
const CFStringRef kCFURLVolumeIsLocalKey = CFSTR("NSURLVolumeIsLocalKey");
const CFStringRef kCFURLVolumeIsReadOnlyKey = CFSTR("NSURLVolumeIsReadOnlyKey");
const CFStringRef kCFURLVolumeCreationDateKey = CFSTR("NSURLVolumeCreationDateKey");
const CFStringRef kCFURLVolumeURLForRemountingKey = CFSTR("NSURLVolumeURLForRemountingKey");
const CFStringRef kCFURLVolumeUUIDStringKey = CFSTR("NSURLVolumeUUIDStringKey");
const CFStringRef kCFURLVolumeNameKey = CFSTR("NSURLVolumeNameKey");
const CFStringRef kCFURLVolumeLocalizedNameKey = CFSTR("NSURLVolumeLocalizedNameKey");
const CFStringRef kCFURLIsUbiquitousItemKey = CFSTR("NSURLIsUbiquitousItemKey");
const CFStringRef kCFURLUbiquitousItemHasUnresolvedConflictsKey = CFSTR("NSURLUbiquitousItemHasUnresolvedConflictsKey");
const CFStringRef kCFURLUbiquitousItemIsDownloadedKey = CFSTR("NSURLUbiquitousItemIsDownloadedKey");
const CFStringRef kCFURLUbiquitousItemIsDownloadingKey = CFSTR("NSURLUbiquitousItemIsDownloadingKey");
const CFStringRef kCFURLUbiquitousItemIsUploadedKey = CFSTR("NSURLUbiquitousItemIsUploadedKey");
const CFStringRef kCFURLUbiquitousItemIsUploadingKey = CFSTR("NSURLUbiquitousItemIsUploadingKey");
const CFStringRef kCFURLUbiquitousItemPercentDownloadedKey = CFSTR("NSURLUbiquitousItemPercentDownloadedKey");
const CFStringRef kCFURLUbiquitousItemPercentUploadedKey = CFSTR("NSURLUbiquitousItemPercentUploadedKey");
const CFStringRef kCFURLUbiquitousItemDownloadingStatusKey = CFSTR("NSURLUbiquitousItemDownloadingStatusKey");
const CFStringRef kCFURLUbiquitousItemDownloadingErrorKey = CFSTR("NSURLUbiquitousItemDownloadingErrorKey");
const CFStringRef kCFURLUbiquitousItemUploadingErrorKey = CFSTR("NSURLUbiquitousItemUploadingErrorKey");
const CFStringRef kCFURLUbiquitousItemDownloadingStatusNotDownloaded = CFSTR("NSURLUbiquitousItemDownloadingStatusNotDownloaded");
const CFStringRef kCFURLUbiquitousItemDownloadingStatusDownloaded = CFSTR("NSURLUbiquitousItemDownloadingStatusDownloaded");
const CFStringRef kCFURLUbiquitousItemDownloadingStatusCurrent = CFSTR("NSURLUbiquitousItemDownloadingStatusCurrent");

const CFStringRef _kCFURLAccessControlListKey = CFSTR("_NSURLAccessControlListKey");
const CFStringRef _kCFURLApplicationCategoriesKey = CFSTR("_NSURLApplicationCategoriesKey");
const CFStringRef _kCFURLApplicationHighResolutionModeIsMagnifiedKey = CFSTR("_NSURLApplicationHighResolutionModeIsMagnifiedKey");
const CFStringRef _kCFURLApplicationNapIsDisabledKey = CFSTR("_NSURLApplicationNapIsDisabledKey");
const CFStringRef _kCFURLBundleIdentifierKey = CFSTR("_NSURLBundleIdentifierKey");
const CFStringRef _kCFURLCanSetApplicationHighResolutionModeIsMagnifiedKey = CFSTR("_NSURLCanSetApplicationHighResolutionModeIsMagnifiedKey");
const CFStringRef _kCFURLCanSetApplicationNapIsDisabledKey = CFSTR("_NSURLCanSetApplicationNapIsDisabledKey");
const CFStringRef _kCFURLCanSetHiddenExtensionKey = CFSTR("_NSURLCanSetHiddenExtensionKey");
const CFStringRef _kCFURLCompleteMountURLKey = CFSTR("NSURLVolumeURLForRemountingKey");
const CFStringRef _kCFURLCustomIconImageDataKey = CFSTR("_NSURLCustomIconImageDataKey");
const CFStringRef _kCFURLDiskImageBackingURLKey = CFSTR("_NSURLDiskImageBackingURLKey");
const CFStringRef _kCFURLDistinctLocalizedNameKey = CFSTR("_NSURLDistinctLocalizedNameKey");
const CFStringRef _kCFURLEffectiveIconFlattenedReferenceDataKey = CFSTR("_NSURLEffectiveIconFlattenedReferenceDataKey");
const CFStringRef _kCFURLEffectiveIconImageDataKey = CFSTR("_NSURLEffectiveIconImageDataKey");
const CFStringRef _kCFURLFileAllocatedSizeOfResourceForkKey = CFSTR("_NSURLFileAllocatedSizeOfResourceForkKey");
const CFStringRef _kCFURLFileIDKey = CFSTR("_NSURLFileIDKey");
const CFStringRef _kCFURLFilePathKey = CFSTR("_NSURLFilePathKey");
const CFStringRef _kCFURLFileSecurityKey = CFSTR("NSURLFileSecurityKey");
const CFStringRef _kCFURLFileSizeOfResourceForkKey = CFSTR("_NSURLFileSizeOfResourceForkKey");
const CFStringRef _kCFURLFinderInfoKey = CFSTR("_NSURLFinderInfoKey");
const CFStringRef _kCFURLGroupIDKey = CFSTR("_NSURLGroupIDKey");
const CFStringRef _kCFURLInodeNumberKey = CFSTR("_NSURLInodeNumberKey");
const CFStringRef _kCFURLIsApplicationKey = CFSTR("_NSURLIsApplicationKey");
// QUIRK: _kCFURLApplicationHasSupportedFormatKey is not in Apple's public SDK headers; only its name and meaning come from an
// open-source declaration (swift-corelibs-foundation CFURLPriv.h:141, Apache-2.0, Swift 6.3.3 toolchain: "the item is an
// application that can be executed on the current system", CFBoolean). Cache code reads the constant; its string is this
// file's own naming, not a claim about Apple's value. Like the other application keys here, no value is computed for it.
// Test: tests/url-application-has-supported-format-key.c
const CFStringRef _kCFURLApplicationHasSupportedFormatKey = CFSTR("_NSURLApplicationHasSupportedFormatKey");

// QUIRK: the private URL resource keys below are not in Apple's public SDK headers (the two kCFURLThumbnail* and the two
// kCFURLUbiquitousSharedItem* ones are declared in include/CoreFoundation/CFURLPriv.h but were never defined before this change);
// cache code of other frameworks reads them. Only
// their names and meanings come from open-source declarations: swift-corelibs-foundation CFURLPriv.h (Apache-2.0, Swift
// 6.3.3 toolchain, usr/lib/swift/CoreFoundation/CFURLPriv.h, lines 84, 87, 90, 93, 99, 102, 105, 108, 111, 114, 117, 120, 123, 126, 132, 135, 138, 174, 206, 230, 233, 236, 247, 250, 253, 256, 260, 261, 262, 263, 266, 269, 272, 275, 278, 361, 364, 373, 376, 379, 382, 385, 388, 391, 394, 403, 406, 431, 433, 439, 440, 445).
// Their strings are the values the constants hold on macOS 26.7.3, read through dlsym there (black-box observation, evidence
// tier 2): almost all follow this file's _NSURL...Key naming, four Safe Aperture keys abbreviate Compatibility to Compat, and
// _kCFURLContentTypeKey holds the public NSURLContentTypeKey string. No value is computed for them yet.
// Test: tests/url-private-resource-keys.c
const CFStringRef _kCFURLApplicationDeviceManagementPolicyKey = CFSTR("_NSURLApplicationDeviceManagementPolicyKey");
const CFStringRef _kCFURLApplicationIsAppletKey = CFSTR("_NSURLApplicationIsAppletKey");
const CFStringRef _kCFURLApplicationIsBetaKey = CFSTR("_NSURLApplicationIsBetaKey");
const CFStringRef _kCFURLApplicationIsPlaceholderKey = CFSTR("_NSURLApplicationIsPlaceholderKey");
const CFStringRef _kCFURLApplicationPrefersExternalGPUKey = CFSTR("_NSURLApplicationPrefersExternalGPUKey");
const CFStringRef _kCFURLApplicationPrefersSafeApertureAppFullScreenCompatibilityKey = CFSTR("_NSURLApplicationPrefersSafeApertureAppFullScreenCompatKey");
const CFStringRef _kCFURLApplicationPrefersSafeApertureSystemFullScreenCompatibilityKey = CFSTR("_NSURLApplicationPrefersSafeApertureSystemFullScreenCompatKey");
const CFStringRef _kCFURLApplicationPrefersSafeApertureWindowedCompatibilityKey = CFSTR("_NSURLApplicationPrefersSafeApertureWindowedCompatKey");
const CFStringRef _kCFURLArchitecturesValidOnCurrentSystemKey = CFSTR("_NSURLArchitecturesValidOnCurrentSystemKey");
const CFStringRef _kCFURLCanSetApplicationPrefersExternalGPUKey = CFSTR("_NSURLCanSetApplicationPrefersExternalGPUKey");
const CFStringRef _kCFURLCanSetApplicationPrefersSafeApertureWindowedCompatibilityKey = CFSTR("_NSURLCanSetApplicationPrefersSafeApertureWindowedCompatKey");
const CFStringRef _kCFURLCanSetStrongBindingKey = CFSTR("_NSURLCanSetStrongBindingKey");
const CFStringRef _kCFURLCloudDocsPlaceholderDictionaryKey = CFSTR("_NSURLCloudDocsPlaceholderDictionaryKey");
const CFStringRef _kCFURLCloudDocsPlaceholderLogicalNameKey = CFSTR("_NSURLCloudDocsPlaceholderLogicalNameKey");
const CFStringRef _kCFURLContentTypeKey = CFSTR("NSURLContentTypeKey");
const CFStringRef _kCFURLDeviceRefNumKey = CFSTR("_NSURLDeviceRefNumKey");
const CFStringRef _kCFURLFaultLogicalFileIsHiddenKey = CFSTR("_NSURLFaultLogicalFileIsHiddenKey");
const CFStringRef _kCFURLFileFlagsKey = CFSTR("_NSURLFileFlagsKey");
const CFStringRef _kCFURLGenerationCountKey = CFSTR("_NSURLGenerationCountKey");
const CFStringRef _kCFURLHFSTypeCodeKey = CFSTR("_NSURLHFSTypeCodeKey");
const CFStringRef _kCFURLIsExcludedFromCloudBackupKey = CFSTR("_NSURLIsExcludedFromCloudBackupKey");
const CFStringRef _kCFURLIsExcludedFromUnencryptedBackupKey = CFSTR("_NSURLIsExcludedFromUnencryptedBackupKey");
const CFStringRef _kCFURLIsRestrictedKey = CFSTR("_NSURLIsRestrictedKey");
const CFStringRef _kCFURLIsSystemAppendKey = CFSTR("_NSURLIsSystemAppendKey");
const CFStringRef _kCFURLIsSystemArchivedKey = CFSTR("_NSURLIsSystemArchivedKey");
const CFStringRef _kCFURLIsSystemDatalessFaultKey = CFSTR("_NSURLIsSystemDatalessFaultKey");
const CFStringRef _kCFURLIsSystemFirmlinkKey = CFSTR("_NSURLIsSystemFirmlinkKey");
const CFStringRef _kCFURLIsSystemNoUnlinkKey = CFSTR("_NSURLIsSystemNoUnlinkKey");
const CFStringRef _kCFURLIsUserAppendKey = CFSTR("_NSURLIsUserAppendKey");
const CFStringRef _kCFURLIsUserDataVaultKey = CFSTR("_NSURLIsUserDataVaultKey");
const CFStringRef _kCFURLIsUserNoDumpKey = CFSTR("_NSURLIsUserNoDumpKey");
const CFStringRef _kCFURLIsUserOpaqueKey = CFSTR("_NSURLIsUserOpaqueKey");
const CFStringRef _kCFURLIsUserTrackedKey = CFSTR("_NSURLIsUserTrackedKey");
const CFStringRef _kCFURLLocalizedNameComponentsKey = CFSTR("_NSURLLocalizedNameComponentsKey");
const CFStringRef _kCFURLLocalizedNameWithExtensionsHiddenDictionaryKey = CFSTR("_NSURLLocalizedNameWithExtensionsHiddenDictionaryKey");
const CFStringRef _kCFURLPromisePhysicalURLKey = CFSTR("_NSURLPromisePhysicalURLKey");
const CFStringRef _kCFURLStrongBindingKey = CFSTR("_NSURLStrongBindingKey");
const CFStringRef kCFURLThumbnailDictionaryKey = CFSTR("NSURLThumbnailDictionaryKey");
const CFStringRef kCFURLThumbnailKey = CFSTR("NSURLThumbnailKey");
const CFStringRef _kCFURLTypeBindingKey = CFSTR("_NSURLTypeBindingKey");
const CFStringRef kCFURLUbiquitousSharedItemPermissionsKey = CFSTR("NSURLUbiquitousSharedItemPermissionsKey");
const CFStringRef kCFURLUbiquitousSharedItemRoleKey = CFSTR("NSURLUbiquitousSharedItemRoleKey");
const CFStringRef _kCFURLVolumeDeviceIDKey = CFSTR("_NSURLVolumeDeviceIDKey");
const CFStringRef _kCFURLVolumeIsAirportKey = CFSTR("_NSURLVolumeIsAirportKey");
const CFStringRef _kCFURLVolumeIsBDVideoKey = CFSTR("_NSURLVolumeIsBDVideoKey");
const CFStringRef _kCFURLVolumeIsDVDVideoKey = CFSTR("_NSURLVolumeIsDVDVideoKey");
const CFStringRef _kCFURLVolumeIsMobileTimeMachineKey = CFSTR("_NSURLVolumeIsMobileTimeMachineKey");
const CFStringRef _kCFURLVolumeIsNetworkOpticalKey = CFSTR("_NSURLVolumeIsNetworkOpticalKey");
const CFStringRef _kCFURLVolumeIsTimeMachineKey = CFSTR("_NSURLVolumeIsTimeMachineKey");
const CFStringRef _kCFURLVolumeIsVideoDiskKey = CFSTR("_NSURLVolumeIsVideoDiskKey");
const CFStringRef _kCFURLVolumeOpenFolderURLKey = CFSTR("_NSURLVolumeOpenFolderURLKey");
const CFStringRef _kCFURLVolumeQuarantinePropertiesKey = CFSTR("_NSURLVolumeQuarantinePropertiesKey");
const CFStringRef _kCFURLIsCompressedKey = CFSTR("_NSURLIsCompressedKey");
const CFStringRef _kCFURLIsExecutableKey = CFSTR("NSURLIsExecutableKey");
const CFStringRef _kCFURLIsReadableKey = CFSTR("NSURLIsReadableKey");
const CFStringRef _kCFURLIsWriteableKey = CFSTR("NSURLIsWritableKey");
const CFStringRef _kCFURLLocalizedNameDictionaryKey = CFSTR("_NSURLLocalizedNameDictionaryKey");
const CFStringRef _kCFURLLocalizedTypeDescriptionDictionaryKey = CFSTR("_NSURLLocalizedTypeDescriptionDictionaryKey");
const CFStringRef _kCFURLNameExtensionKey = CFSTR("_NSURLNameExtensionKey");
const CFStringRef _kCFURLOwnerIDKey = CFSTR("_NSURLOwnerIDKey");
const CFStringRef _kCFURLParentDirectoryIDKey = CFSTR("_NSURLParentDirectoryIDKey");
const CFStringRef _kCFURLParentDirectoryIsVolumeRootKey = CFSTR("_NSURLParentDirectoryIsVolumeRootKey");
const CFStringRef _kCFURLPathKey = CFSTR("_NSURLPathKey");
const CFStringRef _kCFURLResolvedFromBookmarkDataKey = CFSTR("_NSURLResolvedFromBookmarkDataKey");
const CFStringRef _kCFURLShortVersionStringKey = CFSTR("_NSURLShortVersionStringKey");
const CFStringRef _kCFURLStatModeKey = CFSTR("_NSURLStatModeKey");
const CFStringRef _kCFURLUbiquitousItemDownloadRequestedKey = CFSTR("_NSURLUbiquitousItemDownloadRequestedKey");
const CFStringRef _kCFURLUserCanExecuteKey = CFSTR("_NSURLUserCanExecuteKey");
const CFStringRef _kCFURLUserCanReadKey = CFSTR("_NSURLUserCanReadKey");
const CFStringRef _kCFURLUserCanWriteKey = CFSTR("_NSURLUserCanWriteKey");
const CFStringRef _kCFURLVersionKey = CFSTR("_NSURLVersionKey");
const CFStringRef _kCFURLVolumeCreationDateKey = CFSTR("NSURLVolumeCreationDateKey");
const CFStringRef _kCFURLVolumeDontBrowseKey = CFSTR("_NSURLVolumeDontBrowseKey");
const CFStringRef _kCFURLVolumeIDKey = CFSTR("_NSURLVolumeIDKey");
const CFStringRef _kCFURLVolumeIOMediaIconBundleIdentifierKey = CFSTR("_NSURLVolumeIOMediaIconBundleIdentifierKey");
const CFStringRef _kCFURLVolumeIOMediaIconFamilyNameKey = CFSTR("_NSURLVolumeIOMediaIconFamilyNameKey");
const CFStringRef _kCFURLVolumeIsAutomountKey = CFSTR("NSURLVolumeIsAutomountedKey");
const CFStringRef _kCFURLVolumeIsCDKey = CFSTR("_NSURLVolumeIsCDKey");
const CFStringRef _kCFURLVolumeIsDVDKey = CFSTR("_NSURLVolumeIsDVDKey");
const CFStringRef _kCFURLVolumeIsDeviceFileSystemKey = CFSTR("_NSURLVolumeIsDeviceFileSystemKey");
const CFStringRef _kCFURLVolumeIsDiskImageKey = CFSTR("_NSURLVolumeIsDiskImageKey");
const CFStringRef _kCFURLVolumeIsEjectableKey = CFSTR("NSURLVolumeIsEjectableKey");
const CFStringRef _kCFURLVolumeIsExternalKey = CFSTR("_NSURLVolumeIsExternalKey");
const CFStringRef _kCFURLVolumeIsFileVaultKey = CFSTR("_NSURLVolumeIsFileVaultKey");
const CFStringRef _kCFURLVolumeIsHFSStandardKey = CFSTR("_NSURLVolumeIsHFSStandardKey");
const CFStringRef _kCFURLVolumeIsInternalKey = CFSTR("_NSURLVolumeIsInternalKey");
const CFStringRef _kCFURLVolumeIsLocalKey = CFSTR("NSURLVolumeIsLocalKey");
const CFStringRef _kCFURLVolumeIsLocaliDiskMirrorKey = CFSTR("_NSURLVolumeIsLocaliDiskMirrorKey");
const CFStringRef _kCFURLVolumeIsQuarantinedKey = CFSTR("_NSURLVolumeIsQuarantinedKey");
const CFStringRef _kCFURLVolumeIsReadOnlyKey = CFSTR("NSURLVolumeIsReadOnlyKey");
const CFStringRef _kCFURLVolumeIsRemovableKey = CFSTR("NSURLVolumeIsRemovableKey");
const CFStringRef _kCFURLVolumeIsiDiskKey = CFSTR("_NSURLVolumeIsiDiskKey");
const CFStringRef _kCFURLVolumeIsiPodKey = CFSTR("_NSURLVolumeIsiPodKey");
const CFStringRef _kCFURLVolumeMountPointStringKey = CFSTR("_NSURLVolumeMountPointStringKey");
const CFStringRef _kCFURLVolumeRefNumKey = CFSTR("_NSURLVolumeRefNumKey");
const CFStringRef _kCFURLVolumeUUIDStringKey = CFSTR("NSURLVolumeUUIDStringKey");
const CFStringRef _kCFURLVolumeiDiskUserNameKey = CFSTR("_NSURLVolumeiDiskUserNameKey");
const CFStringRef _kCFURLWriterBundleIdentifierKey = CFSTR("_NSURLWriterBundleIdentifierKey");

// Constants that Apple frameworks served from the shared cache bind at load time as data imports. The open-source ones
// below use the value of the swift-corelibs-foundation definition: Sources/CoreFoundation/CFURL.c at tag
// swift-6.3.3-RELEASE (Apache-2.0), kCFURLKeysOfUnsetValuesKey line 5310, kCFURLApplicationIsScriptableKey line 5380,
// kCFURLFileProtectionNone/Complete/CompleteUnlessOpen/CompleteUntilFirstUserAuthentication lines 5430-5433 (all inside
// #if DEPLOYMENT_RUNTIME_SWIFT there, so not built here).
// Test: tests/open-source-constants.c
const CFStringRef kCFURLKeysOfUnsetValuesKey = CFSTR("NSURLKeysOfUnsetValuesKey");
const CFStringRef kCFURLApplicationIsScriptableKey = CFSTR("NSURLApplicationIsScriptableKey");
const CFStringRef kCFURLFileProtectionNone = CFSTR("NSURLFileProtectionNone");
const CFStringRef kCFURLFileProtectionComplete = CFSTR("NSURLFileProtectionComplete");
const CFStringRef kCFURLFileProtectionCompleteUnlessOpen = CFSTR("NSURLFileProtectionCompleteUnlessOpen");
const CFStringRef kCFURLFileProtectionCompleteUntilFirstUserAuthentication = CFSTR("NSURLFileProtectionCompleteUntilFirstUserAuthentication");

// QUIRK (inference tier, project rule for undocumented string keys): the name and type of each constant below are
// declared in open source (swift-corelibs-foundation Sources/CoreFoundation/include/CFURLPriv.h at tag
// swift-6.3.3-RELEASE: lines 240 and 244 for _kCFURLApplicationArchitecturesKey and _kCFURLApplicationSupportedRegionsKey,
// lines 842-848 for the bookmark keys), but no open-source file defines its value. The string is the constant's own
// name, not a claim about Apple's value, and no behaviour is claimed for it.
// Test: tests/opaque-constants.c
const CFStringRef _kCFURLApplicationArchitecturesKey = CFSTR("_kCFURLApplicationArchitecturesKey");
const CFStringRef _kCFURLApplicationSupportedRegionsKey = CFSTR("_kCFURLApplicationSupportedRegionsKey");
const CFStringRef kCFURLBookmarkOriginalPathKey = CFSTR("kCFURLBookmarkOriginalPathKey");
const CFStringRef kCFURLBookmarkOriginalRelativePathKey = CFSTR("kCFURLBookmarkOriginalRelativePathKey");
const CFStringRef kCFURLBookmarkOriginalRelativePathComponentsArrayKey = CFSTR("kCFURLBookmarkOriginalRelativePathComponentsArrayKey");
const CFStringRef kCFURLBookmarkOriginalVolumeNameKey = CFSTR("kCFURLBookmarkOriginalVolumeNameKey");
const CFStringRef kCFURLBookmarkFileProviderStringKey = CFSTR("kCFURLBookmarkFileProviderStringKey");
const CFStringRef _kCFURLBookmarkURLStringKey = CFSTR("_kCFURLBookmarkURLStringKey");

// QUIRK (inference tier, project rule for undocumented string keys): opaque string constants with no public or
// open-source declaration. The only evidence is each export name, which dyld's collect-missing mode logged while Apple
// frameworks from the shared cache read them as data (no disassembly). Each is a
// notification-object name or a provider-type value of the same family as the constants defined next to it, so it is a
// CFString; the string is the constant's own name, not a claim about Apple's value, and no behaviour is claimed.
// Test: tests/opaque-constants.c
const CFStringRef kCFManagedPreferencesMCXObjectName = CFSTR("kCFManagedPreferencesMCXObjectName");
const CFStringRef kCFPreferencesWebServicesProviderTypeImageSearch = CFSTR("kCFPreferencesWebServicesProviderTypeImageSearch");
const CFStringRef kCFPreferencesWebServicesProviderTypeMap = CFSTR("kCFPreferencesWebServicesProviderTypeMap");
const CFStringRef kCFPreferencesWebServicesProviderTypeWebSearch = CFSTR("kCFPreferencesWebServicesProviderTypeWebSearch");

// QUIRK: opaque constants with no public or open-source declaration. Their export names are listed in the public SDK text
// stub CoreFoundation.tbd of Xcode's MacOSX.sdk; their values are the strings the constants hold on macOS 26.7.3, read
// through dlsym there (black-box observation, evidence tier 2). The first ten differ from the constant's name; the nine
// _kCFURL keys follow the file's _NSURL...Key naming, as they do on macOS. Cache code reading one of them gets this
// CoreFoundation's string instead of Apple's object; no behaviour is claimed beyond the value.
// Test: tests/opaque-runtime-observed-constants.c
const CFStringRef kCFManagedPreferencesMCXNotificationName = CFSTR("com.apple.MCX.preferencesChanged");
const CFStringRef kCFPreferencesDidChangeNotificationName = CFSTR("com.apple.CFPreferences._didChange");
const CFStringRef kCFPreferencesWebServicesProviderChangedNotificationName = CFSTR("com.apple.CFPreferences.WebServices._didChange");
const CFStringRef kCFServiceControllerServicesChangedNotification = CFSTR("NSServicesChangedNotification");
const CFStringRef _kCFStringFormatMetadataAddedIsolatesKey = CFSTR("AddedIsolates");
const CFStringRef kCFStringFormatValueTypeKey = CFSTR("NSStringFormatValueTypeKey");
const CFStringRef _kCFSystemVersionShortVersionStringKey = CFSTR("ShortVersionString");
const CFStringRef _kCFURLApplicationIsIdentifiedGameKey = CFSTR("_NSURLApplicationIsIdentifiedGameKey");
const CFStringRef _kCFURLApplicationPrefersGameModeDisabledKey = CFSTR("_NSURLApplicationPrefersGameModeDisabledKey");
const CFStringRef _kCFURLCanSetApplicationIsIdentifiedGameKey = CFSTR("_NSURLCanSetApplicationIsIdentifiedGameKey");
const CFStringRef _kCFURLCanSetApplicationPrefersGameModeDisabledKey = CFSTR("_NSURLCanSetApplicationPrefersGameModeDisabledKey");
const CFStringRef _kCFURLDirectoryHasVisibleContentKey = CFSTR("_NSURLDirectoryHasVisibleContentKey");
const CFStringRef _kCFURLIconEmojiKey = CFSTR("_NSURLIconEmojiKey");
const CFStringRef _kCFURLIconSymbolNameKey = CFSTR("_NSURLIconSymbolNameKey");
const CFStringRef _kCFURLTagColorIndexKey = CFSTR("_NSURLTagColorIndexKey");
const CFStringRef _kCFURLVolumeIsIgnoringOwnershipKey = CFSTR("_NSURLVolumeIsIgnoringOwnershipKey");
const CFStringRef kCFUserNotificationHelpAnchorKey = CFSTR("HelpAnchor");
const CFStringRef kCFUserNotificationHelpBookKey = CFSTR("HelpBook");
const CFStringRef kCFWebServicesProviderIdentifierKey = CFSTR("NSProviderIdentifier");
// Sentinels and keys that macOS exports and nothing in the public headers declares; values observed on macOS 26.1
// through dlsym (the first two and _kCFStreamPropertyHTTPTrailer hold their own names).
const CFStringRef kCFNotificationAnyName = CFSTR("kCFNotificationAnyName");
const CFStringRef kCFNotificationAnyObject = CFSTR("kCFNotificationAnyObject");
const CFStringRef kCFPreferencesDidChangeObject = CFSTR("com.apple.CFPreferences");
const CFStringRef _kCFStreamPropertyHTTPTrailer = CFSTR("_kCFStreamPropertyHTTPTrailer");
