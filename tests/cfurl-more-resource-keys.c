// CFLAGS: -framework CoreFoundation
//
// Copyright (C) 2026 Darling developers
//
// CFURL resource property keys that programs import.
// Values are what a public-API program printed for each constant on macOS 26.7.3.
// Each constant is declared here, so the program links only if the symbol is exported.
// Prints OK, or one line per failure with a non-zero exit status.

#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>

extern const CFStringRef kCFURLAddedToDirectoryDateKey;
extern const CFStringRef kCFURLDirectoryEntryCountKey;
extern const CFStringRef kCFURLDocumentIdentifierKey;
extern const CFStringRef kCFURLFileContentIdentifierKey;
extern const CFStringRef kCFURLFileIdentifierKey;
extern const CFStringRef kCFURLGenerationIdentifierKey;
extern const CFStringRef kCFURLIsApplicationKey;
extern const CFStringRef kCFURLIsPurgeableKey;
extern const CFStringRef kCFURLIsSparseKey;
extern const CFStringRef kCFURLMayHaveExtendedAttributesKey;
extern const CFStringRef kCFURLMayShareFileContentKey;
extern const CFStringRef kCFURLQuarantinePropertiesKey;
extern const CFStringRef kCFURLTagNamesKey;
extern const CFStringRef kCFURLUbiquitousItemIsExcludedFromSyncKey;
extern const CFStringRef kCFURLUbiquitousItemIsSyncPausedKey;
extern const CFStringRef kCFURLUbiquitousItemSupportedSyncControlsKey;
extern const CFStringRef kCFURLVolumeAvailableCapacityForOpportunisticUsageKey;
extern const CFStringRef kCFURLVolumeIsEncryptedKey;
extern const CFStringRef kCFURLVolumeIsRootFileSystemKey;
extern const CFStringRef kCFURLVolumeMountFromLocationKey;
extern const CFStringRef kCFURLVolumeSubtypeKey;
extern const CFStringRef kCFURLVolumeTypeNameKey;

int main(void)
{
	int failures = 0;
	setvbuf(stdout, NULL, _IONBF, 0);

// Some keys are newer than an older deployment target.
#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunknown-warning-option"
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif
	const struct { const char *name; CFStringRef value; CFStringRef expected; } rows[] = {
		{ "kCFURLAddedToDirectoryDateKey", kCFURLAddedToDirectoryDateKey, CFSTR("NSURLAddedToDirectoryDateKey") },
		{ "kCFURLDirectoryEntryCountKey", kCFURLDirectoryEntryCountKey, CFSTR("NSURLDirectoryEntryCountKey") },
		{ "kCFURLDocumentIdentifierKey", kCFURLDocumentIdentifierKey, CFSTR("NSURLDocumentIdentifierKey") },
		{ "kCFURLFileContentIdentifierKey", kCFURLFileContentIdentifierKey, CFSTR("NSURLFileContentIdentifierKey") },
		{ "kCFURLFileIdentifierKey", kCFURLFileIdentifierKey, CFSTR("NSURLFileIdentifierKey") },
		{ "kCFURLGenerationIdentifierKey", kCFURLGenerationIdentifierKey, CFSTR("NSURLGenerationIdentifierKey") },
		{ "kCFURLIsApplicationKey", kCFURLIsApplicationKey, CFSTR("_NSURLIsApplicationKey") },
		{ "kCFURLIsPurgeableKey", kCFURLIsPurgeableKey, CFSTR("NSURLIsPurgeableKey") },
		{ "kCFURLIsSparseKey", kCFURLIsSparseKey, CFSTR("NSURLIsSparseKey") },
		{ "kCFURLMayHaveExtendedAttributesKey", kCFURLMayHaveExtendedAttributesKey, CFSTR("NSURLMayHaveExtendedAttributesKey") },
		{ "kCFURLMayShareFileContentKey", kCFURLMayShareFileContentKey, CFSTR("NSURLMayShareFileContentKey") },
		{ "kCFURLQuarantinePropertiesKey", kCFURLQuarantinePropertiesKey, CFSTR("NSURLQuarantinePropertiesKey") },
		{ "kCFURLTagNamesKey", kCFURLTagNamesKey, CFSTR("NSURLTagNamesKey") },
		{ "kCFURLUbiquitousItemIsExcludedFromSyncKey", kCFURLUbiquitousItemIsExcludedFromSyncKey, CFSTR("NSURLUbiquitousItemIsExcludedFromSyncKey") },
		{ "kCFURLUbiquitousItemIsSyncPausedKey", kCFURLUbiquitousItemIsSyncPausedKey, CFSTR("NSURLUbiquitousItemIsSyncPausedKey") },
		{ "kCFURLUbiquitousItemSupportedSyncControlsKey", kCFURLUbiquitousItemSupportedSyncControlsKey, CFSTR("NSURLUbiquitousItemSupportedSyncControlsKey") },
		{ "kCFURLVolumeAvailableCapacityForOpportunisticUsageKey", kCFURLVolumeAvailableCapacityForOpportunisticUsageKey, CFSTR("NSURLVolumeAvailableCapacityForOpportunisticUsageKey") },
		{ "kCFURLVolumeIsEncryptedKey", kCFURLVolumeIsEncryptedKey, CFSTR("NSURLVolumeIsEncryptedKey") },
		{ "kCFURLVolumeIsRootFileSystemKey", kCFURLVolumeIsRootFileSystemKey, CFSTR("NSURLVolumeIsRootFileSystemKey") },
		{ "kCFURLVolumeMountFromLocationKey", kCFURLVolumeMountFromLocationKey, CFSTR("NSURLVolumeMountFromLocationKey") },
		{ "kCFURLVolumeSubtypeKey", kCFURLVolumeSubtypeKey, CFSTR("NSURLVolumeSubtypeKey") },
		{ "kCFURLVolumeTypeNameKey", kCFURLVolumeTypeNameKey, CFSTR("NSURLVolumeTypeNameKey") },
	};
#ifdef __clang__
#pragma clang diagnostic pop
#endif
	for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
		if (rows[i].value == NULL || !CFEqual(rows[i].value, rows[i].expected)) {
			printf("FAIL: %s\n", rows[i].name);
			failures++;
		}
	}

	if (!failures)
		printf("OK\n");
	return failures != 0;
}
