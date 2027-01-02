//
//  NSURL.m
//  CoreFoundation
//
//  Copyright (c) 2014 Apportable. All rights reserved.
//

#import <Foundation/NSURL.h>
#import <Foundation/NSException.h>
#import <Foundation/NSPathUtilities.h>
#import <CoreFoundation/CFString.h>
#import <CoreFoundation/CFURL.h>
#import <CoreFoundation/CFDictionary.h>
#import <CoreFoundation/CFPropertyList.h>
#import "CFInternal.h"
#import "CFPriv.h"
#import <CoreFoundation/CFURLPriv.h>
#import "NSURLInternal.h"
#import <CoreFoundation/CFFileSecurity.h>
#import <objc/runtime.h>
#include <sys/statvfs.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <sys/attr.h>
#include <sys/mount.h>
#include <uuid/uuid.h>
#include <dlfcn.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>

#define STACK_BUFFER_SIZE 100 // pretty safe bet this will be quite unlikely to use more than this since there are only 94 properties

// Defined here, not in Foundation: the macOS Foundation binary imports this key from CoreFoundation.
NSString *const NSThumbnail1024x1024SizeKey = @"NSThumbnail1024x1024SizeKey";
NSString *const NSURLAddedToDirectoryDateKey = @"NSURLAddedToDirectoryDateKey";
NSString *const NSURLKeysOfUnsetValuesKey = @"NSURLKeysOfUnsetValuesKey";
NSString *const NSURLNameKey = @"NSURLNameKey";
NSString *const NSURLLocalizedNameKey = @"NSURLLocalizedNameKey";
NSString *const NSURLIsRegularFileKey = @"NSURLIsRegularFileKey";
NSString *const NSURLIsDirectoryKey = @"NSURLIsDirectoryKey";
NSString *const NSURLIsSymbolicLinkKey = @"NSURLIsSymbolicLinkKey";
NSString *const NSURLIsVolumeKey = @"NSURLIsVolumeKey";
NSString *const NSURLIsPackageKey = @"NSURLIsPackageKey";
NSString *const NSURLIsSystemImmutableKey = @"NSURLIsSystemImmutableKey";
NSString *const NSURLIsUserImmutableKey = @"NSURLIsUserImmutableKey";
NSString *const NSURLIsHiddenKey = @"NSURLIsHiddenKey";
NSString *const NSURLHasHiddenExtensionKey = @"NSURLHasHiddenExtensionKey";
NSString *const NSURLCreationDateKey = @"NSURLCreationDateKey";
NSString *const NSURLContentAccessDateKey = @"NSURLContentAccessDateKey";
NSString *const NSURLContentModificationDateKey = @"NSURLContentModificationDateKey";
NSString *const NSURLAttributeModificationDateKey = @"NSURLAttributeModificationDateKey";
NSString *const NSURLLinkCountKey = @"NSURLLinkCountKey";
NSString *const NSURLParentDirectoryURLKey = @"NSURLParentDirectoryURLKey";
NSString *const NSURLVolumeURLKey = @"NSURLVolumeURLKey";
NSString *const NSURLTypeIdentifierKey = @"NSURLTypeIdentifierKey";
NSString *const NSURLContentTypeKey = @"NSURLContentTypeKey";
NSString *const NSURLLocalizedTypeDescriptionKey = @"NSURLLocalizedTypeDescriptionKey";
NSString *const NSURLLabelNumberKey = @"NSURLLabelNumberKey";
NSString *const NSURLLabelColorKey = @"NSURLLabelColorKey";
NSString *const NSURLLocalizedLabelKey = @"NSURLLocalizedLabelKey";
NSString *const NSURLEffectiveIconKey = @"NSURLEffectiveIconKey";
NSString *const NSURLCustomIconKey = @"NSURLCustomIconKey";
NSString *const NSURLFileResourceIdentifierKey = @"NSURLFileResourceIdentifierKey";
NSString *const NSURLVolumeIdentifierKey = @"NSURLVolumeIdentifierKey";
NSString *const NSURLPreferredIOBlockSizeKey = @"NSURLPreferredIOBlockSizeKey";
NSString *const NSURLIsReadableKey = @"NSURLIsReadableKey";
NSString *const NSURLIsWritableKey = @"NSURLIsWritableKey";
NSString *const NSURLIsExecutableKey = @"NSURLIsExecutableKey";
NSString *const NSURLFileSecurityKey = @"NSURLFileSecurityKey";
NSString *const NSURLIsExcludedFromBackupKey = @"NSURLIsExcludedFromBackupKey";
NSString *const NSURLPathKey = @"_NSURLPathKey";
NSString *const NSURLIsMountTriggerKey = @"NSURLIsMountTriggerKey";
NSString *const NSURLFileResourceTypeKey = @"NSURLFileResourceTypeKey";
NSString *const NSURLFileResourceTypeNamedPipe = @"NSURLFileResourceTypeNamedPipe";
NSString *const NSURLFileResourceTypeCharacterSpecial = @"NSURLFileResourceTypeCharacterSpecial";
NSString *const NSURLFileResourceTypeDirectory = @"NSURLFileResourceTypeDirectory";
NSString *const NSURLFileResourceTypeBlockSpecial = @"NSURLFileResourceTypeBlockSpecial";
NSString *const NSURLFileResourceTypeRegular = @"NSURLFileResourceTypeRegular";
NSString *const NSURLFileResourceTypeSymbolicLink = @"NSURLFileResourceTypeSymbolicLink";
NSString *const NSURLFileResourceTypeSocket = @"NSURLFileResourceTypeSocket";
NSString *const NSURLFileResourceTypeUnknown = @"NSURLFileResourceTypeUnknown";
NSString *const NSURLFileSizeKey = @"NSURLFileSizeKey";
NSString *const NSURLFileAllocatedSizeKey = @"NSURLFileAllocatedSizeKey";
NSString *const NSURLTotalFileSizeKey = @"NSURLTotalFileSizeKey";
NSString *const NSURLTotalFileAllocatedSizeKey = @"NSURLTotalFileAllocatedSizeKey";
NSString *const NSURLIsAliasFileKey = @"NSURLIsAliasFileKey";
NSString *const NSURLVolumeLocalizedFormatDescriptionKey = @"NSURLVolumeLocalizedFormatDescriptionKey";
NSString *const NSURLVolumeTotalCapacityKey = @"NSURLVolumeTotalCapacityKey";
NSString *const NSURLVolumeAvailableCapacityKey = @"NSURLVolumeAvailableCapacityKey";
NSString *const NSURLVolumeResourceCountKey = @"NSURLVolumeResourceCountKey";
NSString *const NSURLVolumeSupportsPersistentIDsKey = @"NSURLVolumeSupportsPersistentIDsKey";
NSString *const NSURLVolumeSupportsSymbolicLinksKey = @"NSURLVolumeSupportsSymbolicLinksKey";
NSString *const NSURLVolumeSupportsHardLinksKey = @"NSURLVolumeSupportsHardLinksKey";
NSString *const NSURLVolumeSupportsJournalingKey = @"NSURLVolumeSupportsJournalingKey";
NSString *const NSURLVolumeIsJournalingKey = @"NSURLVolumeIsJournalingKey";
NSString *const NSURLVolumeSupportsSparseFilesKey = @"NSURLVolumeSupportsSparseFilesKey";
NSString *const NSURLVolumeSupportsZeroRunsKey = @"NSURLVolumeSupportsZeroRunsKey";
NSString *const NSURLVolumeSupportsCaseSensitiveNamesKey = @"NSURLVolumeSupportsCaseSensitiveNamesKey";
NSString *const NSURLVolumeSupportsCasePreservedNamesKey = @"NSURLVolumeSupportsCasePreservedNamesKey";
NSString *const NSURLVolumeSupportsRootDirectoryDatesKey = @"NSURLVolumeSupportsRootDirectoryDatesKey";
NSString *const NSURLVolumeSupportsVolumeSizesKey = @"NSURLVolumeSupportsVolumeSizesKey";
NSString *const NSURLVolumeSupportsRenamingKey = @"NSURLVolumeSupportsRenamingKey";
NSString *const NSURLVolumeSupportsAdvisoryFileLockingKey = @"NSURLVolumeSupportsAdvisoryFileLockingKey";
NSString *const NSURLVolumeSupportsExtendedSecurityKey = @"NSURLVolumeSupportsExtendedSecurityKey";
NSString *const NSURLVolumeSupportsCompressionKey = @"NSURLVolumeSupportsCompressionKey";
NSString *const NSURLVolumeSupportsFileCloningKey = @"NSURLVolumeSupportsFileCloningKey";
NSString *const NSURLVolumeSupportsSwapRenamingKey = @"NSURLVolumeSupportsSwapRenamingKey";
NSString *const NSURLVolumeSupportsExclusiveRenamingKey = @"NSURLVolumeSupportsExclusiveRenamingKey";
NSString *const NSURLVolumeSupportsImmutableFilesKey = @"NSURLVolumeSupportsImmutableFilesKey";
NSString *const NSURLVolumeSupportsAccessPermissionsKey = @"NSURLVolumeSupportsAccessPermissionsKey";
NSString *const NSURLVolumeSupportsFileProtectionKey = @"NSURLVolumeSupportsFileProtectionKey";
NSString *const NSURLVolumeIsBrowsableKey = @"NSURLVolumeIsBrowsableKey";
NSString *const NSURLVolumeMaximumFileSizeKey = @"NSURLVolumeMaximumFileSizeKey";
NSString *const NSURLVolumeIsEjectableKey = @"NSURLVolumeIsEjectableKey";
NSString *const NSURLVolumeIsRemovableKey = @"NSURLVolumeIsRemovableKey";
NSString *const NSURLVolumeIsInternalKey = @"NSURLVolumeIsInternalKey";
NSString *const NSURLVolumeIsAutomountedKey = @"NSURLVolumeIsAutomountedKey";
NSString *const NSURLVolumeIsLocalKey = @"NSURLVolumeIsLocalKey";
NSString *const NSURLVolumeIsReadOnlyKey = @"NSURLVolumeIsReadOnlyKey";
NSString *const NSURLVolumeCreationDateKey = @"NSURLVolumeCreationDateKey";
NSString *const NSURLVolumeURLForRemountingKey = @"NSURLVolumeURLForRemountingKey";
NSString *const NSURLVolumeUUIDStringKey = @"NSURLVolumeUUIDStringKey";
NSString *const NSURLVolumeNameKey = @"NSURLVolumeNameKey";
NSString *const NSURLVolumeLocalizedNameKey = @"NSURLVolumeLocalizedNameKey";
NSString *const NSURLIsUbiquitousItemKey = @"NSURLIsUbiquitousItemKey";
NSString *const NSURLUbiquitousItemHasUnresolvedConflictsKey = @"NSURLUbiquitousItemHasUnresolvedConflictsKey";
NSString *const NSURLUbiquitousSharedItemOwnerNameKey = @"NSURLUbiquitousSharedItemOwnerNameKey";
NSString *const NSURLUbiquitousItemIsDownloadedKey = @"NSURLUbiquitousItemIsDownloadedKey";
NSString *const NSURLUbiquitousItemIsDownloadingKey = @"NSURLUbiquitousItemIsDownloadingKey";
NSString *const NSURLUbiquitousItemIsUploadedKey = @"NSURLUbiquitousItemIsUploadedKey";
NSString *const NSURLUbiquitousItemIsUploadingKey = @"NSURLUbiquitousItemIsUploadingKey";
NSString *const NSURLUbiquitousItemPercentDownloadedKey = @"NSURLUbiquitousItemPercentDownloadedKey";
NSString *const NSURLUbiquitousItemPercentUploadedKey = @"NSURLUbiquitousItemPercentUploadedKey";
NSString *const NSURLTagNamesKey = @"NSURLTagNamesKey";
NSString *const NSURLUbiquitousItemDownloadingErrorKey = @"NSURLUbiquitousItemDownloadingErrorKey";
NSString *const NSURLUbiquitousItemDownloadingStatusKey = @"NSURLUbiquitousItemDownloadingStatusKey";
NSString *const NSURLApplicationIsScriptableKey = @"NSURLApplicationIsScriptableKey";
NSString *const NSURLCanonicalPathKey = @"NSURLCanonicalPathKey";
NSString *const NSURLDocumentIdentifierKey = @"NSURLDocumentIdentifierKey";
NSString *const NSURLGenerationIdentifierKey = @"NSURLGenerationIdentifierKey";
NSString *const NSURLIsApplicationKey = @"NSURLIsApplicationKey";
NSString *const NSURLQuarantinePropertiesKey = @"NSURLQuarantinePropertiesKey";
NSString *const NSURLUbiquitousItemContainerDisplayNameKey = @"NSURLUbiquitousItemContainerDisplayNameKey";
NSString *const NSURLUbiquitousItemDownloadRequestedKey = @"NSURLUbiquitousItemDownloadRequestedKey";
NSString *const NSURLUbiquitousItemIsSharedKey = @"NSURLUbiquitousItemIsSharedKey";
NSString *const NSURLUbiquitousItemUploadingErrorKey = @"NSURLUbiquitousItemUploadingErrorKey";
NSString *const NSURLUbiquitousSharedItemCurrentUserPermissionsKey = @"NSURLUbiquitousSharedItemCurrentUserPermissionsKey";
NSString *const NSURLUbiquitousSharedItemCurrentUserRoleKey = @"NSURLUbiquitousSharedItemCurrentUserRoleKey";
NSString *const NSURLUbiquitousSharedItemMostRecentEditorNameComponentsKey = @"NSURLUbiquitousSharedItemMostRecentEditorNameComponentsKey";
NSString *const NSURLUbiquitousSharedItemOwnerNameComponentsKey = @"NSURLUbiquitousSharedItemOwnerNameComponentsKey";
NSString *const NSURLVolumeAvailableCapacityForImportantUsageKey = @"NSURLVolumeAvailableCapacityForImportantUsageKey";
NSString *const NSURLVolumeAvailableCapacityForOpportunisticUsageKey = @"NSURLVolumeAvailableCapacityForOpportunisticUsageKey";
NSString *const NSURLVolumeIsEncryptedKey = @"NSURLVolumeIsEncryptedKey";
NSString *const NSURLVolumeIsRootFileSystemKey = @"NSURLVolumeIsRootFileSystemKey";
NSString *const NSURLIsPurgeableKey = @"NSURLIsPurgeableKey";
NSString *const NSURLIsSparseKey = @"NSURLIsSparseKey";
NSString *const NSURLMayHaveExtendedAttributesKey = @"NSURLMayHaveExtendedAttributesKey";
NSString *const NSURLMayShareFileContentKey = @"NSURLMayShareFileContentKey";
NSString *const NSURLDirectoryEntryCountKey = @"NSURLDirectoryEntryCountKey";
NSString *const NSURLFileIdentifierKey = @"NSURLFileIdentifierKey";
NSString *const NSURLFileContentIdentifierKey = @"NSURLFileContentIdentifierKey";
NSString *const NSURLFileProtectionKey = @"NSURLFileProtectionKey";
// The values reported for NSURLFileProtectionKey. Darling has no data protection classes, so nothing reports them, but they are
// public constants that callers compare against.
NSString *const NSURLFileProtectionNone = @"NSURLFileProtectionNone";
NSString *const NSURLFileProtectionComplete = @"NSURLFileProtectionComplete";
NSString *const NSURLFileProtectionCompleteUnlessOpen = @"NSURLFileProtectionCompleteUnlessOpen";
NSString *const NSURLFileProtectionCompleteUntilFirstUserAuthentication = @"NSURLFileProtectionCompleteUntilFirstUserAuthentication";
NSString *const NSURLThumbnailDictionaryKey = @"NSURLThumbnailDictionaryKey";
NSString *const NSURLThumbnailKey = @"NSURLThumbnailKey";
NSString *const NSURLVolumeTypeNameKey = @"NSURLVolumeTypeNameKey";
NSString *const NSURLVolumeSubtypeKey = @"NSURLVolumeSubtypeKey";
NSString *const NSURLVolumeMountFromLocationKey = @"NSURLVolumeMountFromLocationKey";
NSString *const NSURLUbiquitousItemIsExcludedFromSyncKey = @"NSURLUbiquitousItemIsExcludedFromSyncKey";
NSString *const NSURLUbiquitousItemIsSyncPausedKey = @"NSURLUbiquitousItemIsSyncPausedKey";
NSString *const NSURLUbiquitousItemSupportedSyncControlsKey = @"NSURLUbiquitousItemSupportedSyncControlsKey";

