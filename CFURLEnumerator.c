//
//  CFURLEnumerator.c
//  CoreFoundation
//
//  Copyright (c) 2014 Apportable. All rights reserved.
//

#include "CFBase.h"
#include "CFRuntime.h"
#include "CFURLEnumerator.h"
#include "CFNumber.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/syslimits.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>

static CFIndex CFURLEnumeratorPushURL(CFURLEnumeratorRef enumerator, CFURLRef url, CFErrorRef *error);
static CFIndex CFURLEnumeratorPopURL(CFURLEnumeratorRef enumerator);

static CFStringRef fileInfoNameKey = CFSTR("name");
static CFStringRef fileInfoIsDirKey = CFSTR("isDir");

struct __CFURLEnumerator {
    CFRuntimeBase _base;
    CFURLRef directoryURL;
    CFURLEnumeratorOptions options;
    CFArrayRef propertyKeys;
    CFMutableArrayRef urlStack;
    CFMutableArrayRef dirFileInfos;
    Boolean pushedLastItem;
    // The URL last returned. It follows the Get rule: the enumerator keeps it
    // until the next call or until the enumerator goes away.
    CFURLRef lastURL;
    // An enumerator of the mounted volumes goes through these, not through the directory URL.
    CFArrayRef volumeURLs;
    CFIndex volumeIndex;
};

CFComparisonResult _compareFileInfo(const void *fileInfo1, const void *fileInfo2, void *context) {
    CFStringRef name1 = (CFStringRef)CFDictionaryGetValue(((CFMutableDictionaryRef) fileInfo1), fileInfoNameKey);
    CFStringRef name2 = (CFStringRef)CFDictionaryGetValue(((CFMutableDictionaryRef) fileInfo2), fileInfoNameKey);
    return CFStringCompare(name1, name2, kCFCompareCaseInsensitive);
}

static void __CFURLEnumeratorDeallocate(CFTypeRef cf) {
    struct __CFURLEnumerator *enumerator = (struct __CFURLEnumerator *)cf;
    if (enumerator->directoryURL != NULL) {
        CFRelease(enumerator->directoryURL);
    }

    if (enumerator->volumeURLs != NULL) {
        CFRelease(enumerator->volumeURLs);
    }

    if (enumerator->propertyKeys != NULL) {
        CFRelease(enumerator->propertyKeys);
    }

    if (enumerator->urlStack) {
        CFRelease(enumerator->urlStack);
    }

    if (enumerator->dirFileInfos) {
        CFRelease(enumerator->dirFileInfos);
    }

    if (enumerator->lastURL) {
        CFRelease(enumerator->lastURL);
    }
}

static CFTypeID __kCFURLEnumeratorTypeID = _kCFRuntimeNotATypeID;

static const CFRuntimeClass __CFURLEnumeratorClass = {
    _kCFRuntimeScannedObject,
    "CFURLEnumerator",
    NULL,   // init
    NULL,   // copy
    __CFURLEnumeratorDeallocate,
    NULL,
    NULL,
    NULL,
    NULL
};

static void __CFURLEnumeratorInitialize(void) {
    __kCFURLEnumeratorTypeID = _CFRuntimeRegisterClass(&__CFURLEnumeratorClass);
}

CFTypeID CFURLEnumeratorGetTypeID(void) {
    if (__kCFURLEnumeratorTypeID == _kCFRuntimeNotATypeID) {
        __CFURLEnumeratorInitialize();
    }
    return __kCFURLEnumeratorTypeID;
}

static struct __CFURLEnumerator *_CFURLEnumeratorCreate(CFAllocatorRef allocator) {
    CFIndex size = sizeof(struct __CFURLEnumerator) - sizeof(CFRuntimeBase);
    return (struct __CFURLEnumerator *)_CFRuntimeCreateInstance(allocator, CFURLEnumeratorGetTypeID(), size, NULL);
}

static void cocoaError(CFErrorRef *error, CFIndex code, CFURLRef url, CFStringRef path) {
    if (error) {
        const CFStringRef keys[2] = {
            kCFErrorURLKey,
            kCFErrorFilePathKey
        };
        CFTypeRef values[2] = {
            url,
            path,
        };
        *error = CFErrorCreateWithUserInfoKeysAndValues(kCFAllocatorDefault, kCFErrorDomainCocoa, code, (const void *const *)keys, (const void *const *)values, 2);
    }
}

