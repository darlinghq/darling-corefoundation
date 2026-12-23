/*
This file is part of Darling.

Copyright (C) 2026 Darling developers

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// URL resource property keys that programs import. Each value is what a public-API
// program printed for the constant on macOS 26.7.3. NSURL.m answers the volume type name,
// subtype, mount source and root file system keys; it looks up no value for the others.
// Test: tests/cfurl-more-resource-keys.c

#include <CoreFoundation/CFString.h>

const CFStringRef kCFURLAddedToDirectoryDateKey = CFSTR("NSURLAddedToDirectoryDateKey");
const CFStringRef kCFURLDirectoryEntryCountKey = CFSTR("NSURLDirectoryEntryCountKey");
const CFStringRef kCFURLDocumentIdentifierKey = CFSTR("NSURLDocumentIdentifierKey");
const CFStringRef kCFURLFileContentIdentifierKey = CFSTR("NSURLFileContentIdentifierKey");
const CFStringRef kCFURLFileIdentifierKey = CFSTR("NSURLFileIdentifierKey");
const CFStringRef kCFURLGenerationIdentifierKey = CFSTR("NSURLGenerationIdentifierKey");
const CFStringRef kCFURLIsApplicationKey = CFSTR("_NSURLIsApplicationKey");
const CFStringRef kCFURLIsPurgeableKey = CFSTR("NSURLIsPurgeableKey");
const CFStringRef kCFURLIsSparseKey = CFSTR("NSURLIsSparseKey");
const CFStringRef kCFURLMayHaveExtendedAttributesKey = CFSTR("NSURLMayHaveExtendedAttributesKey");
const CFStringRef kCFURLMayShareFileContentKey = CFSTR("NSURLMayShareFileContentKey");
const CFStringRef kCFURLQuarantinePropertiesKey = CFSTR("NSURLQuarantinePropertiesKey");
const CFStringRef kCFURLTagNamesKey = CFSTR("NSURLTagNamesKey");
const CFStringRef kCFURLUbiquitousItemIsExcludedFromSyncKey = CFSTR("NSURLUbiquitousItemIsExcludedFromSyncKey");
const CFStringRef kCFURLUbiquitousItemIsSyncPausedKey = CFSTR("NSURLUbiquitousItemIsSyncPausedKey");
const CFStringRef kCFURLUbiquitousItemSupportedSyncControlsKey = CFSTR("NSURLUbiquitousItemSupportedSyncControlsKey");
const CFStringRef kCFURLVolumeAvailableCapacityForOpportunisticUsageKey = CFSTR("NSURLVolumeAvailableCapacityForOpportunisticUsageKey");
const CFStringRef kCFURLVolumeIsEncryptedKey = CFSTR("NSURLVolumeIsEncryptedKey");
const CFStringRef kCFURLVolumeIsRootFileSystemKey = CFSTR("NSURLVolumeIsRootFileSystemKey");
const CFStringRef kCFURLVolumeMountFromLocationKey = CFSTR("NSURLVolumeMountFromLocationKey");
const CFStringRef kCFURLVolumeSubtypeKey = CFSTR("NSURLVolumeSubtypeKey");
const CFStringRef kCFURLVolumeTypeNameKey = CFSTR("NSURLVolumeTypeNameKey");