NSURLUbiquitousItemDownloadingStatus const NSURLUbiquitousItemDownloadingStatusNotDownloaded = @"NSURLUbiquitousItemDownloadingStatusNotDownloaded";
NSURLUbiquitousItemDownloadingStatus const NSURLUbiquitousItemDownloadingStatusDownloaded = @"NSURLUbiquitousItemDownloadingStatusDownloaded";
NSURLUbiquitousItemDownloadingStatus const NSURLUbiquitousItemDownloadingStatusCurrent = @"NSURLUbiquitousItemDownloadingStatusCurrent";
NSURLUbiquitousSharedItemRole const NSURLUbiquitousSharedItemRoleOwner = @"NSURLUbiquitousSharedItemRoleOwner";
NSURLUbiquitousSharedItemRole const NSURLUbiquitousSharedItemRoleParticipant = @"NSURLUbiquitousSharedItemRoleParticipant";
NSURLUbiquitousSharedItemPermissions const NSURLUbiquitousSharedItemPermissionsReadOnly = @"NSURLUbiquitousSharedItemPermissionsReadOnly";
NSURLUbiquitousSharedItemPermissions const NSURLUbiquitousSharedItemPermissionsReadWrite = @"NSURLUbiquitousSharedItemPermissionsReadWrite";

// Reports why an item cannot be reached the way the file reading errors of the Cocoa domain do:
// no such file, no permission, and any other failure as an unknown read error.
static void cocoaReadError(CFErrorRef *error, int posixCode)
{
    if (error == NULL)
    {
        return;
    }

    CFIndex code = 256; // NSFileReadUnknownError
    if (posixCode == ENOENT || posixCode == ENOTDIR)
    {
        code = 260; // NSFileReadNoSuchFileError
    }
    else if (posixCode == EACCES || posixCode == EPERM)
    {
        code = 257; // NSFileReadNoPermissionError
    }

    CFErrorRef underlying = CFErrorCreate(kCFAllocatorDefault, kCFErrorDomainPOSIX, posixCode, NULL);
    const CFStringRef keys[1] = { kCFErrorUnderlyingErrorKey };
    CFTypeRef values[1] = { underlying };
    *error = CFErrorCreateWithUserInfoKeysAndValues(kCFAllocatorDefault, kCFErrorDomainCocoa, code, (const void *const *)keys, (const void *const *)values, 1);
    CFRelease(underlying);
}

// A failed read of an item's resource values is reported as the Cocoa file-reading error
// (NSFileReadNoSuchFileError for a missing item) with the POSIX error underneath.
static void resourceReadError(CFErrorRef *error) {
    cocoaReadError(error, errno);
}

// kCFErrorUnderlyingErrorKey values must be CFErrors: CFError's description reads them as such.
static void posixError(CFErrorRef *error) {
    int saved_errno = errno;
    const CFStringRef keys[1] = {
        kCFErrorUnderlyingErrorKey,
    };
    CFErrorRef underlyingError = CFErrorCreate(kCFAllocatorDefault, kCFErrorDomainPOSIX, saved_errno, NULL);
    CFTypeRef values[1] = {
        underlyingError,
    };

    if (error != NULL)
    {
        *error = CFErrorCreateWithUserInfoKeysAndValues(kCFAllocatorDefault, kCFErrorDomainPOSIX, saved_errno, (const void *const *)keys, (const void *const *)values, 1);
    }

    CFRelease(underlyingError);
}

static void dlError(CFErrorRef *error) {
    int saved_errno = errno;
    const CFStringRef descriptionKey = kCFErrorLocalizedDescriptionKey;
    CFStringRef description = CFStringCreateWithCString(kCFAllocatorDefault, dlerror(), kCFStringEncodingUTF8);
    CFTypeRef descriptionValue = description;
    CFErrorRef underlyingError = CFErrorCreateWithUserInfoKeysAndValues(kCFAllocatorDefault, kCFErrorDomainPOSIX, saved_errno, (const void *const *) &descriptionKey, (const void *const *) &descriptionValue, 1);
    const CFStringRef key = kCFErrorUnderlyingErrorKey;
    CFTypeRef value = underlyingError;

    if(error != NULL)
        *error = CFErrorCreateWithUserInfoKeysAndValues(kCFAllocatorDefault, kCFErrorDomainPOSIX, saved_errno, (const void *const *) &key, (const void *const *) &value, 1);
    CFRelease(underlyingError);
    CFRelease(description);
};

static Boolean CFURLStat(CFURLRef url, struct stat *info) {
    UInt8 path[PATH_MAX] = { 0 };

    if (CFURLGetFileSystemRepresentation(url, true, path, PATH_MAX))
    {
        // Resource metadata describes the link itself, including a dangling link.
        return lstat(path, info) != -1;
    }

    return false;
}

// The metadata of one item for the length of one request, so that a request for several keys reads it once.
struct CFURLItemInfo {
    Boolean read;
    Boolean exists;
    int errorNumber;
    struct stat info;
};

// Like CFURLStat, with the first answer (or its error) kept in item.
static Boolean CFURLStatItem(CFURLRef url, struct CFURLItemInfo *item, struct stat *info)
{
    if (!item->read)
    {
        item->exists = CFURLStat(url, &item->info);
        item->errorNumber = errno;
        item->read = true;
    }
    if (item->exists)
    {
        *info = item->info;
    }
    else
    {
        errno = item->errorNumber;
    }
    return item->exists;
}

// Whether the item is the root directory of a volume (NSURLIsVolumeKey): a directory whose parent is on
// another device, or is the directory itself (the root of the file system). A bind mount within one device
// is not told apart from an ordinary directory. Returns false with errno set when that cannot be told:
// the item is missing, or it is a directory the process may not search (its parent is reached through it).
static Boolean CFURLGetIsVolumeRoot(CFURLRef url, Boolean *isRoot)
{
    UInt8 path[PATH_MAX + 4] = { 0 };
    struct stat item, parent;

    if (!CFURLGetFileSystemRepresentation(url, true, path, PATH_MAX))
    {
        errno = EINVAL;
        return false;
    }
    if (lstat((const char *)path, &item) == -1)
    {
        return false;
    }
    if (!S_ISDIR(item.st_mode))
    {
        *isRoot = false;
        return true;
    }

    strlcat((char *)path, "/..", sizeof(path));
    if (stat((const char *)path, &parent) == -1)
    {
        return false;
    }
    *isRoot = item.st_dev != parent.st_dev || item.st_ino == parent.st_ino;
    return true;
}

// The uniform type identifier comes from LaunchServices (as on macOS), which CoreFoundation loads at
// run time. NSURLContentTypeKey needs a UTType object, which belongs to UniformTypeIdentifiers, a
// framework above Foundation; CoreFoundation does not reach up to it and leaves that key unhandled.
static void *UTLaunchServicesHandle;
static CFErrorRef UTLoadError;
static CFStringRef (*UTCreatePreferredIdentifierForTag)(CFStringRef, CFStringRef, CFStringRef);
static Boolean (*UTConformsTo)(CFStringRef, CFStringRef);
static CFStringRef *UTTagClassFilenameExtension;
static OSStatus (*LSCopyKind)(CFURLRef, CFStringRef *);

static void CFURLLoadLaunchServices(void *context)
{
    UTLaunchServicesHandle = dlopen("/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/LaunchServices", RTLD_LAZY | RTLD_LOCAL);
    if (UTLaunchServicesHandle == NULL)
    {
        dlError(&UTLoadError);
        return;
    }
    UTCreatePreferredIdentifierForTag = dlsym(UTLaunchServicesHandle, "UTTypeCreatePreferredIdentifierForTag");
    UTConformsTo = dlsym(UTLaunchServicesHandle, "UTTypeConformsTo");
    UTTagClassFilenameExtension = dlsym(UTLaunchServicesHandle, "kUTTagClassFilenameExtension");
    LSCopyKind = dlsym(UTLaunchServicesHandle, "LSCopyKindStringForURL");
    if (UTCreatePreferredIdentifierForTag == NULL || UTConformsTo == NULL || UTTagClassFilenameExtension == NULL)
        dlError(&UTLoadError);
}

static void CFURLEnsureLaunchServices(void)
{
    static __CFOnceToken once;
#if !DARLING_NO_LIBDISPATCH
    dispatch_once_f(&once, NULL, CFURLLoadLaunchServices);
#else
    CF_ONCE_BEGIN(once)
        CFURLLoadLaunchServices(NULL);
    CF_ONCE_END(once);
#endif
}

// The item's kind ("Folder", "Application", ...) is what LaunchServices names it.
// Test: tests/URLLocalizedTypeDescription.m
static CFStringRef CFURLCreateLocalizedTypeDescription(CFURLRef url, CFErrorRef *error)
{
    struct stat info;
    if (!CFURLStat(url, &info))
    {
        resourceReadError(error);
        return NULL;
    }

    CFURLEnsureLaunchServices();
    CFStringRef kind = NULL;
    if (LSCopyKind == NULL)
    {
        if (error != NULL && UTLoadError != NULL)
            *error = (CFErrorRef)CFRetain(UTLoadError);
        return NULL;
    }
    if (LSCopyKind(url, &kind) != 0)
        kind = NULL;
    return kind;
}

// Whether the URL's path, with symbolic links resolved, is the mount point of the volume it is on.
static Boolean CFURLIsMountRoot(CFURLRef url)
{
    UInt8 path[PATH_MAX] = { 0 };
    char resolved[PATH_MAX];
    struct statfs st;
    return CFURLGetFileSystemRepresentation(url, true, path, PATH_MAX)
        && realpath((const char *)path, resolved) != NULL && statfs(resolved, &st) == 0
        && strcmp(resolved, st.f_mntonname) == 0;
}

static Boolean CFURLIsAliasFile(const UInt8 *path, const struct stat *info);

// Links, volumes (a mount point is public.volume, whatever its name), folders, directory types that
// are declared (.app) and files; a path with no extension is public.data (public.unix-executable
// when executable).
static CFStringRef CFURLCreateTypeIdentifier(CFURLRef url, CFErrorRef *error)
{
    CFURLEnsureLaunchServices();
    if (UTCreatePreferredIdentifierForTag == NULL || UTConformsTo == NULL || UTTagClassFilenameExtension == NULL)
    {
        if (error != NULL && UTLoadError != NULL)
            *error = (CFErrorRef)CFRetain(UTLoadError);
        return NULL;
    }

    struct stat info;
    if (!CFURLStat(url, &info))
    {
        resourceReadError(error);
        return NULL;
    }

    if (S_ISLNK(info.st_mode))
        return CFRetain(CFSTR("public.symlink"));

    UInt8 itemPath[PATH_MAX] = { 0 };
    if (CFURLGetFileSystemRepresentation(url, true, itemPath, PATH_MAX) && CFURLIsAliasFile(itemPath, &info))
        return CFRetain(CFSTR("com.apple.alias-file"));

    CFStringRef extension = CFURLCopyPathExtension(url);
    Boolean hasExtension = extension != NULL && CFStringGetLength(extension) > 0;
    CFStringRef result = NULL;

    if (S_ISDIR(info.st_mode) && CFURLIsMountRoot(url))
    {
        result = CFRetain(CFSTR("public.volume"));
    }
    else if (S_ISDIR(info.st_mode))
    {
        if (hasExtension)
        {
            CFStringRef candidate = UTCreatePreferredIdentifierForTag(*UTTagClassFilenameExtension, extension, CFSTR("public.directory"));
            // An extension that no type declares comes back as a dynamic identifier: a plain folder.
            if (candidate != NULL && !CFStringHasPrefix(candidate, CFSTR("dyn.")) && UTConformsTo(candidate, CFSTR("public.directory")))
                result = candidate;
            else if (candidate != NULL)
                CFRelease(candidate);
        }
        if (result == NULL)
            result = CFRetain(CFSTR("public.folder"));
    }
    else if (hasExtension)
    {
        result = UTCreatePreferredIdentifierForTag(*UTTagClassFilenameExtension, extension, CFSTR("public.data"));
    }
    else
    {
        result = CFRetain((info.st_mode & (S_IXUSR | S_IXGRP | S_IXOTH)) ? CFSTR("public.unix-executable") : CFSTR("public.data"));
    }

    if (extension != NULL)
        CFRelease(extension); // CFURLCopyPathExtension returns NULL for paths without an extension
    return result;
}

// NSURLContentTypeKey: the UTType object for the item's uniform type identifier. UTType belongs to
// UniformTypeIdentifiers, a framework above Foundation, so it is reached through the Objective-C
// runtime once an identifier exists; a process without the framework reads the key as nil.
static CFTypeRef CFURLCreateContentType(CFURLRef url, CFErrorRef *error)
{
    CFStringRef identifier = CFURLCreateTypeIdentifier(url, error);
    if (identifier == NULL)
        return NULL;

    static __CFOnceToken once;
    static Class typeClass;
    CF_ONCE_BEGIN(once)
        typeClass = objc_getClass("UTType");
        if (typeClass == Nil)
        {
            dlopen("/System/Library/Frameworks/UniformTypeIdentifiers.framework/UniformTypeIdentifiers", RTLD_LAZY | RTLD_LOCAL);
            typeClass = objc_getClass("UTType");
        }
    CF_ONCE_END(once);

    CFTypeRef result = NULL;
    if (typeClass != Nil)
    {
        id type = [typeClass typeWithIdentifier:(NSString *)identifier];
        if (type != nil)
            result = CFRetain(type);
    }
    CFRelease(identifier);
    return result;
}

// The Finder flags live in bytes 8 and 9 (big endian) of the 32-byte "com.apple.FinderInfo"
// extended attribute; kExtensionIsHidden is the 0x0010 bit of that word, kHasBundle the 0x2000 bit and
// kIsInvisible the 0x4000 bit.
enum {
    kFinderInfoSize = 32,
    kFinderFlagsOffset = 8,
    kFinderExtensionIsHidden = 0x0010,
    kFinderHasBundle = 0x2000,
    kFinderIsInvisible = 0x4000,
    kFinderIsAlias = 0x8000,
};

// Reads the FinderInfo of the item itself (a symbolic link is not followed). Returns false
// with errno set when the item cannot be accessed; an item without FinderInfo, or on a file
// system that cannot hold extended attributes, reads as all zeros.
static Boolean CFURLReadFinderInfo(CFURLRef url, UInt8 *info)
{
    UInt8 path[PATH_MAX] = { 0 };

    memset(info, 0, kFinderInfoSize);
    if (!CFURLGetFileSystemRepresentation(url, true, path, PATH_MAX))
    {
        errno = EINVAL;
        return false;
    }

    ssize_t length = getxattr((const char *)path, XATTR_FINDERINFO_NAME, info, kFinderInfoSize, 0, XATTR_NOFOLLOW);
    if (length < 0)
    {
        if (errno == ENOATTR || errno == ENOTSUP || errno == EPERM)
        {
            return true;
        }
        return false;
    }
    return true;
}

static Boolean CFFinderInfoHasBundleBit(const UInt8 *info)
{
    return (((info[kFinderFlagsOffset] << 8) | info[kFinderFlagsOffset + 1]) & kFinderHasBundle) != 0;
}

// Whether the item has the Finder's bundle bit.
static Boolean CFURLHasBundleBit(CFURLRef url)
{
    UInt8 info[kFinderInfoSize];

    return CFURLReadFinderInfo(url, info) && CFFinderInfoHasBundleBit(info);
}

// The same for an open file or directory.
CF_PRIVATE Boolean _CFDescriptorHasBundleBit(int fd)
{
    UInt8 info[kFinderInfoSize] = { 0 };

    return fgetxattr(fd, XATTR_FINDERINFO_NAME, info, kFinderInfoSize, 0, 0) >= kFinderFlagsOffset + 2 && CFFinderInfoHasBundleBit(info);
}

// Whether the item is an alias file: a regular file with the Finder's alias flag.
static Boolean CFURLIsAliasFile(const UInt8 *path, const struct stat *info)
{
    UInt8 finderInfo[kFinderInfoSize] = { 0 };

    return S_ISREG(info->st_mode)
        && getxattr((const char *)path, XATTR_FINDERINFO_NAME, finderInfo, kFinderInfoSize, 0, XATTR_NOFOLLOW) >= kFinderFlagsOffset + 2
        && (((finderInfo[kFinderFlagsOffset] << 8) | finderInfo[kFinderFlagsOffset + 1]) & kFinderIsAlias) != 0;
}

static Boolean CFURLCopyExtensionIsHidden(CFURLRef url, Boolean *hidden)
{
    UInt8 info[kFinderInfoSize];

    if (!CFURLReadFinderInfo(url, info))
    {
        return false;
    }
    *hidden = (((info[kFinderFlagsOffset] << 8) | info[kFinderFlagsOffset + 1]) & kFinderExtensionIsHidden) != 0;
    return true;
}

// The provider LaunchServices registers to answer kCFURLIsPackageKey from its type registry.
static _CFURLPackageProvider CFURLPackageProvider;
static _CFURLPackageProvider CFURLPackageTypeProvider;