// A directory that cannot be read is reported as a Cocoa file reading error with the POSIX error
// underneath: no permission (257) for EACCES and EPERM, no such file (260) for ENOENT, and the
// unknown read error (256) for anything else, including ENOTDIR.
static void readError(CFErrorRef *error, CFURLRef url, CFStringRef path) {
    if (error) {
        int saved_errno = errno;
        CFIndex code = 256; // NSFileReadUnknownError
        if (saved_errno == ENOENT) {
            code = 260; // NSFileReadNoSuchFileError
        } else if (saved_errno == EACCES || saved_errno == EPERM) {
            code = 257; // NSFileReadNoPermissionError
        }
        const CFStringRef keys[3] = {
            kCFErrorUnderlyingErrorKey,
            kCFErrorURLKey,
            kCFErrorFilePathKey
        };
        // kCFErrorUnderlyingErrorKey values must be CFErrors: CFError's description reads them as such.
        CFErrorRef underlyingError = CFErrorCreate(kCFAllocatorDefault, kCFErrorDomainPOSIX, saved_errno, NULL);
        CFTypeRef values[3] = {
            underlyingError,
            url,
            path,
        };
        *error = CFErrorCreateWithUserInfoKeysAndValues(kCFAllocatorDefault, kCFErrorDomainCocoa, code, (const void *const *)keys, (const void *const *)values, 3);
        CFRelease(underlyingError);
    }
}

static CFIndex CFURLEnumeratorPushURL(CFURLEnumeratorRef enumerator, CFURLRef url, CFErrorRef *error) {
    char path[PATH_MAX] = { 0 };
    // The URL may be relative to a base URL and its path percent-escaped:
    // open the directory it resolves to in the file system.
    if (!CFURLGetFileSystemRepresentation(url, true, (UInt8 *)path, PATH_MAX)) {
        CFStringRef urlPath = CFURLCopyPath(url);
        cocoaError(error, -1, url, urlPath);
        if (urlPath != NULL) {
            CFRelease(urlPath);
        }
        return kCFNotFound;
    }
    CFStringRef urlPath = CFStringCreateWithFileSystemRepresentation(kCFAllocatorDefault, path);
    if (urlPath == NULL) {
        urlPath = CFURLCopyPath(url);
    }

    DIR *dir = opendir(path);
    if (dir == NULL) {
        readError(error, url, urlPath);
        CFRelease(urlPath);
        return kCFNotFound;
    }

    CFMutableArrayRef fileInfos = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);

    struct dirent *current = NULL;
    while ((current = readdir(dir)) != NULL) {
        if (strcmp(current->d_name, ".") == 0 || strcmp(current->d_name, "..") == 0) {
            continue;
        }
        if ((enumerator->options & kCFURLEnumeratorSkipInvisibles) != 0 && current->d_name[0] == '.') {
            continue;
        }
        CFMutableDictionaryRef fileInfo = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFStringRef fileName = CFStringCreateWithBytes(kCFAllocatorDefault, current->d_name, strlen(current->d_name), kCFStringEncodingUTF8, false);
        CFDictionarySetValue(fileInfo, fileInfoNameKey, fileName);
        Boolean isDirectory = current->d_type == DT_DIR;
        if (current->d_type == DT_UNKNOWN) {
            // Some filesystems omit the type in directory entries. Preserve
            // the normal rule of returning, but never descending into, links.
            struct stat info;
            isDirectory = fstatat(dirfd(dir), current->d_name, &info, AT_SYMLINK_NOFOLLOW) == 0 &&
                S_ISDIR(info.st_mode);
        }
        CFDictionarySetValue(fileInfo, fileInfoIsDirKey, isDirectory ? kCFBooleanTrue : kCFBooleanFalse);
        CFArrayAppendValue(fileInfos, fileInfo);
        CFRelease(fileName);
        CFRelease(fileInfo);
    }

    CFArraySortValues(fileInfos, CFRangeMake(0, CFArrayGetCount(fileInfos)), _compareFileInfo, nil);
    CFArrayAppendValue(enumerator->urlStack, url);
    CFArrayAppendValue(enumerator->dirFileInfos, fileInfos);
    CFRelease(urlPath);
    CFRelease(fileInfos);
    closedir(dir);
    return CFArrayGetCount(enumerator->urlStack);
}

static CFDictionaryRef CFURLEnumeratorDequeueFileInfo(CFURLEnumeratorRef enumerator) {
    CFIndex count = CFArrayGetCount(enumerator->dirFileInfos);
    if (count > 0) {
        CFMutableArrayRef fileInfos = (CFMutableArrayRef)CFArrayGetValueAtIndex(enumerator->dirFileInfos, count - 1);
        count = CFArrayGetCount(fileInfos);
        if (count > 0) {
            CFDictionaryRef fileInfo = (CFDictionaryRef)CFArrayGetValueAtIndex(fileInfos, 0);
            CFRetain(fileInfo);
            CFArrayRemoveValueAtIndex(fileInfos, 0);
            return fileInfo;
        } else {
            return NULL;
        }
    } else {
        return NULL;
    } 
}