void _CFURLSetPackageProvider(_CFURLPackageProvider provider)
{
    __atomic_store_n(&CFURLPackageProvider, provider, __ATOMIC_RELEASE);
}

void _CFURLSetPackageTypeProvider(_CFURLPackageProvider provider)
{
    __atomic_store_n(&CFURLPackageTypeProvider, provider, __ATOMIC_RELEASE);
}

CF_PRIVATE Boolean _CFURLDirectoryTypeIsPackage(CFURLRef url, Boolean lookInside);

// Whether an existing directory is a package. The Finder's bundle bit makes any directory one.
// Everything else depends on the directory's type (an extension declared as conforming to
// com.apple.package, or a document type declared as a package), which only LaunchServices knows.
// As on macOS, where a program that links only CoreFoundation gets LaunchServices loaded on its
// first package question, LaunchServices is loaded here if nothing has registered yet; it
// registers its provider when it loads. Without it, only the bundle bit counts.
// Without lookInside the answer comes from the bundle bit and the name, if LaunchServices offers that.
CF_PRIVATE Boolean _CFURLDirectoryIsPackage(CFURLRef url, Boolean lookInside)
{
    return CFURLHasBundleBit(url) || _CFURLDirectoryTypeIsPackage(url, lookInside);
}

// The same without the bundle bit.
CF_PRIVATE Boolean _CFURLDirectoryTypeIsPackage(CFURLRef url, Boolean lookInside)
{
    _CFURLPackageProvider provider = __atomic_load_n(&CFURLPackageProvider, __ATOMIC_ACQUIRE);
    if (provider == NULL)
    {
        CFURLEnsureLaunchServices();
        provider = __atomic_load_n(&CFURLPackageProvider, __ATOMIC_ACQUIRE);
    }
    if (!lookInside)
    {
        _CFURLPackageProvider typeProvider = __atomic_load_n(&CFURLPackageTypeProvider, __ATOMIC_ACQUIRE);
        if (typeProvider != NULL)
        {
            provider = typeProvider;
        }
    }
    return provider != NULL && provider(url);
}

// Sets or clears one of the Finder flags, leaving the rest of the FinderInfo as it is.
static Boolean CFURLSetFinderFlag(CFURLRef url, UInt16 flag, Boolean hidden)
{
    UInt8 info[kFinderInfoSize];
    UInt8 path[PATH_MAX] = { 0 };

    if (!CFURLReadFinderInfo(url, info))
    {
        return false;
    }

    UInt16 flags = (info[kFinderFlagsOffset] << 8) | info[kFinderFlagsOffset + 1];
    UInt16 updated = hidden ? (flags | flag) : (flags & ~flag);
    if (updated == flags && (hidden == false))
    {
        // Nothing to clear, and no attribute needs to be created for that.
        return true;
    }

    info[kFinderFlagsOffset] = updated >> 8;
    info[kFinderFlagsOffset + 1] = updated & 0xFF;

    CFURLGetFileSystemRepresentation(url, true, path, PATH_MAX);
    return setxattr((const char *)path, XATTR_FINDERINFO_NAME, info, kFinderInfoSize, 0, XATTR_NOFOLLOW) == 0;
}

static Boolean CFURLSetExtensionIsHidden(CFURLRef url, Boolean hidden)
{
    return CFURLSetFinderFlag(url, kFinderExtensionIsHidden, hidden);
}

// Whether the item is hidden: a name starting with ".", UF_HIDDEN in its flags, or the Finder's invisible flag
// (as observed on macOS 10.14.4 and 26.7.3; tests/URLIsHidden.m)
static Boolean CFURLIsHidden(CFURLRef url)
{
    Boolean hidden = false;
    CFStringRef lastPathComp = CFURLCopyLastPathComponent(url);
    if (lastPathComp != NULL)
    {
        hidden = CFStringGetLength(lastPathComp) > 0 && CFStringGetCharacterAtIndex(lastPathComp, 0) == '.';
        CFRelease(lastPathComp);
    }
    if (hidden)
    {
        return true;
    }

    UInt8 path[PATH_MAX] = { 0 };
    struct stat info;
    if (CFURLGetFileSystemRepresentation(url, true, path, PATH_MAX) && lstat((const char *)path, &info) == 0
        && (info.st_flags & UF_HIDDEN) != 0)
    {
        return true;
    }

    UInt8 finderInfo[kFinderInfoSize];
    return CFURLReadFinderInfo(url, finderInfo)
        && (((finderInfo[kFinderFlagsOffset] << 8) | finderInfo[kFinderFlagsOffset + 1]) & kFinderIsInvisible) != 0;
}

// Hides or shows the item as macOS does: the Finder's invisible flag and UF_HIDDEN. Succeeds if either could be
// stored (file systems without file flags, such as Linux ones, keep only the FinderInfo); otherwise errno is set.
static Boolean CFURLSetHidden(CFURLRef url, Boolean hidden)
{
    UInt8 path[PATH_MAX] = { 0 };
    struct stat info;
    if (!CFURLGetFileSystemRepresentation(url, true, path, PATH_MAX))
    {
        errno = EINVAL;
        return false;
    }
    if (lstat((const char *)path, &info) != 0)
    {
        return false;
    }

    Boolean storedInfo = CFURLSetFinderFlag(url, kFinderIsInvisible, hidden);
    int infoErrno = errno;
    u_int flags = hidden ? (info.st_flags | UF_HIDDEN) : (info.st_flags & ~UF_HIDDEN);
    Boolean storedFlags = flags == info.st_flags || lchflags((const char *)path, flags) == 0;
    if (!storedInfo && !storedFlags)
    {
        errno = infoErrno;
        return false;
    }
    return true;
}

// A failed change of an item is reported as the Cocoa file-writing error with the POSIX error underneath.
static void cocoaWriteError(CFErrorRef *error, int posixCode) {
    if (error == NULL)
    {
        return;
    }

    CFIndex code = 512; // NSFileWriteUnknownError
    if (posixCode == ENOENT || posixCode == ENOTDIR)
    {
        code = 4; // NSFileNoSuchFileError
    }
    else if (posixCode == EACCES || posixCode == EPERM)
    {
        code = 513; // NSFileWriteNoPermissionError
    }
    else if (posixCode == EROFS)
    {
        code = 642; // NSFileWriteVolumeReadOnlyError
    }

    CFErrorRef underlying = CFErrorCreate(kCFAllocatorDefault, kCFErrorDomainPOSIX, posixCode, NULL);
    const CFStringRef keys[1] = { kCFErrorUnderlyingErrorKey };
    CFTypeRef values[1] = { underlying };
    *error = CFErrorCreateWithUserInfoKeysAndValues(kCFAllocatorDefault, kCFErrorDomainCocoa, code, (const void *const *)keys, (const void *const *)values, 1);
    CFRelease(underlying);
}

// Sets or clears the user or the system immutable flag of the item (of a symbolic link itself) and returns the
// state to keep, retained, or NULL with the error. Like macOS (black-box observation on 10.14.4 and 26.7.3), the
// system flag is left as it is, without an error, for anyone but root. Test: tests/URLIsImmutable.m
static CFTypeRef CFURLSetImmutable(CFURLRef url, Boolean systemFlag, CFTypeRef value, CFErrorRef *error)
{
    Boolean immutable = false;
    if (CFGetTypeID(value) == CFBooleanGetTypeID())
    {
        immutable = CFBooleanGetValue(value);
    }
    else
    {
        int number = 0;
        CFNumberGetValue(value, kCFNumberIntType, &number);
        immutable = number != 0;
    }

    UInt8 path[PATH_MAX] = { 0 };
    struct stat info;
    if (!CFURLGetFileSystemRepresentation(url, true, path, PATH_MAX))
    {
        cocoaWriteError(error, EINVAL);
        return NULL;
    }
    if (lstat((const char *)path, &info) != 0)
    {
        cocoaWriteError(error, errno);
        return NULL;
    }

    u_int flag = systemFlag ? SF_IMMUTABLE : UF_IMMUTABLE;
    u_int flags = immutable ? (info.st_flags | flag) : (info.st_flags & ~flag);
    if (flags != info.st_flags)
    {
        if (systemFlag && geteuid() != 0)
        {
            flags = info.st_flags;
        }
        else if (lchflags((const char *)path, flags) != 0)
        {
            cocoaWriteError(error, errno);
            return NULL;
        }
    }
    return CFRetain((flags & flag) != 0 ? kCFBooleanTrue : kCFBooleanFalse);
}

static pthread_mutex_t resInfoLock = PTHREAD_MUTEX_INITIALIZER;

// The volume a file URL's path is on: its statfs, and the name and UUID getattrlist gives for the mount point (an
// empty name and a null UUID when it gives none). False for a non-file URL or a path that does not exist.
static Boolean volumeInfoForURL(CFURLRef url, struct statfs *outStat, char *outName, size_t nameSize, uuid_t outUUID)
{
    UInt8 path[PATH_MAX] = { 0 };
    struct attrlist request = { 0 };
    struct
    {
        u_int32_t length;
        attrreference_t name;
        uuid_t uuid;
        char names[NAME_MAX * 3 + 1];
    } __attribute__((aligned(4), packed)) reply;

    outName[0] = 0;
    uuid_clear(outUUID);
    if (!CFURLGetFileSystemRepresentation(url, true, path, PATH_MAX) || statfs((const char *)path, outStat) != 0)
    {
        return false;
    }

    request.bitmapcount = ATTR_BIT_MAP_COUNT;
    request.volattr = ATTR_VOL_INFO | ATTR_VOL_NAME | ATTR_VOL_UUID;
    if (getattrlist(outStat->f_mntonname, &request, &reply, sizeof(reply), 0) == 0)
    {
        const char *name = (const char *)&reply.name + reply.name.attr_dataoffset;
        const char *end = (const char *)&reply + sizeof(reply);
        if (reply.name.attr_length > 0 && name + reply.name.attr_length <= end)
        {
            strlcpy(outName, name, nameSize < reply.name.attr_length ? nameSize : reply.name.attr_length);
        }
        uuid_copy(outUUID, reply.uuid);
    }
    return true;
}

static Boolean isVolumeKey(CFStringRef key)
{
    static const CFStringRef *const keys[] = {
        &kCFURLVolumeNameKey, &kCFURLVolumeLocalizedNameKey, &kCFURLVolumeUUIDStringKey,
        &kCFURLVolumeIsRemovableKey, &kCFURLVolumeIsEjectableKey,
        &kCFURLVolumeIsLocalKey, &kCFURLVolumeIsInternalKey, &kCFURLVolumeIsBrowsableKey,
        &kCFURLVolumeIsAutomountedKey, &kCFURLVolumeLocalizedFormatDescriptionKey, &kCFURLVolumeURLKey,
        &kCFURLVolumeIdentifierKey,
    };
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++)
    {
        if (CFEqual(key, *keys[i]))
        {
            return true;
        }
    }
    return CFEqual(key, (CFStringRef)NSURLVolumeIsRootFileSystemKey) || CFEqual(key, (CFStringRef)NSURLVolumeTypeNameKey)
        || CFEqual(key, (CFStringRef)NSURLVolumeSubtypeKey) || CFEqual(key, (CFStringRef)NSURLVolumeMountFromLocationKey);
}

static CFStringRef createVolumeFormatDescription(const struct statfs *st)
{
    if (strcmp(st->f_fstypename, "hfs") == 0)
    {
        return (st->f_flags & MNT_JOURNALED) ? CFSTR("Mac OS Extended (Journaled)") : CFSTR("Mac OS Extended");
    }
    if (strcmp(st->f_fstypename, "apfs") == 0)
    {
        return CFSTR("APFS");
    }
    return CFStringCreateWithCString(kCFAllocatorDefault, st->f_fstypename, kCFStringEncodingUTF8);
}

// The volume resource keys (isVolumeKey) for the volume that contains the URL's path. NULL for a URL that is not on
// a volume, and for a key the volume has no value for.
static CFTypeRef createVolumePropertyForKey(CFURLRef url, CFStringRef key)
{
    struct statfs st;
    char name[NAME_MAX * 3 + 1];
    uuid_t uuid;
    Boolean removable, local;

    if (!volumeInfoForURL(url, &st, name, sizeof(name), uuid))
    {
        return NULL;
    }
    removable = (st.f_flags & MNT_REMOVABLE) != 0;
    local = (st.f_flags & MNT_LOCAL) != 0;

    if (CFEqual(key, kCFURLVolumeNameKey) || CFEqual(key, kCFURLVolumeLocalizedNameKey))
    {
        return name[0] ? CFStringCreateWithCString(kCFAllocatorDefault, name, kCFStringEncodingUTF8) : NULL;
    }
    if (CFEqual(key, kCFURLVolumeUUIDStringKey))
    {
        uuid_string_t text;
        if (uuid_is_null(uuid))
        {
            return NULL;
        }
        uuid_unparse_upper(uuid, text);
        return CFStringCreateWithCString(kCFAllocatorDefault, text, kCFStringEncodingASCII);
    }
    // Ejectable is the same as removable: CoreFoundation does not ask DiskArbitration, and every removable volume
    // Darling has is a disk image, which DiskArbitration reports as ejectable (as macOS does).
    if (CFEqual(key, kCFURLVolumeIsRemovableKey) || CFEqual(key, kCFURLVolumeIsEjectableKey))
    {
        return removable ? kCFBooleanTrue : kCFBooleanFalse;
    }
    if (CFEqual(key, kCFURLVolumeIsLocalKey))
    {
        return local ? kCFBooleanTrue : kCFBooleanFalse;
    }
    if (CFEqual(key, kCFURLVolumeIsInternalKey))
    {
        // macOS gives no value (nil) for a disk image's volume, and YES for its internal disk.
        return (local && !removable) ? kCFBooleanTrue : NULL;
    }
    if (CFEqual(key, kCFURLVolumeIsBrowsableKey))
    {
        return (st.f_flags & MNT_DONTBROWSE) ? kCFBooleanFalse : kCFBooleanTrue;
    }
    if (CFEqual(key, (CFStringRef)NSURLVolumeIsRootFileSystemKey))
    {
        return (st.f_flags & MNT_ROOTFS) ? kCFBooleanTrue : kCFBooleanFalse;
    }
    if (CFEqual(key, kCFURLVolumeIsAutomountedKey))
    {
        return (st.f_flags & MNT_AUTOMOUNTED) ? kCFBooleanTrue : kCFBooleanFalse;
    }
    if (CFEqual(key, kCFURLVolumeLocalizedFormatDescriptionKey))
    {
        return createVolumeFormatDescription(&st);
    }
    if (CFEqual(key, (CFStringRef)NSURLVolumeTypeNameKey))
    {
        return CFStringCreateWithCString(kCFAllocatorDefault, st.f_fstypename, kCFStringEncodingUTF8);
    }
    if (CFEqual(key, (CFStringRef)NSURLVolumeSubtypeKey))
    {
        int subtype = (int)st.f_fssubtype;
        return CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &subtype);
    }
    if (CFEqual(key, (CFStringRef)NSURLVolumeMountFromLocationKey))
    {
        const char *from = strncmp(st.f_mntfromname, "/dev/", 5) == 0 ? st.f_mntfromname + 5 : st.f_mntfromname;
        return CFStringCreateWithCString(kCFAllocatorDefault, from, kCFStringEncodingUTF8);
    }
    if (CFEqual(key, kCFURLVolumeURLKey))
    {
        return CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault, (const UInt8 *)st.f_mntonname,
            strlen(st.f_mntonname), true);
    }
    if (CFEqual(key, kCFURLVolumeIdentifierKey))
    {
        return CFDataCreate(kCFAllocatorDefault, (const UInt8 *)&st.f_fsid, sizeof(st.f_fsid));
    }
    return NULL;
}

static CFStringRef createCanonicalPathProperty(CFURLRef url, CFErrorRef *error)
{
    if (!_CFURLIsFileURL(url))
    {
        return NULL;
    }

    char path[PATH_MAX];
    if (!CFURLGetFileSystemRepresentation(url, true, (UInt8 *)path, sizeof(path)))
    {
        cocoaReadError(error, EINVAL);
        return NULL;
    }

    size_t length = strlen(path);
    while (length > 1 && path[length - 1] == '/')
    {
        path[--length] = '\0';
    }

    struct stat item;
    if (lstat(path, &item) != 0)
    {
        resourceReadError(error);
        return NULL;
    }

    char resolved[PATH_MAX];
    if (!S_ISLNK(item.st_mode))
    {
        if (realpath(path, resolved) == NULL)
        {
            resourceReadError(error);
            return NULL;
        }
    }
    else
    {
        // This key describes the final link itself, including a dangling link.
        // Resolve its parent so symlinks in intermediate components still canonicalize.
        char *separator = strrchr(path, '/');
        const char *name = separator == NULL ? path : separator + 1;
        const char *parent = ".";
        if (separator == path)
        {
            parent = "/";
        }
        else if (separator != NULL)
        {
            *separator = '\0';
            parent = path;
        }

        char resolvedParent[PATH_MAX];
        if (realpath(parent, resolvedParent) == NULL)
        {
            resourceReadError(error);
            return NULL;
        }

        int written = snprintf(resolved, sizeof(resolved), "%s%s%s", resolvedParent,
            strcmp(resolvedParent, "/") == 0 ? "" : "/", name);
        if (written < 0 || (size_t)written >= sizeof(resolved))
        {
            cocoaReadError(error, ENAMETOOLONG);
            return NULL;
        }
    }

    return CFStringCreateWithFileSystemRepresentation(kCFAllocatorDefault, resolved);
}