static CFIndex CFURLEnumeratorPopURL(CFURLEnumeratorRef enumerator) {
    CFIndex count = CFArrayGetCount(enumerator->urlStack);
    if (count > 0) {
        CFArrayRemoveValueAtIndex(enumerator->urlStack, count - 1);
        CFArrayRemoveValueAtIndex(enumerator->dirFileInfos, count - 1);
        return count - 1;
    } else {
        return 0;
    }
}

static CFIndex CFURLEnumeratorPeek(CFURLEnumeratorRef enumerator, CFURLRef *url) {
    CFIndex count = CFArrayGetCount(enumerator->urlStack);
    
    if (url != NULL) {
        *url = NULL;
    }

    if (count > 0) {
        if (url != NULL) {
            *url = (CFURLRef)CFArrayGetValueAtIndex(enumerator->urlStack, count - 1);
        }
    }

    return count;
}

static Boolean CFURLEnumeratorIsPackage(CFURLRef url) {
    CFTypeRef value = NULL;
    Boolean isPackage = CFURLCopyResourcePropertyForKey(url, kCFURLIsPackageKey, &value, NULL) && value == kCFBooleanTrue;
    if (value != NULL) {
        CFRelease(value);
    }
    return isPackage;
}

CFURLEnumeratorRef CFURLEnumeratorCreateForDirectoryURL(CFAllocatorRef alloc, CFURLRef directoryURL, CFURLEnumeratorOptions option, CFArrayRef propertyKeys) {
    struct __CFURLEnumerator *enumerator = _CFURLEnumeratorCreate(alloc);
    enumerator->directoryURL = (CFURLRef)CFRetain(directoryURL);
    enumerator->options = option;
    if (propertyKeys != NULL) {
        enumerator->propertyKeys = CFArrayCreateCopy(alloc, propertyKeys);
    }
    enumerator->urlStack = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
    enumerator->dirFileInfos = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
    
    if (CFURLEnumeratorPushURL(enumerator, directoryURL, NULL) <= 0) {
        CFRelease(enumerator);
        return NULL;
    }

    return (CFURLEnumeratorRef)enumerator;
}

// The volumes are the mount points of the mount table, in its order, without the device file system (which macOS
// leaves out too). Volumes the system marks as not to be browsed are the invisible ones.
CFURLEnumeratorRef CFURLEnumeratorCreateForMountedVolumes(CFAllocatorRef alloc, CFURLEnumeratorOptions option, CFArrayRef propertyKeys) {
    int count = getfsstat(NULL, 0, MNT_NOWAIT);
    struct statfs *mounts = NULL;
    if (count > 0) {
        mounts = malloc(sizeof(struct statfs) * (size_t)count);
        if (mounts == NULL) {
            return NULL;
        }
        count = getfsstat(mounts, (int)(sizeof(struct statfs) * (size_t)count), MNT_NOWAIT);
    }
    if (count < 0) {
        count = 0;
    }

    CFMutableArrayRef urls = CFArrayCreateMutable(alloc, 0, &kCFTypeArrayCallBacks);
    for (int i = 0; i < count; i++) {
        if (strcmp(mounts[i].f_fstypename, "devfs") == 0) {
            continue;
        }
        if ((option & kCFURLEnumeratorSkipInvisibles) != 0 && (mounts[i].f_flags & MNT_DONTBROWSE) != 0) {
            continue;
        }
        CFURLRef url = CFURLCreateFromFileSystemRepresentation(alloc, (const UInt8 *)mounts[i].f_mntonname, (CFIndex)strlen(mounts[i].f_mntonname), true);
        if (url != NULL) {
            CFArrayAppendValue(urls, url);
            CFRelease(url);
        }
    }
    free(mounts);

    struct __CFURLEnumerator *enumerator = _CFURLEnumeratorCreate(alloc);
    enumerator->options = option;
    if (propertyKeys != NULL) {
        enumerator->propertyKeys = CFArrayCreateCopy(alloc, propertyKeys);
    }
    enumerator->volumeURLs = urls;
    return (CFURLEnumeratorRef)enumerator;
}

static CFURLEnumeratorResult CFURLEnumeratorGetNextVolumeURL(struct __CFURLEnumerator *enumerator, CFURLRef *url, CFErrorRef *error) {
    if (enumerator->volumeIndex >= CFArrayGetCount(enumerator->volumeURLs)) {
        return kCFURLEnumeratorEnd;
    }
    CFURLRef item = (CFURLRef)CFRetain(CFArrayGetValueAtIndex(enumerator->volumeURLs, enumerator->volumeIndex++));
    enumerator->lastURL = item;
    if (url != NULL) {
        *url = item;
    }
    if (enumerator->propertyKeys != NULL) {
        CFDictionaryRef properties = CFURLCopyResourcePropertiesForKeys(item, enumerator->propertyKeys, error);
        if (properties == NULL) {
            return kCFURLEnumeratorError;
        }
        CFRelease(properties);
    }
    return kCFURLEnumeratorSuccess;
}

CFURLEnumeratorResult CFURLEnumeratorGetNextURL(CFURLEnumeratorRef enumer, CFURLRef *url, CFErrorRef *error) {
    struct __CFURLEnumerator *enumerator = (struct __CFURLEnumerator *)enumer;
    
    if (url != NULL) {
        *url = NULL;
    }

    if (error != NULL) {
        *error = NULL;
    }

    if (enumerator->lastURL != NULL) {
        CFRelease(enumerator->lastURL);
        enumerator->lastURL = NULL;
    }

    if (enumerator->volumeURLs != NULL) {
        return CFURLEnumeratorGetNextVolumeURL(enumerator, url, error);
    }

    CFIndex count = 0;
    CFDictionaryRef fileInfo = NULL;
    CFURLRef parent = NULL;
    do {
        CFURLEnumeratorPeek(enumerator, &parent);
        if (parent != NULL) {
            fileInfo = CFURLEnumeratorDequeueFileInfo(enumerator);
        }

        if (fileInfo == NULL) {
            count = CFURLEnumeratorPopURL(enumerator);
        }
        else {
            count = 0;
        }
    } while (count > 0);
    
    if (fileInfo == NULL || parent == NULL) { // the parent being null might be an error if it happens... it doesnt seem possible however
        return kCFURLEnumeratorEnd;
    }

    Boolean isDir = CFBooleanGetValue(CFDictionaryGetValue(fileInfo, fileInfoIsDirKey));
    CFStringRef name = (CFStringRef)CFDictionaryGetValue(fileInfo, fileInfoNameKey);
    CFURLRef item = CFURLCreateCopyAppendingPathComponent(kCFAllocatorDefault, parent, name, isDir);

    if (fileInfo) {
        CFRelease(fileInfo);
    }

    if (item == NULL) {
        return kCFURLEnumeratorError;
    }

    // the contents of a directory given by a file reference URL are file reference URLs too
    if (CFURLIsFileReferenceURL((CFURLRef)CFArrayGetValueAtIndex(enumerator->urlStack, 0))) {
        CFURLRef reference = CFURLCreateFileReferenceURL(kCFAllocatorDefault, item, NULL);
        if (reference != NULL) {
            CFRelease(item);
            item = reference;
        }
    }

    enumerator->lastURL = item;
    if (url != NULL) {
        *url = item;
    }

    CFURLEnumeratorResult result = kCFURLEnumeratorSuccess;

    enumerator->pushedLastItem = false;

    // A package is returned itself, but its contents are skipped when asked.
    if (isDir && (enumerator->options & kCFURLEnumeratorDescendRecursively) != 0 &&
        !((enumerator->options & kCFURLEnumeratorSkipPackageContents) != 0 && CFURLEnumeratorIsPackage(item))) {
        if (CFURLEnumeratorPushURL(enumerator, item, error) <= 0) {
            result = kCFURLEnumeratorError; // error populated by push
        } else {
            enumerator->pushedLastItem = true;
        }
    }

    if (result == kCFURLEnumeratorSuccess && enumerator->propertyKeys != NULL) {
        CFDictionaryRef properties = CFURLCopyResourcePropertiesForKeys(item, enumerator->propertyKeys, error);
        if (properties != NULL) {
            CFRelease(properties);
        } else {
            result = kCFURLEnumeratorError;
        }
    }

    return result;
}

void CFURLEnumeratorSkipDescendents(CFURLEnumeratorRef enumer) {
    struct __CFURLEnumerator *enumerator = (struct __CFURLEnumerator *)enumer;
    if (enumerator != NULL && enumerator->pushedLastItem) {
        CFURLEnumeratorPopURL(enumerator);
        enumerator->pushedLastItem = false;
    }
}

CFIndex CFURLEnumeratorGetDescendentLevel(CFURLEnumeratorRef enumerator) {
    if (enumerator->urlStack == NULL || enumerator->lastURL == NULL) {
        return 0;
    }
    // A directory can already be on the stack before any of its children
    // are returned. The current item is still in the parent directory.
    return CFArrayGetCount(enumerator->urlStack) - enumerator->pushedLastItem;
}

// Nothing here notices a change of the source while enumerating; macOS answers false until one is seen.
Boolean CFURLEnumeratorGetSourceDidChange(CFURLEnumeratorRef enumerator) {
    return false;
}