// Reports that the object a file reference URL names cannot be found
static void unresolvedReferenceError(CFURLRef url, CFIndex code, CFErrorRef *error)
{
    if (error != NULL)
    {
        const void *keys[1] = { kCFErrorURLKey };
        const void *values[1] = { url };
        *error = CFErrorCreateWithUserInfoKeysAndValues(kCFAllocatorDefault, kCFErrorDomainCocoa, code, keys, values, 1);
    }
}

static Boolean isUnresolvedReferenceURL(CFURLRef url)
{
    UInt8 path[PATH_MAX];
    return CFURLIsFileReferenceURL(url) && !CFURLGetFileSystemRepresentation(url, true, path, PATH_MAX);
}

static CFTypeRef CFURLCreatePropertyForKey(CFURLRef url, CFStringRef key, struct CFURLItemInfo *item, CFErrorRef *error)
{
    CFTypeRef value = NULL;
    struct stat info;
    if (isUnresolvedReferenceURL(url))
    {
        // NSFileNoSuchFileError for the path, NSFileReadInvalidFileNameError for the other keys
        unresolvedReferenceError(url, CFEqual(key, kCFURLPathKey) ? 4 : 258, error);
        return NULL;
    }
    // NOTE: not all of the properties are currently supported, however the most common ones should have quasi-reasonable implementations
    if (isVolumeKey(key))
    {
        value = createVolumePropertyForKey(url, key);
    }
    else if (CFEqual(key, kCFURLNameKey))
    {
        // Key for the resource's name in the file system, returned as a CFString object. It is the last
        // path component as it is, extension included, and an item that is not there is a read error.
        if (CFURLStatItem(url, item, &info))
        {
            value = CFURLCopyLastPathComponent(url);
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLLocalizedNameKey))
    {
        // Key for the resource's localized or extension-hidden name, returned as a CFString object: the file
        // name, without its extension when the item has the extension-hidden flag set.
        if (CFURLStatItem(url, item, &info))
        {
            Boolean hidden = false;
            if (CFURLCopyExtensionIsHidden(url, &hidden) && hidden)
            {
                CFURLRef trimmed = CFURLCreateCopyDeletingPathExtension(kCFAllocatorDefault, url);
                value = CFURLCopyLastPathComponent(trimmed);
                CFRelease(trimmed);
            }
            else
            {
                value = CFURLCopyLastPathComponent(url);
            }
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLPathKey))
    {
        // A CFString value containing the URL’s path as a file system path. (read-only)
        value = CFURLCopyFileSystemPath(url, kCFURLPOSIXPathStyle);
    }
    else if (CFEqual(key, (CFStringRef)NSURLCanonicalPathKey))
    {
        value = createCanonicalPathProperty(url, error);
    }
    else if (CFEqual(key, kCFURLIsRegularFileKey))
    {
        // Key for determining whether the resource is a regular file, as opposed to a directory or a symbolic link. Returned as a CFBoolean object.
        if (CFURLStatItem(url, item, &info))
        {
            value = S_ISREG(info.st_mode) ? kCFBooleanTrue : kCFBooleanFalse;
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLIsDirectoryKey))
    {
        // Key for determining whether the resource is a directory, returned as a CFBoolean object.
        if (CFURLStatItem(url, item, &info))
        {
            value = S_ISDIR(info.st_mode) ? kCFBooleanTrue : kCFBooleanFalse;
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLIsSymbolicLinkKey))
    {
        // Key for determining whether the resource is a directory, returned as a CFBoolean object.
        if (CFURLStatItem(url, item, &info))
        {
            value = S_ISLNK(info.st_mode) ? kCFBooleanTrue : kCFBooleanFalse;
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLIsVolumeKey))
    {
        Boolean isRoot = false;

        if (CFURLGetIsVolumeRoot(url, &isRoot))
        {
            value = isRoot ? kCFBooleanTrue : kCFBooleanFalse;
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLIsPackageKey))
    {
        // Key for whether the resource is a package: a directory (a symbolic link is not one)
        // that is presented as a single file. Returned as a CFBoolean object.
        if (CFURLStatItem(url, item, &info))
        {
            value = (S_ISDIR(info.st_mode) && _CFURLDirectoryIsPackage(url, true)) ? kCFBooleanTrue : kCFBooleanFalse;
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLIsSystemImmutableKey))
    {
        // Key for determining whether the resource's system immutable bit is set, returned as a CFBoolean object.
        if (CFURLStatItem(url, item, &info))
        {
            value = (info.st_flags & SF_IMMUTABLE) != 0 ? kCFBooleanTrue : kCFBooleanFalse;
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLIsUserImmutableKey))
    {
        // Key for determining whether the resource's user immutable bit is set, returned as a CFBoolean object.
        if (CFURLStatItem(url, item, &info))
        {
            value = (info.st_flags & UF_IMMUTABLE) != 0 ? kCFBooleanTrue : kCFBooleanFalse;
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLIsHiddenKey))
    {
        value = CFURLIsHidden(url) ? kCFBooleanTrue : kCFBooleanFalse;
    }
    else if (CFEqual(key, kCFURLHasHiddenExtensionKey))
    {
        // Key for whether the Finder hides the file name extension, returned as a CFBoolean
        // object from the extension-hidden bit of the item's FinderInfo.
        Boolean hidden = false;

        if (CFURLCopyExtensionIsHidden(url, &hidden))
        {
            value = hidden ? kCFBooleanTrue : kCFBooleanFalse;
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLCreationDateKey))
    {
        // Key for the resource’s creation date, returned as a CFDate object if the volume supports creation dates, or nil if creation dates are unsupported.
        if (CFURLStatItem(url, item, &info))
        {
            value = CFDateCreate(kCFAllocatorDefault, _CFAbsoluteTimeFromFileTimeSpec(info.st_ctimespec));
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLContentAccessDateKey))
    {
        if (CFURLStatItem(url, item, &info))
        {
            value = CFDateCreate(kCFAllocatorDefault, _CFAbsoluteTimeFromFileTimeSpec(info.st_atimespec));
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLContentModificationDateKey))
    {
        if (CFURLStatItem(url, item, &info))
        {
            value = CFDateCreate(kCFAllocatorDefault, _CFAbsoluteTimeFromFileTimeSpec(info.st_mtimespec));
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLAttributeModificationDateKey))
    {
        if (CFURLStatItem(url, item, &info))
        {
            value = CFDateCreate(kCFAllocatorDefault, _CFAbsoluteTimeFromFileTimeSpec(info.st_mtimespec));
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLLinkCountKey))
    {
        // Key for the number of hard links to the resource, returned as a CFNumber object.
        if (CFURLStatItem(url, item, &info))
        {
            value = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &info.st_nlink);
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLParentDirectoryURLKey))
    {
        // Key for the parent directory of the resource, returned as a CFURL object, or nil if the resource is the root directory of its volume.
        Boolean isRoot = false;

        // A missing item is the same file read error as for the other keys (macOS 26.7.3 gives error 260 for it,
        // tier 2 observation; test: tests/nsurl-volume-and-identifier-keys.m). When the root question cannot be
        // answered for another reason (a directory that may not be searched) the parent is the URL's parent.
        if (!CFURLGetIsVolumeRoot(url, &isRoot))
        {
            if (errno == ENOENT || errno == ENOTDIR)
            {
                resourceReadError(error);
            }
            else
            {
                value = CFURLCreateCopyDeletingLastPathComponent(kCFAllocatorDefault, url);
            }
        }
        else if (!isRoot)
        {
            value = CFURLCreateCopyDeletingLastPathComponent(kCFAllocatorDefault, url);
        }
    }
    else if (CFEqual(key, kCFURLIsAliasFileKey))
    {
        // True for an alias file and for a symbolic link.
        UInt8 path[PATH_MAX] = { 0 };
        struct stat info;
        if (CFURLGetFileSystemRepresentation(url, true, path, PATH_MAX) && lstat((const char *)path, &info) == 0)
            value = CFRetain(S_ISLNK(info.st_mode) || CFURLIsAliasFile(path, &info) ? kCFBooleanTrue : kCFBooleanFalse);
        else
            resourceReadError(error);
    }
    else if (CFEqual(key, kCFURLTypeIdentifierKey))
    {
        // Key for the resource’s uniform type identifier (UTI), returned as a CFString object.
        value = CFURLCreateTypeIdentifier(url, error);
    }
    else if (CFEqual(key, CFSTR("NSURLContentTypeKey")))
    {
        value = CFURLCreateContentType(url, error);
    }
    else if (CFEqual(key, kCFURLLocalizedTypeDescriptionKey))
    {
        // Key for the resource’s localized type description, returned as a CFString object.
        value = CFURLCreateLocalizedTypeDescription(url, error);
    }
    else if (CFEqual(key, kCFURLLabelNumberKey))
    {
        // Key for the resource’s label number, returned as a CFNumber object.
    }
    else if (CFEqual(key, kCFURLLabelColorKey))
    {
        
    }
    else if (CFEqual(key, kCFURLLocalizedLabelKey))
    {
        
    }
    else if (CFEqual(key, kCFURLEffectiveIconKey))
    {
        
    }
    else if (CFEqual(key, kCFURLCustomIconKey))
    {
        
    }
    else if (CFEqual(key, kCFURLFileResourceIdentifierKey))
    {
        // Key for the resource’s unique identifier, returned as a CFType object.
        // This identifier can be used to determine equality between file system resources with the CFEqual function. Two resources are equal if they have the same file-system path or if their paths link to the same inode on the same file system.
        // The value of this identifier is not persistent across system restarts.
        // Available in iOS 5.0 and later.
        // The value is the device and inode numbers as CFData: equal data for paths to the same inode of one file system.
        if (CFURLStatItem(url, item, &info))
        {
            UInt64 identity[2] = { (UInt64)info.st_dev, (UInt64)info.st_ino };
            value = CFDataCreate(kCFAllocatorDefault, (const UInt8 *)identity, sizeof(identity));
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLFileSizeKey) || CFEqual(key, kCFURLTotalFileSizeKey) ||
             CFEqual(key, kCFURLFileAllocatedSizeKey) || CFEqual(key, kCFURLTotalFileAllocatedSizeKey))
    {
        // The file's size in bytes (or the space it takes on disk), as a CFNumber;
        // not available for a directory.
        if (CFURLStatItem(url, item, &info))
        {
            if (!S_ISDIR(info.st_mode))
            {
                long long size = (CFEqual(key, kCFURLFileSizeKey) || CFEqual(key, kCFURLTotalFileSizeKey))
                    ? (long long)info.st_size : (long long)info.st_blocks * 512;
                value = CFNumberCreate(kCFAllocatorDefault, kCFNumberLongLongType, &size);
            }
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLPreferredIOBlockSizeKey))
    {
        // Key for the optimal block size to use when reading or writing this file's data, returned as a CFNumber object, or NULL if the preferred size is not available.
        if (CFURLStatItem(url, item, &info))
        {
            value = CFNumberCreate(kCFAllocatorDefault, kCFNumberLongType, &info.st_blksize);
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLIsReadableKey))
    {
        // Key for determining whether the current process (as determined by the EUID) can read the resource, returned as a CFBoolean object.
        if (CFURLStatItem(url, item, &info))
        {
            value = (info.st_mode & S_IRUSR) == S_IRUSR ? kCFBooleanTrue : kCFBooleanFalse;
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLIsWritableKey))
    {
        // Key for determining whether the current process (as determined by the EUID) can write to the resource, returned as a CFBoolean object.
        if (CFURLStatItem(url, item, &info))
        {
            value = (info.st_mode & S_IWUSR) == S_IWUSR ? kCFBooleanTrue : kCFBooleanFalse;
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLIsExecutableKey))
    {
        // Key for determining whether the current process (as determined by the EUID) can execute the resource (if it is a file) or search the resource (if it is a directory), returned as a CFBoolean object.
        if (CFURLStatItem(url, item, &info))
        {
            value = (info.st_mode & S_IXUSR) == S_IXUSR ? kCFBooleanTrue : kCFBooleanFalse;
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLFileSecurityKey))
    {
        // Owner, group and permission bits; ACLs and UUIDs are not represented.
        if (CFURLStatItem(url, item, &info))
        {
            CFFileSecurityRef security = CFFileSecurityCreate(kCFAllocatorDefault);
            CFFileSecuritySetOwner(security, info.st_uid);
            CFFileSecuritySetGroup(security, info.st_gid);
            CFFileSecuritySetMode(security, info.st_mode & 07777);
            value = security;
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLIsExcludedFromBackupKey))
    {
        value = kCFBooleanTrue;
    }
    else if (CFEqual(key, kCFURLFileResourceTypeKey))
    {
        // Key for the resource’s object type, returned as a CFString object. See “File Resource Types” for possible values.
    }
    else if (CFEqual(key, kCFURLVolumeIsReadOnlyKey))
    {
        // The volume of the item a symbolic link points to, like the capacity keys below (statvfs follows links).
        UInt8 path[PATH_MAX] = { 0 };
        struct statvfs vfs;

        if (!CFURLGetFileSystemRepresentation(url, true, path, PATH_MAX))
        {
            errno = EINVAL;
            resourceReadError(error);
        }
        else if (statvfs((const char *)path, &vfs) == 0)
        {
            value = (vfs.f_flag & ST_RDONLY) ? kCFBooleanTrue : kCFBooleanFalse;
        }
        else
        {
            resourceReadError(error);
        }
    }
    else if (CFEqual(key, kCFURLVolumeAvailableCapacityKey))
    {
        UInt8 path[PATH_MAX] = { 0 };

        if (CFURLGetFileSystemRepresentation(url, true, path, PATH_MAX))
        {
            struct statvfs vfs;
            if (statvfs(path, &vfs) == 0)
            {
                long long b = ((UInt64)vfs.f_bavail) * vfs.f_bsize;
                value = CFNumberCreate(kCFAllocatorDefault, kCFNumberLongLongType, &b);
            }
        }
    }
    else if (CFEqual(key, kCFURLVolumeAvailableCapacityForImportantUsageKey))
    {
        UInt8 path[PATH_MAX] = { 0 };

        if (CFURLGetFileSystemRepresentation(url, true, path, PATH_MAX))
        {
            struct statvfs vfs;
            if (statvfs(path, &vfs) == 0)
            {
                long long b = ((UInt64)vfs.f_bfree) * vfs.f_bsize;
                value = CFNumberCreate(kCFAllocatorDefault, kCFNumberLongLongType, &b);
            }
        }
    }
    else if (CFEqual(key, kCFURLVolumeSupportsFileCloningKey) ||
             CFEqual(key, kCFURLVolumeSupportsSwapRenamingKey) ||
             CFEqual(key, kCFURLVolumeSupportsExclusiveRenamingKey) ||
             CFEqual(key, kCFURLVolumeSupportsImmutableFilesKey) ||
             CFEqual(key, kCFURLVolumeSupportsAccessPermissionsKey) ||
             CFEqual(key, kCFURLVolumeSupportsFileProtectionKey) ||
             CFEqual(key, kCFURLVolumeSupportsCompressionKey))
    {
        // These capabilities are not probed per file system yet: every volume is
        // reported as lacking them. That is the conservative answer (callers fall
        // back to the generic code path) and has not been checked against macOS
        // for any particular file system.
        value = kCFBooleanFalse;
    }
    else if (CFEqual(key, kCFURLVolumeTotalCapacityKey))
    {
        UInt8 path[PATH_MAX] = { 0 };

        if (CFURLGetFileSystemRepresentation(url, true, path, PATH_MAX))
        {
            struct statvfs vfs;
            if (statvfs(path, &vfs) == 0)
            {
                long long b = ((UInt64)vfs.f_blocks) * vfs.f_bsize;
                value = CFNumberCreate(kCFAllocatorDefault, kCFNumberLongLongType, &b);
            }
        }
    }

    return value;
}

static const void *nullSafeRetain(CFAllocatorRef allocator, const void *value)
{
    if (value != NULL)
    {
        return (const void *)CFRetain((CFTypeRef)value);
    }
    else
    {
        return NULL;
    }
}

static void nullSafeRelease(CFAllocatorRef allocator, const void *value)
{
    if (value != NULL)
    {
        CFRelease((CFTypeRef)value);
    }
}

static CFStringRef nullSafeCopyDescription(const void *value)
{
    if (value != NULL)
    {
        return CFCopyDescription((CFTypeRef)value);
    }
    else
    {
        return CFSTR("(null)");
    }
}

static Boolean nullSafeEqual(const void *value1, const void *value2)
{
    if (value1 == NULL || value2 == NULL)
    {
        return value1 == value2;
    }
    else
    {
        return CFEqual((CFTypeRef)value1, (CFTypeRef)value2);
    }
}


static CFDictionaryValueCallBacks nullSafeCallbacks = {
    0,
    &nullSafeRetain,
    &nullSafeRelease,
    &nullSafeCopyDescription,
    &nullSafeEqual,
};

static inline CFMutableDictionaryRef CFURLResourceInfo(CFURLRef url)
{
    if (url == NULL)
    {
        return NULL;
    }

    CFMutableDictionaryRef resourceInfo = __CFURLCopyPropertyCache(url);
    if (resourceInfo != NULL)
    {
        return resourceInfo;
    }

    CFMutableDictionaryRef candidate = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFCopyStringDictionaryKeyCallBacks, &nullSafeCallbacks);
    if (candidate == NULL)
    {
        return NULL;
    }
    resourceInfo = __CFURLCopyOrInstallPropertyCache(url, candidate);
    CFRelease(candidate);
    return resourceInfo;
}

static inline void CFURLResourceInfoUpdate(CFMutableDictionaryRef info, CFStringRef key, CFTypeRef value)
{
    pthread_mutex_lock(&resInfoLock);
    CFDictionarySetValue(info, key, value);
    pthread_mutex_unlock(&resInfoLock);
}

static inline void CFURLResourceInfoUpdateRelease(CFMutableDictionaryRef info, CFStringRef key, CFTypeRef value)
{
    pthread_mutex_lock(&resInfoLock);
    CFDictionarySetValue(info, key, value);
    CFRelease(info);
    pthread_mutex_unlock(&resInfoLock);
}

static inline void CFURLResourceInfoRelease(CFMutableDictionaryRef info)
{
    pthread_mutex_lock(&resInfoLock);
    CFRelease(info);
    pthread_mutex_unlock(&resInfoLock);
}

// The recorded value of key, retained under the lock: a writer may release the cache's reference at any time.
static CFTypeRef CFURLCopyRecordedValue(CFMutableDictionaryRef info, CFStringRef key)
{
    pthread_mutex_lock(&resInfoLock);
    CFTypeRef value = (CFTypeRef)CFDictionaryGetValue(info, key);
    if (value != NULL)
    {
        CFRetain(value);
    }
    pthread_mutex_unlock(&resInfoLock);
    return value;
}

// Temporary resource values belong to the URL object and are consulted only for keys that the
// system does not provide, so they never shadow a computed value. They live in a nested
// dictionary of the resource cache so that clearing the cache clears them too.
static const CFStringRef CFURLTemporaryValuesKey = CFSTR("_NSURLTemporaryResourceValues");

static CFTypeRef CFURLCopyTemporaryValue(CFMutableDictionaryRef info, CFStringRef key)
{
    CFTypeRef value = NULL;

    pthread_mutex_lock(&resInfoLock);
    CFMutableDictionaryRef temporary = (CFMutableDictionaryRef)CFDictionaryGetValue(info, CFURLTemporaryValuesKey);
    if (temporary != NULL)
    {
        value = CFDictionaryGetValue(temporary, key);
        if (value != NULL)
        {
            CFRetain(value);
        }
    }
    pthread_mutex_unlock(&resInfoLock);
    return value;
}

// QUIRK: temporary resource values are kept only for file URLs; reading a key set on another
// kind of URL reports success with no value. Not documented. Evidence: black-box observation
// on Mac OS X 10.14.4 and macOS 26.7.3 (tier 2), vd-upstream MC-NSURL-V430A.
// Test: nsurl-temporary-resource-values (non-file URL case).
static void CFURLSetTemporaryResourceValue(CFURLRef url, CFStringRef key, CFTypeRef value)
{
    // Observed on the same systems: a nil value leaves an earlier value in place.
    if (value == NULL || !_CFURLIsFileURL(url))
    {
        return;
    }

    CFMutableDictionaryRef info = CFURLResourceInfo(url);
    if (info == NULL)
    {
        return;
    }

    pthread_mutex_lock(&resInfoLock);
    CFMutableDictionaryRef temporary = (CFMutableDictionaryRef)CFDictionaryGetValue(info, CFURLTemporaryValuesKey);
    if (temporary == NULL)
    {
        temporary = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFCopyStringDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFDictionarySetValue(info, CFURLTemporaryValuesKey, temporary);
        CFRelease(temporary);
    }
    CFDictionarySetValue(temporary, key, value);
    CFRelease(info);
    pthread_mutex_unlock(&resInfoLock);
}

static void CFURLRemoveCachedResourceValue(CFURLRef url, CFStringRef key)
{
    CFMutableDictionaryRef info = CFURLResourceInfo(url);
    if (info == NULL)
    {
        return;
    }

    pthread_mutex_lock(&resInfoLock);
    CFDictionaryRemoveValue(info, key);
    CFMutableDictionaryRef temporary = (CFMutableDictionaryRef)CFDictionaryGetValue(info, CFURLTemporaryValuesKey);
    if (temporary != NULL)
    {
        CFDictionaryRemoveValue(temporary, key);
    }
    CFRelease(info);
    pthread_mutex_unlock(&resInfoLock);
}

static void CFURLRemoveAllCachedResourceValues(CFURLRef url)
{
    CFMutableDictionaryRef info = CFURLResourceInfo(url);
    if (info == NULL)
    {
        return;
    }

    pthread_mutex_lock(&resInfoLock);
    CFDictionaryRemoveAllValues(info);
    CFRelease(info);
    pthread_mutex_unlock(&resInfoLock);
}

Boolean CFURLCopyResourcePropertyForKey(CFURLRef url, CFStringRef key, void *propertyValueTypeRefPtr, CFErrorRef *error)
{
    if (propertyValueTypeRefPtr != NULL)
    {
        *(CFTypeRef *)propertyValueTypeRefPtr = NULL;
    }

    if (error != NULL)
    {
        *error = NULL;
    }

    CFMutableDictionaryRef resourceInfo = CFURLResourceInfo(url);
    if (resourceInfo == NULL)
    {
        return false;
    }
    CFTypeRef value = CFURLCopyRecordedValue(resourceInfo, key);
    // A hit is not written back: another thread may have cleared or replaced it since.
    Boolean cached = value != NULL;
    Boolean fromTemporary = false;
    Boolean failed = false;

    if (value == NULL)
    {
        CFErrorRef propertyError = NULL;
        struct CFURLItemInfo item = { .read = false };
        value = CFURLCreatePropertyForKey(url, key, &item, &propertyError);
        if (value == NULL && propertyError == NULL)
        {
            value = CFURLCopyTemporaryValue(resourceInfo, key);
            fromTemporary = value != NULL;
        }
        if (value == NULL && propertyError != NULL)
        {
            failed = true;
            if (error != NULL)
            {
                *error = propertyError;
            }
            else
            {
                CFRelease(propertyError);
            }
        }
    }

    if (propertyValueTypeRefPtr != NULL)
    {
        *(CFTypeRef *)propertyValueTypeRefPtr = value;
    }

    if (cached || fromTemporary)
    {
        CFURLResourceInfoRelease(resourceInfo);
    }
    else
    {
        CFURLResourceInfoUpdateRelease(resourceInfo, key, value);
    }

    // The caller owns the value (the Copy rule). The URL's resource cache holds its own reference.
    if (value != NULL && propertyValueTypeRefPtr == NULL)
    {
        CFRelease(value);
    }

    // A key that has no value and no error (not set, or not applicable to the item) is a
    // successful read of nil, as the documentation of getResourceValue:forKey:error: describes.
    return !failed;
}

CFDictionaryRef CFURLCopyResourcePropertiesForKeys(CFURLRef url, CFArrayRef keys, CFErrorRef *error)
{
    CFDictionaryRef props = NULL;
    CFTypeRef stack_keys[STACK_BUFFER_SIZE] = { NULL };
    CFTypeRef stack_values[STACK_BUFFER_SIZE] = { NULL };
    CFTypeRef *property_keys = &stack_keys[0];
    CFTypeRef *property_values = &stack_values[0];
    CFMutableDictionaryRef resourceInfo = CFURLResourceInfo(url);
    if (resourceInfo == NULL)
    {
        return NULL;
    }
    CFIndex count = CFArrayGetCount(keys);
    CFIndex propCount = 0;
    Boolean failed = false;
    struct CFURLItemInfo item = { .read = false };
    if (count > STACK_BUFFER_SIZE)
    {
        property_keys = malloc(sizeof(CFTypeRef) * count);

        if (property_keys == NULL)
        {
            CFURLResourceInfoRelease(resourceInfo);
            // populate malloc error here
            return NULL;
        }

        property_values = malloc(sizeof(CFTypeRef) * count);

        if (property_values == NULL)
        {
            free(property_keys);
            CFURLResourceInfoRelease(resourceInfo);
            // populate malloc error here
            return NULL;
        }
    }

    for (CFIndex idx = 0; idx < count; idx++)
    {
        CFStringRef key = CFArrayGetValueAtIndex(keys, idx);
        CFTypeRef value = CFURLCopyRecordedValue(resourceInfo, key);
        Boolean cached = value != NULL;
        Boolean fromTemporary = false;

        if (value == NULL)
        {
            CFErrorRef propertyError = NULL;
            value = CFURLCreatePropertyForKey(url, key, &item, &propertyError);
            if (value == NULL && propertyError == NULL)
            {
                value = CFURLCopyTemporaryValue(resourceInfo, key);
                fromTemporary = value != NULL;
            }
            if (value == NULL && propertyError != NULL)
            {
                // Like macOS, fail the whole request (e.g. a missing file) instead of leaving the key out.
                if (error != NULL)
                {
                    *error = propertyError;
                }
                else
                {
                    CFRelease(propertyError);
                }
                failed = true;
                break;
            }
        }

        if (!cached && !fromTemporary)
        {
            CFURLResourceInfoUpdate(resourceInfo, key, value);
        }

        if (value != NULL)
        {
            property_keys[propCount] = key;
            property_values[propCount] = value;
            propCount++;
        }

    }

    CFURLResourceInfoRelease(resourceInfo);

    if (!failed)
    {
        props = CFDictionaryCreate(kCFAllocatorDefault, property_keys, property_values, propCount, &kCFCopyStringDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    }

    if (property_keys != &stack_keys[0])
    {
        free(property_keys);
    }

    for (CFIndex idx = 0; idx < propCount; idx++)
    {
        CFRelease(property_values[idx]);
    }

    if (property_values != &stack_values[0])
    {
        free(property_values);
    }

    return props;
}

// What a directory entry already tells about an item, put into the resource cache of its URL if one of the keys asks
// for a part of it: the item need not be looked up again. The three values stay together, so that they always agree.
CF_PRIVATE void _CFURLCacheEntryType(CFURLRef url, mode_t type, CFArrayRef keys)
{
    CFRange all = CFRangeMake(0, CFArrayGetCount(keys));

    if (!CFArrayContainsValue(keys, all, kCFURLIsDirectoryKey) && !CFArrayContainsValue(keys, all, kCFURLIsRegularFileKey)
        && !CFArrayContainsValue(keys, all, kCFURLIsSymbolicLinkKey))
    {
        return;
    }

    CFMutableDictionaryRef resourceInfo = CFURLResourceInfo(url);
    if (resourceInfo == NULL)
    {
        return;
    }
    CFURLResourceInfoUpdate(resourceInfo, kCFURLIsDirectoryKey, S_ISDIR(type) ? kCFBooleanTrue : kCFBooleanFalse);
    CFURLResourceInfoUpdate(resourceInfo, kCFURLIsRegularFileKey, S_ISREG(type) ? kCFBooleanTrue : kCFBooleanFalse);
    CFURLResourceInfoUpdateRelease(resourceInfo, kCFURLIsSymbolicLinkKey, S_ISLNK(type) ? kCFBooleanTrue : kCFBooleanFalse);
}

// Reads only the URL's resource cache. A key counts as cached when the cache holds an entry for it,
// including an entry that records "not available" (a NULL value).
static Boolean CFURLCopyCachedResourceValue(CFURLRef url, CFStringRef key, CFTypeRef *value)
{
    CFMutableDictionaryRef info = CFURLResourceInfo(url);
    if (info == NULL)
    {
        return false;
    }

    pthread_mutex_lock(&resInfoLock);
    // The nested dictionary of temporary values is internal: never reported as a key of its own.
    Boolean cached = !CFEqual(key, CFURLTemporaryValuesKey) && CFDictionaryContainsKey(info, key);
    CFTypeRef cachedValue = cached ? (CFTypeRef)CFDictionaryGetValue(info, key) : NULL;
    if (cachedValue == NULL && !CFEqual(key, CFURLTemporaryValuesKey))
    {
        // A value set with CFURLSetTemporaryResourcePropertyForKey counts as cached (CFURLPriv.h: never causes I/O).
        // An earlier read may have recorded that the key has no value.
        CFMutableDictionaryRef temporary = (CFMutableDictionaryRef)CFDictionaryGetValue(info, CFURLTemporaryValuesKey);
        if (temporary != NULL && CFDictionaryContainsKey(temporary, key))
        {
            cached = true;
            cachedValue = CFDictionaryGetValue(temporary, key);
        }
    }
    if (cachedValue != NULL)
    {
        CFRetain(cachedValue);
    }
    pthread_mutex_unlock(&resInfoLock);
    CFURLResourceInfoRelease(info);

    *value = cachedValue;
    return cached;
}

Boolean _CFURLCopyResourcePropertyForKeyFromCache(CFURLRef url, CFStringRef key, void *cfTypeRefValue)
{
    CFTypeRef value = NULL;
    Boolean cached = CFURLCopyCachedResourceValue(url, key, &value);

    if (cfTypeRefValue != NULL)
    {
        *(CFTypeRef *)cfTypeRefValue = value;
    }
    else if (value != NULL)
    {
        CFRelease(value);
    }
    return cached;
}

CFDictionaryRef _CFURLCopyResourcePropertiesForKeysFromCache(CFURLRef url, CFArrayRef keys)
{
    CFMutableDictionaryRef props = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFCopyStringDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFIndex count = CFArrayGetCount(keys);

    for (CFIndex idx = 0; idx < count; idx++)
    {
        CFStringRef key = CFArrayGetValueAtIndex(keys, idx);
        CFTypeRef value = NULL;

        if (!CFURLCopyCachedResourceValue(url, key, &value))
        {
            CFRelease(props);
            return NULL;
        }
        if (value != NULL)
        {
            CFDictionarySetValue(props, key, value);
            CFRelease(value);
        }
    }
    return props;
}

Boolean _CFURLCacheResourcePropertyForKey(CFURLRef url, CFStringRef key, CFErrorRef *error)
{
    CFTypeRef value = NULL;
    Boolean ok = CFURLCopyResourcePropertyForKey(url, key, &value, error);

    if (value != NULL)
    {
        CFRelease(value);
    }
    return ok;
}

Boolean _CFURLCacheResourcePropertiesForKeys(CFURLRef url, CFArrayRef keys, CFErrorRef *error)
{
    CFDictionaryRef props = CFURLCopyResourcePropertiesForKeys(url, keys, error);

    if (props == NULL)
    {
        return false;
    }
    CFRelease(props);
    return true;
}

void CFURLClearResourcePropertyCache(CFURLRef url)
{
    CFURLRemoveAllCachedResourceValues(url);
}

void CFURLClearResourcePropertyCacheForKey(CFURLRef url, CFStringRef key)
{
    CFURLRemoveCachedResourceValue(url, key);
}

void CFURLSetTemporaryResourcePropertyForKey(CFURLRef url, CFStringRef key, CFTypeRef propertyValue)
{
    CFURLSetTemporaryResourceValue(url, key, propertyValue);
}

// The value set for _kCFURLPromisePhysicalURLKey, whatever its type; NULL without one and for a URL that is not a file URL
// (observed on macOS 26.7.3). The caller releases it. Test: tests/url-promise-physical-url.c
CFURLRef _CFURLPromiseCopyPhysicalURL(CFURLRef url)
{
    CFTypeRef value = NULL;
    CFURLCopyResourcePropertyForKey(url, _kCFURLPromisePhysicalURLKey, &value, NULL);
    return (CFURLRef)value;
}

// There is no sandbox to grant access in; same answer as -[NSURL startAccessingSecurityScopedResource].
Boolean CFURLStartAccessingSecurityScopedResource(CFURLRef url)
{
    return true;
}

void CFURLStopAccessingSecurityScopedResource(CFURLRef url)
{
}

// The values that are written to the item, which cannot do without one
static Boolean CFURLPropertyNeedsValue(CFStringRef key)
{
    return CFEqual(key, kCFURLNameKey) || CFEqual(key, kCFURLIsHiddenKey) || CFEqual(key, kCFURLHasHiddenExtensionKey)
        || CFEqual(key, kCFURLIsSystemImmutableKey) || CFEqual(key, kCFURLIsUserImmutableKey)
        || CFEqual(key, kCFURLFileSecurityKey);
}

static CFTypeRef CFURLSetPropertyForKey(CFURLRef url, CFStringRef key, CFTypeRef value, CFErrorRef *error) {
    CFTypeRef acceptedValue = NULL;
    if (key == NULL || value == NULL)
    {
        return NULL;
    }
    // Verify that these only set meta-data and not twiddle real file system items
    if (CFEqual(key, kCFURLNameKey) && CFGetTypeID(value) == CFStringGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLLocalizedNameKey) && CFGetTypeID(value) == CFStringGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLPathKey) && CFGetTypeID(value) == CFStringGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLIsRegularFileKey) && CFGetTypeID(value) == CFBooleanGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLIsDirectoryKey) && CFGetTypeID(value) == CFBooleanGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLIsSymbolicLinkKey) && CFGetTypeID(value) == CFBooleanGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLIsVolumeKey) && CFGetTypeID(value) == CFBooleanGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLIsPackageKey) && CFGetTypeID(value) == CFBooleanGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if ((CFEqual(key, kCFURLIsSystemImmutableKey) || CFEqual(key, kCFURLIsUserImmutableKey))
        && (CFGetTypeID(value) == CFBooleanGetTypeID() || CFGetTypeID(value) == CFNumberGetTypeID()))
    {
        acceptedValue = CFURLSetImmutable(url, CFEqual(key, kCFURLIsSystemImmutableKey), value, error);
    }
    else if (CFEqual(key, kCFURLIsHiddenKey) && CFGetTypeID(value) == CFBooleanGetTypeID())
    {
        if (CFURLSetHidden(url, CFBooleanGetValue(value)))
        {
            acceptedValue = CFRetain(value);
        }
        else
        {
            posixError(error);
        }
    }
    else if (CFEqual(key, kCFURLHasHiddenExtensionKey) && CFGetTypeID(value) == CFBooleanGetTypeID())
    {
        if (CFURLSetExtensionIsHidden(url, CFBooleanGetValue(value)))
        {
            acceptedValue = CFRetain(value);
        }
        else
        {
            posixError(error);
        }
    }
    else if (CFEqual(key, kCFURLCreationDateKey) && CFGetTypeID(value) == CFDateGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLContentAccessDateKey) && CFGetTypeID(value) == CFDateGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLContentModificationDateKey) && CFGetTypeID(value) == CFDateGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLAttributeModificationDateKey) && CFGetTypeID(value) == CFDateGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLLinkCountKey) && CFGetTypeID(value) == CFNumberGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLParentDirectoryURLKey) && CFGetTypeID(value) == CFURLGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLVolumeURLKey) && CFGetTypeID(value) == CFURLGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLTypeIdentifierKey) && CFGetTypeID(value) == CFStringGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLLocalizedTypeDescriptionKey) && CFGetTypeID(value) == CFStringGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLLabelNumberKey) && CFGetTypeID(value) == CFNumberGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLLabelColorKey))
    {
        // not supported, and what is a CFColorRef anyhow? do they mean CGColorRef?
    }
    else if (CFEqual(key, kCFURLLocalizedLabelKey) && CFGetTypeID(value) == CFStringGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLEffectiveIconKey))
    {
        // not supported, go away!
    }
    else if (CFEqual(key, kCFURLCustomIconKey))
    {
        // same as prev
    }
    else if (CFEqual(key, kCFURLFileResourceIdentifierKey))
    {
        // NO
    }
    else if (CFEqual(key, kCFURLVolumeIdentifierKey))
    {
        // not supported
    }
    else if (CFEqual(key, kCFURLPreferredIOBlockSizeKey) && CFGetTypeID(value) == CFNumberGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLIsReadableKey) && CFGetTypeID(value) == CFBooleanGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLIsWritableKey) && CFGetTypeID(value) == CFBooleanGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLIsExecutableKey) && CFGetTypeID(value) == CFBooleanGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLFileSecurityKey) && [(id)value isKindOfClass:objc_getClass("NSFileSecurity")])
    {
        // Apply the owner, group and permission bits that are set; ACLs and UUIDs are ignored.
        // chown() clears the set-user-ID and set-group-ID bits, so the mode is applied after it.
        UInt8 path[PATH_MAX] = { 0 };
        CFFileSecurityRef security = (CFFileSecurityRef)value;
        uid_t owner; gid_t group; mode_t mode;
        Boolean hasOwner = CFFileSecurityGetOwner(security, &owner);
        Boolean hasGroup = CFFileSecurityGetGroup(security, &group);
        Boolean ok = CFURLGetFileSystemRepresentation(url, true, path, PATH_MAX);
        if (ok && (hasOwner || hasGroup) && chown((const char *)path, hasOwner ? owner : (uid_t)-1, hasGroup ? group : (gid_t)-1) != 0)
            ok = false;
        if (ok && CFFileSecurityGetMode(security, &mode) && chmod((const char *)path, mode) != 0)
            ok = false;
        if (ok)
            acceptedValue = CFRetain(value);
        else
            posixError(error);
    }
    else if (CFEqual(key, kCFURLIsExcludedFromBackupKey) && CFGetTypeID(value) == CFBooleanGetTypeID())
    {
        acceptedValue = CFRetain(value);
    }
    else if (CFEqual(key, kCFURLFileResourceTypeKey))
    {
        // not supported
    }

    return acceptedValue;
}

Boolean CFURLSetResourcePropertyForKey(CFURLRef url, CFStringRef key, CFTypeRef propertyValue, CFErrorRef *error)
{
    CFMutableDictionaryRef resourceInfo = CFURLResourceInfo(url);
    if (resourceInfo == NULL)
    {
        return false;
    }

    // No value takes the one that was set away, and is no error (macOS 10.14.4 and 26.7.3)
    if (propertyValue == NULL && key != NULL && !CFURLPropertyNeedsValue(key))
    {
        pthread_mutex_lock(&resInfoLock);
        CFDictionaryRemoveValue(resourceInfo, key);
        CFRelease(resourceInfo);
        pthread_mutex_unlock(&resInfoLock);
        return true;
    }

    CFTypeRef value = CFURLSetPropertyForKey(url, key, propertyValue, error);

    if (value != NULL)
    {
        CFURLResourceInfoUpdateRelease(resourceInfo, key, value);
        CFRelease(value);
        return true;
    }
    else
    {
        CFURLResourceInfoRelease(resourceInfo);
        return false;
    }
}

struct URLPropertyContext {
    CFURLRef url;
    CFErrorRef *error;
    CFMutableDictionaryRef resourceInfo;
    Boolean *success;
};

static void applyProperties(const void *key, const void *value, void *context)
{
    struct URLPropertyContext *ctx = (struct URLPropertyContext *)context;
    if (!*ctx->success)
    {
        return;
    }

    CFTypeRef acceptedValue = CFURLSetPropertyForKey(ctx->url, key, value, ctx->error);
    if (acceptedValue != NULL)
    {
        CFURLResourceInfoUpdate(ctx->resourceInfo, key, acceptedValue);
        CFRelease(acceptedValue);
    }
    else
    {
        *ctx->success = false;
    }
}

Boolean CFURLSetResourcePropertiesForKeys(CFURLRef url, CFDictionaryRef keyedPropertyValues, CFErrorRef *error)
{
    Boolean success = true;
    CFMutableDictionaryRef resourceInfo = CFURLResourceInfo(url);
    if (resourceInfo == NULL)
    {
        return false;
    }
    struct URLPropertyContext ctx = {
        url,
        error,
        resourceInfo,
        &success
    };

    CFDictionaryApplyFunction(keyedPropertyValues, &applyProperties, &ctx);
    CFURLResourceInfoRelease(resourceInfo);

    return success;
}

// Bookmark data is opaque to callers and is not compatible with macOS bookmark data (it cannot be
// exchanged with a Mac). It is the four bytes "DLBK" and a binary property list of: the item's POSIX path,
// its path relative to the URL the bookmark was made relative to (when it lies below it), its inode
// number, and the resource values asked for. A URL that is not a file URL is kept as its string.
// Data that is a bare absolute path, what earlier versions made, still resolves.
static const UInt8 CFURLBookmarkMagic[4] = { 'D', 'L', 'B', 'K' };
static const CFStringRef CFURLBookmarkPathKey = CFSTR("path");
static const CFStringRef CFURLBookmarkRelativePathKey = CFSTR("relativePath");
static const CFStringRef CFURLBookmarkInodeKey = CFSTR("inode");
static const CFStringRef CFURLBookmarkURLKey = CFSTR("url");
// set when the bookmark was made from a file reference URL, which resolving then gives back
static const CFStringRef CFURLBookmarkReferenceKey = CFSTR("fileReference");
static const CFStringRef CFURLBookmarkResourceValuesKey = CFSTR("resourceValues");
// Present when the data was made with kCFURLBookmarkCreationSuitableForBookmarkFile.
static const CFStringRef CFURLBookmarkForFileKey = CFSTR("suitableForFile");
// A CFURL resource value is kept as a dictionary with its string under this key.
static const CFStringRef CFURLBookmarkURLValueKey = CFSTR("DLURL");

// Present in data converted from an alias record.
static const CFStringRef CFURLBookmarkFromAliasKey = CFSTR("fromAlias");

static void CFURLBookmarkSetSInt64(CFMutableDictionaryRef record, CFStringRef key, SInt64 number)
{
    CFNumberRef value = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt64Type, &number);
    CFDictionarySetValue(record, key, value);
    CFRelease(value);
}

// The path of the item below the path of the URL the bookmark is made relative to (that path is taken as a
// directory), or NULL.
// GUESS: the documentation says relativeToURL is usually the document that owns the bookmark, which the
// item need not lie below; it does not say how the data is made relative. Only the case of an item below
// the URL is handled.
static CFStringRef CFURLBookmarkCopyRelativePath(CFURLRef relativeToURL, const UInt8 *path)
{
    UInt8 base[PATH_MAX] = { 0 };

    if (relativeToURL == NULL || !CFURLGetFileSystemRepresentation(relativeToURL, true, base, PATH_MAX))
    {
        return NULL;
    }

    size_t length = strlen((const char *)base);
    while (length > 0 && base[length - 1] == '/')
    {
        length--;
    }
    if (strncmp((const char *)path, (const char *)base, length) != 0 || path[length] != '/' || path[length + 1] == 0)
    {
        return NULL;
    }
    return CFStringCreateWithFileSystemRepresentation(kCFAllocatorDefault, (const char *)path + length + 1);
}

// Only values a property list holds are kept, and a CFURL as a dictionary; any other kind is left out.
static CFTypeRef CFURLBookmarkCopyStorableValue(CFTypeRef value)
{
    CFTypeID type = CFGetTypeID(value);

    if (type == CFStringGetTypeID() || type == CFDataGetTypeID() || type == CFDateGetTypeID() ||
        type == CFNumberGetTypeID() || type == CFBooleanGetTypeID())
    {
        return CFRetain(value);
    }
    if (type == CFURLGetTypeID())
    {
        CFURLRef absolute = CFURLCopyAbsoluteURL((CFURLRef)value);
        CFTypeRef string = CFURLGetString(absolute);
        CFDictionaryRef wrapped = CFDictionaryCreate(kCFAllocatorDefault, (const void **)&CFURLBookmarkURLValueKey, &string, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFRelease(absolute);
        return wrapped;
    }
    return NULL;
}

static CFTypeRef CFURLBookmarkCopyStoredValue(CFTypeRef value)
{
    if (CFGetTypeID(value) == CFDictionaryGetTypeID())
    {
        CFStringRef string = CFDictionaryGetValue((CFDictionaryRef)value, CFURLBookmarkURLValueKey);
        if (string != NULL && CFGetTypeID(string) == CFStringGetTypeID())
        {
            return CFURLCreateWithString(kCFAllocatorDefault, string, NULL);
        }
    }
    return CFRetain(value);
}

static void CFURLBookmarkCorruptError(CFErrorRef *error)
{
    if (error != NULL)
    {
        // GUESS: the documentation lists no error codes; 259 is NSFileReadCorruptFileError.
        *error = CFErrorCreate(kCFAllocatorDefault, kCFErrorDomainCocoa, 259, NULL);
    }
}

// The record's value for the key if it has the given type: bookmark data from outside is not trusted.
static CFTypeRef CFURLBookmarkGetValue(CFDictionaryRef record, CFStringRef key, CFTypeID type)
{
    CFTypeRef value = CFDictionaryGetValue(record, key);
    return (value != NULL && CFGetTypeID(value) == type) ? value : NULL;
}

// The record the data holds, or NULL (with an error) when it is not bookmark data.
static CFDictionaryRef CFURLBookmarkCopyRecord(CFDataRef bookmark, CFErrorRef *error)
{
    CFIndex length = CFDataGetLength(bookmark);
    const UInt8 *bytes = CFDataGetBytePtr(bookmark);
    CFDictionaryRef record = NULL;

    if (length > 0 && bytes[0] == '/')
    {
        CFStringRef path = CFStringCreateWithBytes(kCFAllocatorDefault, bytes, length, kCFStringEncodingUTF8, false);
        if (path != NULL)
        {
            record = CFDictionaryCreate(kCFAllocatorDefault, (const void **)&CFURLBookmarkPathKey, (const void **)&path, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
            CFRelease(path);
        }
    }
    else if (length > (CFIndex)sizeof(CFURLBookmarkMagic) && memcmp(bytes, CFURLBookmarkMagic, sizeof(CFURLBookmarkMagic)) == 0)
    {
        CFDataRef list = CFDataCreateWithBytesNoCopy(kCFAllocatorDefault, bytes + sizeof(CFURLBookmarkMagic), length - sizeof(CFURLBookmarkMagic), kCFAllocatorNull);
        CFPropertyListRef parsed = CFPropertyListCreateWithData(kCFAllocatorDefault, list, kCFPropertyListImmutable, NULL, NULL);
        CFRelease(list);
        if (parsed != NULL && CFGetTypeID(parsed) == CFDictionaryGetTypeID())
        {
            if (CFURLBookmarkGetValue(parsed, CFURLBookmarkPathKey, CFStringGetTypeID()) != NULL ||
                CFURLBookmarkGetValue(parsed, CFURLBookmarkURLKey, CFStringGetTypeID()) != NULL)
            {
                record = parsed;
                parsed = NULL;
            }
        }
        if (parsed != NULL)
        {
            CFRelease(parsed);
        }
    }

    if (record == NULL)
    {
        CFURLBookmarkCorruptError(error);
    }
    return record;
}

// Resolves to the URL of the item the record names: the path relative to relativeToURL and the absolute
// path are candidates, and the first one that has the recorded inode wins (else the first that exists).
// This system has no lookup of a file by its ID, so an item that moved is not found.
// The data is stale when the item found does not have the recorded inode. That is only a heuristic: the
// inode of a file saved by writing a new file and renaming it over the old one changes, and a file system
// may reuse the inode of a deleted file, so replacement is not always seen. The device number is not
// compared: it is not stable for every file system (a union or overlay file system hands out its own).
// GUESS: the documentation does not say when bookmark data is stale beyond "needs to be recreated".
// QUIRK: the data is also stale when the item is found at another path than the recorded one (for example a
// relative bookmark resolved against a moved directory), and a missing item is NSCocoaErrorDomain 4
// (NSFileNoSuchFileError), not 260. Not documented. Evidence: black-box observation on macOS 26.7.3 (x86_64),
// tier 2. Test: tests/nsurl-bookmark-data.m, "moved directory" and "A missing item".
CFURLRef CFURLCreateByResolvingBookmarkData(CFAllocatorRef allocator, CFDataRef bookmark, CFURLBookmarkResolutionOptions options, CFURLRef relativeToURL, CFArrayRef resourcePropertiesToInclude, Boolean* isStale, CFErrorRef* error)
{
    if (isStale != NULL)
        *isStale = false;
    if (error != NULL)
        *error = NULL;
    if (bookmark == NULL)
        return NULL;

    CFDictionaryRef record = CFURLBookmarkCopyRecord(bookmark, error);
    if (record == NULL)
        return NULL;

    // QUIRK: data converted from an alias record is always stale, whether it resolves or not. Not documented.
    // Evidence: black-box observation on macOS 10.14.4 (x86_64), tier 2.
    // Test: tests/cfurl-bookmark-alias-record.m.
    Boolean fromAlias = CFDictionaryGetValue(record, CFURLBookmarkFromAliasKey) == kCFBooleanTrue;
    if (fromAlias && isStale != NULL)
        *isStale = true;

    CFURLRef result = NULL;
    CFStringRef urlString = CFURLBookmarkGetValue(record, CFURLBookmarkURLKey, CFStringGetTypeID());
    if (urlString != NULL)
    {
        result = CFURLCreateWithString(allocator, urlString, NULL);
        CFRelease(record);
        return result;
    }

    char candidates[2][PATH_MAX];
    int count = 0;
    CFStringRef relativePath = CFURLBookmarkGetValue(record, CFURLBookmarkRelativePathKey, CFStringGetTypeID());
    UInt8 base[PATH_MAX] = { 0 };
    if (relativePath != NULL && relativeToURL != NULL && CFURLGetFileSystemRepresentation(relativeToURL, true, base, PATH_MAX))
    {
        char relative[PATH_MAX];
        if (CFStringGetFileSystemRepresentation(relativePath, relative, sizeof(relative)) &&
            snprintf(candidates[count], PATH_MAX, "%s/%s", (const char *)base, relative) < PATH_MAX)
        {
            count++;
        }
    }
    CFStringRef path = CFURLBookmarkGetValue(record, CFURLBookmarkPathKey, CFStringGetTypeID());
    if (path != NULL && CFStringGetFileSystemRepresentation(path, candidates[count], PATH_MAX))
    {
        count++;
    }

    CFNumberRef inode = CFURLBookmarkGetValue(record, CFURLBookmarkInodeKey, CFNumberGetTypeID());
    SInt64 recordedInode = 0;
    Boolean knowsInode = inode != NULL && CFNumberGetValue(inode, kCFNumberSInt64Type, &recordedInode);
    int failure = ENOENT;
    int chosen = -1;
    Boolean matched = false;
    struct stat chosenInfo;
    for (int i = 0; i < count; i++)
    {
        struct stat info;
        if (lstat(candidates[i], &info) == -1)
        {
            failure = errno;
            continue;
        }

        Boolean identity = knowsInode && recordedInode == (SInt64)info.st_ino;
        if (chosen < 0 || (identity && !matched))
        {
            chosen = i;
            chosenInfo = info;
            matched = identity;
        }
        if (identity)
        {
            break;
        }
    }
    if (chosen >= 0)
    {
        if (isStale != NULL)
        {
            char recorded[PATH_MAX];
            Boolean samePath = path != NULL && CFStringGetFileSystemRepresentation(path, recorded, sizeof(recorded)) && strcmp(recorded, candidates[chosen]) == 0;
            *isStale = fromAlias || (knowsInode && !matched) || !samePath;
        }
        result = CFURLCreateFromFileSystemRepresentation(allocator, (const UInt8 *)candidates[chosen], strlen(candidates[chosen]), S_ISDIR(chosenInfo.st_mode));
        if (result != NULL && CFDictionaryGetValue(record, CFURLBookmarkReferenceKey) == kCFBooleanTrue)
        {
            CFURLRef reference = CFURLCreateFileReferenceURL(allocator, result, NULL);
            if (reference != NULL)
            {
                CFRelease(result);
                result = reference;
            }
        }
    }
    if (result == NULL)
    {
        if (failure == ENOENT || failure == ENOTDIR)
        {
            if (error != NULL)
            {
                CFErrorRef underlying = CFErrorCreate(kCFAllocatorDefault, kCFErrorDomainPOSIX, failure, NULL);
                const CFStringRef keys[1] = { kCFErrorUnderlyingErrorKey };
                CFTypeRef values[1] = { underlying };
                *error = CFErrorCreateWithUserInfoKeysAndValues(kCFAllocatorDefault, kCFErrorDomainCocoa, 4 /* NSFileNoSuchFileError */, (const void *const *)keys, (const void *const *)values, 1);
                CFRelease(underlying);
            }
        }
        else
        {
            cocoaReadError(error, failure);
        }
    }
    CFRelease(record);
    return result;
}

// The path an alias record names, or NULL when it cannot be read. The records Darling makes are those of
// FSNewAlias in CarbonCore (Aliases.cpp): the 6 byte header of user type and size, a version (1), two flag
// bytes, two 8 byte dates, the lengths of the name, the volume name and the path, then those three strings.
// The layout of macOS alias records is not known here, so their path is not found.
static CFStringRef CFURLBookmarkCopyAliasPath(CFDataRef alias)
{
    const size_t kVersionOffset = 6, kLengthsOffset = 26, kStringsOffset = 32;
    const UInt8 *bytes = CFDataGetBytePtr(alias);
    size_t length = (size_t)CFDataGetLength(alias);
    uint16_t version, lengths[3];

    if (length < kStringsOffset)
        return NULL;
    memcpy(&version, bytes + kVersionOffset, sizeof(version));
    memcpy(lengths, bytes + kLengthsOffset, sizeof(lengths));
    size_t pathOffset = kStringsOffset + lengths[0] + lengths[1];
    if (version != 1 || lengths[2] == 0 || pathOffset + lengths[2] > length || bytes[pathOffset] != '/')
        return NULL;
    return CFStringCreateWithBytes(kCFAllocatorDefault, bytes + pathOffset, lengths[2], kCFStringEncodingUTF8, false);
}

// QUIRK: bookmark data is made for any input, also for an alias record whose item is gone or for data that
// is no alias record; resolving it then fails. Not documented. Evidence: black-box observation on macOS
// 10.14.4 (x86_64), tier 2. Test: tests/cfurl-bookmark-alias-record.m.
CFDataRef CFURLCreateBookmarkDataFromAliasRecord(CFAllocatorRef allocator, CFDataRef aliasRecordDataRef)
{
    if (aliasRecordDataRef == NULL)
        return NULL;

    CFMutableDictionaryRef record = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFStringRef path = CFURLBookmarkCopyAliasPath(aliasRecordDataRef);
    CFDictionarySetValue(record, CFURLBookmarkPathKey, path != NULL ? path : CFSTR(""));
    CFDictionarySetValue(record, CFURLBookmarkFromAliasKey, kCFBooleanTrue);
    if (path != NULL)
        CFRelease(path);

    CFDataRef list = CFPropertyListCreateData(kCFAllocatorDefault, record, kCFPropertyListBinaryFormat_v1_0, 0, NULL);
    CFRelease(record);
    if (list == NULL)
        return NULL;
    CFMutableDataRef data = CFDataCreateMutable(allocator, 0);
    CFDataAppendBytes(data, CFURLBookmarkMagic, sizeof(CFURLBookmarkMagic));
    CFDataAppendBytes(data, CFDataGetBytePtr(list), CFDataGetLength(list));
    CFRelease(list);
    return data;
}

// A bookmark of an item that does not exist is not made, and neither is one of an item whose path is not
// valid UTF-8 (the path is kept as a string).
// GUESS: the documentation only says that failure returns nil; the errors reported here are 260
// (NSFileReadNoSuchFileError) for a missing item and 256 (NSFileReadUnknownError) for the other cases.
CFDataRef CFURLCreateBookmarkData(CFAllocatorRef allocator, CFURLRef url, CFURLBookmarkCreationOptions options, CFArrayRef resourcePropertiesToInclude, CFURLRef relativeToURL, CFErrorRef *error)
{
    if (error != NULL)
        *error = NULL;
    if (url == NULL)
        return NULL;

    CFMutableDictionaryRef record = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFStringRef scheme = CFURLCopyScheme(url);
    Boolean isFile = scheme != NULL && CFStringCompare(scheme, CFSTR("file"), kCFCompareCaseInsensitive) == kCFCompareEqualTo;
    if (scheme != NULL)
        CFRelease(scheme);

    if (!isFile)
    {
        // A URL that is not a file URL is kept alone: the options and keys do not apply.
        CFURLRef absolute = CFURLCopyAbsoluteURL(url);
        CFDictionarySetValue(record, CFURLBookmarkURLKey, CFURLGetString(absolute));
        CFRelease(absolute);
    }
    else
    {
        UInt8 path[PATH_MAX] = { 0 };
        struct stat info;
        int failure = EINVAL;
        Boolean found = false;
        if (CFURLGetFileSystemRepresentation(url, true, path, PATH_MAX))
        {
            found = lstat((const char *)path, &info) != -1;
            if (!found)
            {
                failure = errno;
            }
        }
        else if (CFURLIsFileReferenceURL(url))
        {
            failure = ENOENT;
        }
        if (found)
        {
            // NULL when the path is not valid UTF-8.
            CFStringRef pathString = CFStringCreateWithFileSystemRepresentation(kCFAllocatorDefault, (const char *)path);
            if (pathString == NULL)
            {
                failure = EILSEQ;
            }
            else
            {
                CFDictionarySetValue(record, CFURLBookmarkPathKey, pathString);
                CFRelease(pathString);
            }
            CFURLBookmarkSetSInt64(record, CFURLBookmarkInodeKey, (SInt64)info.st_ino);
            if (CFURLIsFileReferenceURL(url))
                CFDictionarySetValue(record, CFURLBookmarkReferenceKey, kCFBooleanTrue);
            if ((options & kCFURLBookmarkCreationSuitableForBookmarkFile) != 0)
                CFDictionarySetValue(record, CFURLBookmarkForFileKey, S_ISDIR(info.st_mode) ? CFSTR("folder") : CFSTR("file"));

            CFStringRef relativePath = CFURLBookmarkCopyRelativePath(relativeToURL, path);
            if (relativePath != NULL)
            {
                CFDictionarySetValue(record, CFURLBookmarkRelativePathKey, relativePath);
                CFRelease(relativePath);
            }

            // QUIRK: the name and the directory flag are stored whether or not they were asked for. Not documented.
            // Evidence: black-box observation on macOS 26.7.3 (x86_64), tier 2: resourceValuesForKeys:fromBookmarkData:
            // returns them for data made with no keys. Test: tests/nsurl-bookmark-data.m, "default values".
            {
                CFIndex requested = resourcePropertiesToInclude != NULL ? CFArrayGetCount(resourcePropertiesToInclude) : 0;
                CFIndex keyCount = requested + 2;
                CFMutableDictionaryRef values = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
                for (CFIndex i = 0; i < keyCount; i++)
                {
                    CFStringRef key = i < requested ? CFArrayGetValueAtIndex(resourcePropertiesToInclude, i)
                        : (i == requested ? kCFURLNameKey : kCFURLIsDirectoryKey);
                    CFTypeRef value = NULL;
                    if (CFURLCopyResourcePropertyForKey(url, key, &value, NULL) && value != NULL)
                    {
                        CFTypeRef storable = CFURLBookmarkCopyStorableValue(value);
                        if (storable != NULL)
                        {
                            CFDictionarySetValue(values, key, storable);
                            CFRelease(storable);
                        }
                    }
                    if (value != NULL)
                    {
                        CFRelease(value);
                    }
                }
                CFDictionarySetValue(record, CFURLBookmarkResourceValuesKey, values);
                CFRelease(values);
            }
        }
        if (CFDictionaryGetValue(record, CFURLBookmarkPathKey) == NULL)
        {
            cocoaReadError(error, failure);
            CFRelease(record);
            return NULL;
        }
    }

    CFDataRef list = CFPropertyListCreateData(kCFAllocatorDefault, record, kCFPropertyListBinaryFormat_v1_0, 0, error);
    CFRelease(record);
    if (list == NULL)
    {
        return NULL;
    }
    CFMutableDataRef data = CFDataCreateMutable(allocator, 0);
    CFDataAppendBytes(data, CFURLBookmarkMagic, sizeof(CFURLBookmarkMagic));
    CFDataAppendBytes(data, CFDataGetBytePtr(list), CFDataGetLength(list));
    CFRelease(list);
    return data;
}

// An error of the Cocoa domain for a bookmark file; posixCode, when not 0, goes underneath.
static void CFURLBookmarkFileError(CFErrorRef *error, CFIndex code, int posixCode)
{
    if (error == NULL)
        return;
    if (posixCode == 0)
    {
        *error = CFErrorCreate(kCFAllocatorDefault, kCFErrorDomainCocoa, code, NULL);
        return;
    }
    CFErrorRef underlying = CFErrorCreate(kCFAllocatorDefault, kCFErrorDomainPOSIX, posixCode, NULL);
    const CFStringRef keys[1] = { kCFErrorUnderlyingErrorKey };
    CFTypeRef values[1] = { underlying };
    *error = CFErrorCreateWithUserInfoKeysAndValues(kCFAllocatorDefault, kCFErrorDomainCocoa, code, (const void *const *)keys, (const void *const *)values, 1);
    CFRelease(underlying);
}

static void CFURLBookmarkFileWriteError(CFErrorRef *error, int posixCode)
{
    CFIndex code = 512; // NSFileWriteUnknownError
    if (posixCode == ENOENT)
        code = 4; // NSFileNoSuchFileError
    else if (posixCode == EACCES || posixCode == EPERM)
        code = 513; // NSFileWriteNoPermissionError
    else if (posixCode == ENOSPC || posixCode == EDQUOT)
        code = 640; // NSFileWriteOutOfSpaceError
    else if (posixCode == EROFS)
        code = 642; // NSFileWriteVolumeReadOnlyError
    CFURLBookmarkFileError(error, code, posixCode);
}

// A bookmark file (an alias file) is a file holding bookmark data, with the Finder's alias flag set and the
// type 'alis' ('fdrp' for a folder) and the creator 'MACS'. The file is not exchangeable with a Mac, like
// the data in it.
// QUIRK: an existing file is replaced, and data made without kCFURLBookmarkCreationSuitableForBookmarkFile
// is refused with NSCocoaErrorDomain 512. Not documented. Evidence: black-box observation on macOS 26.7.3
// (x86_64), tier 2, as are the type and creator. Test: tests/bookmark-files.m.
Boolean CFURLWriteBookmarkDataToFile(CFDataRef bookmarkRef, CFURLRef fileURL, CFURLBookmarkFileCreationOptions options, CFErrorRef *errorRef)
{
    if (errorRef != NULL)
        *errorRef = NULL;

    CFDictionaryRef record = bookmarkRef != NULL ? CFURLBookmarkCopyRecord(bookmarkRef, NULL) : NULL;
    CFStringRef target = record != NULL ? CFURLBookmarkGetValue(record, CFURLBookmarkForFileKey, CFStringGetTypeID()) : NULL;
    Boolean folder = target != NULL && CFStringCompare(target, CFSTR("folder"), 0) == kCFCompareEqualTo;
    Boolean suitable = target != NULL;
    if (record != NULL)
        CFRelease(record);

    char path[PATH_MAX];
    CFStringRef scheme = fileURL != NULL ? CFURLCopyScheme(fileURL) : NULL;
    Boolean isFile = scheme != NULL && CFStringCompare(scheme, CFSTR("file"), kCFCompareCaseInsensitive) == kCFCompareEqualTo;
    if (scheme != NULL)
        CFRelease(scheme);
    if (!suitable || !isFile || !CFURLGetFileSystemRepresentation(fileURL, true, (UInt8 *)path, sizeof(path)))
    {
        CFURLBookmarkFileError(errorRef, 512, 0);
        return false;
    }

    // Written beside the destination and moved over it, so a failure leaves what was there.
    char temporary[PATH_MAX];
    const char *slash = strrchr(path, '/');
    int directoryLength = slash != NULL ? (int)(slash - path) + 1 : 0;
    int fd = -1;
    for (int attempt = 0; fd < 0 && attempt < 100; attempt++)
    {
        if (snprintf(temporary, sizeof(temporary), "%.*s.bookmark-%08x", directoryLength, path, arc4random()) >= (int)sizeof(temporary))
        {
            CFURLBookmarkFileWriteError(errorRef, ENAMETOOLONG);
            return false;
        }
        fd = open(temporary, O_WRONLY | O_CREAT | O_EXCL, 0666);
        if (fd < 0 && errno != EEXIST)
            break;
    }
    if (fd < 0)
    {
        CFURLBookmarkFileWriteError(errorRef, errno);
        return false;
    }

    UInt8 finderInfo[kFinderInfoSize] = { 0 };
    memcpy(finderInfo, folder ? "fdrpMACS" : "alisMACS", 8);
    finderInfo[kFinderFlagsOffset] = kFinderIsAlias >> 8;

    const UInt8 *bytes = CFDataGetBytePtr(bookmarkRef);
    CFIndex remaining = CFDataGetLength(bookmarkRef);
    int failure = 0;
    while (remaining > 0 && failure == 0)
    {
        ssize_t written = write(fd, bytes, remaining);
        if (written >= 0)
        {
            bytes += written;
            remaining -= written;
        }
        else if (errno != EINTR)
        {
            failure = errno;
        }
    }
    if (failure == 0 && fsetxattr(fd, XATTR_FINDERINFO_NAME, finderInfo, kFinderInfoSize, 0, 0) != 0)
        failure = errno;
    if (close(fd) != 0 && failure == 0)
        failure = errno;
    if (failure == 0 && rename(temporary, path) != 0)
        failure = errno;
    if (failure != 0)
    {
        unlink(temporary);
        CFURLBookmarkFileWriteError(errorRef, failure);
        return false;
    }
    return true;
}

// The data of a bookmark file. An item that is not one is NSCocoaErrorDomain 256, a missing one 260, as
// observed on macOS 26.7.3.
CFDataRef CFURLCreateBookmarkDataFromFile(CFAllocatorRef allocator, CFURLRef fileURL, CFErrorRef *errorRef)
{
    if (errorRef != NULL)
        *errorRef = NULL;

    char path[PATH_MAX];
    struct stat info;
    if (fileURL == NULL || !CFURLGetFileSystemRepresentation(fileURL, true, (UInt8 *)path, sizeof(path)))
    {
        CFURLBookmarkFileError(errorRef, 256, 0);
        return NULL;
    }
    // Not opened before it is known to be a file: opening a FIFO or a device would block or act on it.
    if (stat(path, &info) != 0)
    {
        cocoaReadError(errorRef, errno);
        return NULL;
    }
    // Bookmark data is small; anything large is not a bookmark file.
    if (!S_ISREG(info.st_mode) || info.st_size <= (off_t)sizeof(CFURLBookmarkMagic) || info.st_size > 16 * 1024 * 1024)
    {
        CFURLBookmarkFileError(errorRef, 256, 0);
        return NULL;
    }

    int fd = open(path, O_RDONLY | O_NONBLOCK);
    if (fd < 0)
    {
        cocoaReadError(errorRef, errno);
        return NULL;
    }
    CFMutableDataRef data = CFDataCreateMutable(allocator, 0);
    UInt8 buffer[4096];
    ssize_t length;
    while ((length = read(fd, buffer, sizeof(buffer))) > 0 || (length < 0 && errno == EINTR))
    {
        if (length > 0)
            CFDataAppendBytes(data, buffer, length);
        if (CFDataGetLength(data) > 16 * 1024 * 1024)
            break;
    }
    close(fd);

    CFDictionaryRef record = NULL;
    if (length == 0 && CFDataGetLength(data) > (CFIndex)sizeof(CFURLBookmarkMagic) && memcmp(CFDataGetBytePtr(data), CFURLBookmarkMagic, sizeof(CFURLBookmarkMagic)) == 0)
        record = CFURLBookmarkCopyRecord(data, NULL);
    if (record == NULL)
    {
        CFRelease(data);
        CFURLBookmarkFileError(errorRef, 256, 0);
        return NULL;
    }
    CFRelease(record);
    return data;
}

// The resource values stored in the data, without resolving it.
static CFDictionaryRef CFURLBookmarkCopyResourceValues(CFDataRef bookmark)
{
    if (bookmark == NULL)
    {
        return NULL;
    }
    CFDictionaryRef record = CFURLBookmarkCopyRecord(bookmark, NULL);
    CFDictionaryRef values = record != NULL ? CFURLBookmarkGetValue(record, CFURLBookmarkResourceValuesKey, CFDictionaryGetTypeID()) : NULL;
    if (values != NULL)
    {
        CFRetain(values);
    }
    if (record != NULL)
    {
        CFRelease(record);
    }
    return values;
}

CFTypeRef CFURLCreateResourcePropertyForKeyFromBookmarkData(CFAllocatorRef allocator, CFStringRef resourcePropertyToReturn, CFDataRef bookmark)
{
    if (resourcePropertyToReturn == NULL)
    {
        return NULL;
    }
    CFTypeRef result = NULL;
    CFDictionaryRef values = CFURLBookmarkCopyResourceValues(bookmark);
    CFTypeRef stored = values != NULL ? CFDictionaryGetValue(values, resourcePropertyToReturn) : NULL;

    if (stored != NULL)
    {
        result = CFURLBookmarkCopyStoredValue(stored);
    }
    if (values != NULL)
    {
        CFRelease(values);
    }
    return result;
}

CFDictionaryRef CFURLCreateResourcePropertiesForKeysFromBookmarkData(CFAllocatorRef allocator, CFArrayRef resourcePropertiesToReturn, CFDataRef bookmark)
{
    if (bookmark == NULL)
    {
        return NULL;
    }
    CFDictionaryRef record = CFURLBookmarkCopyRecord(bookmark, NULL);
    if (record == NULL)
    {
        return NULL;
    }

    CFDictionaryRef values = CFURLBookmarkGetValue(record, CFURLBookmarkResourceValuesKey, CFDictionaryGetTypeID());
    CFMutableDictionaryRef result = CFDictionaryCreateMutable(allocator, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFIndex count = resourcePropertiesToReturn != NULL ? CFArrayGetCount(resourcePropertiesToReturn) : 0;
    for (CFIndex i = 0; values != NULL && i < count; i++)
    {
        CFStringRef key = CFArrayGetValueAtIndex(resourcePropertiesToReturn, i);
        CFTypeRef stored = CFDictionaryGetValue(values, key);
        if (stored != NULL)
        {
            CFTypeRef value = CFURLBookmarkCopyStoredValue(stored);
            if (value != NULL)
            {
                CFDictionarySetValue(result, key, value);
                CFRelease(value);
            }
        }
    }
    CFRelease(record);
    return result;
}

Boolean CFURLResourceIsReachable(CFURLRef url, CFErrorRef *error)
{
    if (error != NULL)
        *error = NULL;
    if (url == NULL)
        return false;
    CFStringRef path = CFURLCopyFileSystemPath(url, kCFURLPOSIXPathStyle);
    if (path == NULL)
    {
        if (CFURLIsFileReferenceURL(url))
            unresolvedReferenceError(url, 4 /* NSFileNoSuchFileError */, error);
        return false;
    }
    char cpath[PATH_MAX];
    Boolean ok = CFStringGetCString(path, cpath, sizeof(cpath), kCFStringEncodingUTF8);
    CFRelease(path);
    if (!ok)
        return false;
    if (access(cpath, F_OK) == 0)
        return true;
    cocoaReadError(error, errno);
    return false;
}

// Hands the CFError a CoreFoundation function created (it is owned by the caller) to an NSError ** as an
// autoreleased NSError, or drops it when the caller does not want it.
static void CFURLReturnError(CFErrorRef cfError, NSError **error)
{
    if (error != NULL)
    {
        *error = [(NSError *)cfError autorelease];
    }
    else if (cfError != NULL)
    {
        CFRelease(cfError);
    }
}

@implementation NSURL
// Declared in the header; the accessors are the methods of this class.
@dynamic relativeString, baseURL, absoluteURL, scheme, resourceSpecifier, host, port, user, password, path, fragment, parameterString, query, relativePath, standardizedURL, filePathURL;

@dynamic dataRepresentation; // implemented in Foundation's NSURL category, built on CFURLCreateData

- (BOOL)isNSURL__
{
    return YES;
}

+ (NSData *)bookmarkDataWithContentsOfURL:(NSURL *)bookmarkFileURL error:(NSError **)error
{
    CFErrorRef cfError = NULL;
    NSData *data = (NSData *)CFURLCreateBookmarkDataFromFile(kCFAllocatorDefault, (CFURLRef)bookmarkFileURL, &cfError);
    if (cfError != NULL && error != NULL)
        *error = [(NSError *)cfError autorelease];
    else if (cfError != NULL)
        CFRelease(cfError);
    return [data autorelease];
}

+ (BOOL)writeBookmarkData:(NSData *)bookmarkData toURL:(NSURL *)bookmarkFileURL options:(NSURLBookmarkFileCreationOptions)options error:(NSError **)error
{
    CFErrorRef cfError = NULL;
    Boolean written = CFURLWriteBookmarkDataToFile((CFDataRef)bookmarkData, (CFURLRef)bookmarkFileURL, options, &cfError);
    if (cfError != NULL && error != NULL)
        *error = [(NSError *)cfError autorelease];
    else if (cfError != NULL)
        CFRelease(cfError);
    return written;
}

+ (NSDictionary *)resourceValuesForKeys:(NSArray *)keys fromBookmarkData:(NSData *)bookmarkData
{
    return [(NSDictionary *)CFURLCreateResourcePropertiesForKeysFromBookmarkData(kCFAllocatorDefault, (CFArrayRef)keys, (CFDataRef)bookmarkData) autorelease];
}

+ (id)URLByResolvingBookmarkData:(NSData *)bookmarkData options:(NSURLBookmarkResolutionOptions)options relativeToURL:(NSURL *)relativeURL bookmarkDataIsStale:(BOOL *)isStale error:(NSError **)error
{
    return [[[self alloc] initByResolvingBookmarkData:bookmarkData options:options relativeToURL:relativeURL bookmarkDataIsStale:isStale error:error] autorelease];
}

// QUIRK: an item that is not an alias file resolves to the URL given, without an error (also a
// directory, a missing item and a non-file URL), and a symbolic link resolves to its target.
// The documentation only describes resolving real alias files. Evidence: black-box observation
// on Mac OS X 10.14.4 and macOS 26.7.3 (tier 2). Tests: nsurl-alias-file-resolution,
// tests/bookmark-files.m.
// An alias file made by writeBookmarkData:toURL:options:error: resolves to the item it names.
+ (id)URLByResolvingAliasFileAtURL:(NSURL *)url options:(NSURLBookmarkResolutionOptions)options error:(NSError **)error
{
    if (error != NULL)
    {
        *error = nil;
    }
    if (url == nil)
    {
        return nil;
    }

    UInt8 path[PATH_MAX] = { 0 };
    char target[PATH_MAX];
    struct stat info;
    if (![url isFileURL] || !CFURLGetFileSystemRepresentation((CFURLRef)url, true, path, PATH_MAX) || lstat((const char *)path, &info) != 0)
    {
        return url;
    }
    if (CFURLIsAliasFile(path, &info))
    {
        NSData *data = [self bookmarkDataWithContentsOfURL:url error:NULL];
        // An alias file of another kind (a classic alias record) is not resolved here.
        if (data == nil)
            return url;
        return [self URLByResolvingBookmarkData:data options:options relativeToURL:nil bookmarkDataIsStale:NULL error:error];
    }
    if (!S_ISLNK(info.st_mode))
    {
        return url;
    }

    ssize_t length = readlink((const char *)path, target, sizeof(target) - 1);
    if (length <= 0)
    {
        return url;
    }
    target[length] = 0;

    // A relative target is relative to the directory that holds the link.
    char joined[PATH_MAX];
    if (target[0] == '/')
    {
        if (strlcpy(joined, target, sizeof(joined)) >= sizeof(joined))
        {
            return url;
        }
    }
    else
    {
        char *slash = strrchr((const char *)path, '/');
        size_t directoryLength = slash != NULL ? (size_t)(slash - (char *)path) + 1 : 0;
        if (directoryLength + strlen(target) >= sizeof(joined))
        {
            return url;
        }
        memcpy(joined, path, directoryLength);
        strlcpy(joined + directoryLength, target, sizeof(joined) - directoryLength);
    }

    struct stat targetInfo;
    Boolean isDirectory = stat(joined, &targetInfo) == 0 && S_ISDIR(targetInfo.st_mode);
    CFURLRef resolved = CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault, (const UInt8 *)joined, strlen(joined), isDirectory);
    return [(NSURL *)resolved autorelease];
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (id)bookmarkDataWithAliasRecord:(id)aliasRecord
{
    return nil; // what is this used for? it seems to do absolutely nothing on iOS
}

- (id)initByResolvingBookmarkData:(NSData *)bookmarkData options:(NSURLBookmarkResolutionOptions)options relativeToURL:(NSURL *)relativeURL bookmarkDataIsStale:(BOOL *)isStale error:(NSError **)error
{
    [self release];
    Boolean stale = NO;
    CFErrorRef cfError = NULL;
    CFURLRef relative = [relativeURL _cfurl];
    CFURLRef url = CFURLCreateByResolvingBookmarkData(kCFAllocatorDefault, (CFDataRef)bookmarkData, options, relative, NULL, &stale, &cfError);
    CFURLReturnError(cfError, error);

    if (isStale)
    {
        *isStale = stale;
    }

    return (NSURL *)url;
}

- (NSData *)bookmarkDataWithOptions:(NSURLBookmarkCreationOptions)options includingResourceValuesForKeys:(NSArray *)keys relativeToURL:(NSURL *)relativeURL error:(NSError **)error
{
    CFErrorRef cfError = NULL;
    NSData *data = (NSData *)CFURLCreateBookmarkData(kCFAllocatorDefault, [self _cfurl], options, (CFArrayRef)keys, (CFURLRef)relativeURL, &cfError);
    CFURLReturnError(cfError, error);
    return [data autorelease];
}

- (NSURL *)filePathURL
{
    NSURL *url = nil;
    if ([self isFileReferenceURL])
    {
        url = [(NSURL *)CFURLCreateFilePathURL(kCFAllocatorDefault, [self _cfurl], NULL) autorelease];
    }
    else if ([self isFileURL])
    {
        url = self;
    }

    return url;
}

- (NSURL *)fileReferenceURL
{
    NSURL *url = nil;
    if ([self isFileURL])
    {
        url = [(NSURL *)CFURLCreateFileReferenceURL(kCFAllocatorDefault, [self _cfurl], NULL) autorelease];
    }
    
    return url;
}

- (BOOL)isFileReferenceURL
{
    return _CFURLIsFileReferenceURL([self _cfurl]);
}

- (BOOL)startAccessingSecurityScopedResource
{
    return CFURLStartAccessingSecurityScopedResource([self _cfurl]);
}

- (void)stopAccessingSecurityScopedResource
{
    CFURLStopAccessingSecurityScopedResource([self _cfurl]);
}

- (BOOL)checkResourceIsReachableAndReturnError:(NSError **)error
{
    return CFURLResourceIsReachable([self _cfurl], (CFErrorRef *)error);
}

- (BOOL)getResourceValue:(out id *)value forKey:(NSString *)key error:(out NSError **)error
{
    BOOL ok = CFURLCopyResourcePropertyForKey([self _cfurl], (CFStringRef)key, value, (CFErrorRef *)error);

    // The out value is autoreleased, so it stays valid after the URL is released.
    if (value != NULL && *value != nil)
    {
        CFAutorelease((CFTypeRef)*value);
    }
    return ok;
}

- (NSDictionary *)resourceValuesForKeys:(NSArray *)keys error:(NSError **)error
{
    return [(NSDictionary *)CFURLCopyResourcePropertiesForKeys([self _cfurl], (CFArrayRef)keys, (CFErrorRef *)error) autorelease];
}

- (BOOL)setResourceValue:(id)value forKey:(NSString *)key error:(NSError **)error
{
    return CFURLSetResourcePropertyForKey([self _cfurl], (CFStringRef)key, (CFTypeRef)value, (CFErrorRef *)error);
}

- (BOOL)setResourceValues:(NSDictionary *)keyedValues error:(NSError **)error
{
    return CFURLSetResourcePropertiesForKeys([self _cfurl], (CFDictionaryRef)keyedValues, (CFErrorRef *)error);
}

- (void)removeCachedResourceValueForKey:(NSURLResourceKey)key
{
    CFURLRemoveCachedResourceValue([self _cfurl], (CFStringRef)key);
}

- (void)removeAllCachedResourceValues
{
    CFURLRemoveAllCachedResourceValues([self _cfurl]);
}

- (void)setTemporaryResourceValue:(id)value forKey:(NSURLResourceKey)key
{
    CFURLSetTemporaryResourceValue([self _cfurl], (CFStringRef)key, (CFTypeRef)value);
}

// A promised item is one whose content a file provider may still have to deliver; here every
// item is present or absent, so reachability and the resource values are those of the item.
- (BOOL)checkPromisedItemIsReachableAndReturnError:(NSError **)error
{
    return CFURLResourceIsReachable([self _cfurl], (CFErrorRef *)error);
}

- (BOOL)getPromisedItemResourceValue:(out id *)value forKey:(NSURLResourceKey)key error:(out NSError **)error
{
    if (![self checkPromisedItemIsReachableAndReturnError:error])
    {
        return NO;
    }
    return [self getResourceValue:value forKey:key error:error];
}

- (NSDictionary *)promisedItemResourceValuesForKeys:(NSArray *)keys error:(NSError **)error
{
    if (![self checkPromisedItemIsReachableAndReturnError:error])
    {
        return nil;
    }
    return [self resourceValuesForKeys:keys error:error];
}

@end
