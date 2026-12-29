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

static CFIndex CFURLEnumeratorPushURL(struct __CFURLEnumerator *enumerator, CFURLRef url, Boolean *hasBundleBit, CFErrorRef *error);
static CFIndex CFURLEnumeratorPopURL(struct __CFURLEnumerator *enumerator);

// Answered by NSURL.m, which keeps the resource values of a URL.
CF_PRIVATE void _CFURLCacheEntryType(CFURLRef url, mode_t type, CFArrayRef keys);
CF_PRIVATE Boolean _CFURLDirectoryIsPackage(CFURLRef url, Boolean lookInside);
CF_PRIVATE Boolean _CFURLDirectoryTypeIsPackage(CFURLRef url, Boolean lookInside);
CF_PRIVATE Boolean _CFDescriptorHasBundleBit(int fd);

// An entry of a directory: its name, and the file type bits of its mode (0 when they could not be read).
struct CFURLEntry {
    CFStringRef name;
    mode_t type;
};

// A directory on the way down to the current item, with its entries in the order they are returned.
struct CFURLLevel {
    CFURLRef url;
    struct CFURLEntry *entries;
    CFIndex count;
    CFIndex next;
    Boolean hasContents; // an entry is called Contents, in any case: the file system decides whether that is the same
};

struct __CFURLEnumerator {
    CFRuntimeBase _base;
    CFURLRef directoryURL;
    CFURLEnumeratorOptions options;
    CFArrayRef propertyKeys;
    struct CFURLLevel *levels;
    CFIndex levelCount;
    CFIndex levelCapacity;
    Boolean pushedLastItem;
    // Whether a name extension makes a directory a package. Asked once for each: the directories of a tree share a few.
    CFMutableDictionaryRef packageExtensions;
    // The URL last returned. It follows the Get rule: the enumerator keeps it
    // until the next call or until the enumerator goes away.
    CFURLRef lastURL;
    // An enumerator of the mounted volumes goes through these, not through the directory URL.
    CFArrayRef volumeURLs;
    CFIndex volumeIndex;
};

static int compareEntries(const void *entry1, const void *entry2) {
    return (int)CFStringCompare(((const struct CFURLEntry *)entry1)->name, ((const struct CFURLEntry *)entry2)->name, kCFCompareCaseInsensitive);
}

static void releaseEntries(struct CFURLEntry *entries, CFIndex first, CFIndex count) {
    for (CFIndex i = first; i < count; i++) {
        CFRelease(entries[i].name);
    }
    free(entries);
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

    if (enumerator->packageExtensions != NULL) {
        CFRelease(enumerator->packageExtensions);
    }

    while (CFURLEnumeratorPopURL(enumerator) > 0) {
    }
    free(enumerator->levels);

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

// Reads a directory and makes it the deepest one. With hasBundleBit, one that has the Finder's bundle bit is not read:
// *hasBundleBit is set, without an error. The bit is read through the open directory, which saves looking up its path
// once more for each directory of a tree.
static CFIndex CFURLEnumeratorPushURL(struct __CFURLEnumerator *enumerator, CFURLRef url, Boolean *hasBundleBit, CFErrorRef *error) {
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
    if (hasBundleBit != NULL && _CFDescriptorHasBundleBit(dirfd(dir))) {
        *hasBundleBit = true;
        closedir(dir);
        CFRelease(urlPath);
        return kCFNotFound;
    }

    struct CFURLEntry *entries = NULL;
    CFIndex count = 0, capacity = 0;
    Boolean failed = false, hasContents = false;

    struct dirent *current = NULL;
    while ((current = readdir(dir)) != NULL) {
        if (strcmp(current->d_name, ".") == 0 || strcmp(current->d_name, "..") == 0) {
            continue;
        }
        if ((enumerator->options & kCFURLEnumeratorSkipInvisibles) != 0 && current->d_name[0] == '.') {
            continue;
        }
        mode_t type = DTTOIF(current->d_type);
        if (current->d_type == DT_UNKNOWN) {
            // Some filesystems omit the type in directory entries. Preserve
            // the normal rule of returning, but never descending into, links.
            struct stat info;
            type = fstatat(dirfd(dir), current->d_name, &info, AT_SYMLINK_NOFOLLOW) == 0 ? info.st_mode & S_IFMT : 0;
        }
        if (count == capacity) {
            CFIndex larger = capacity != 0 ? capacity * 2 : 16;
            struct CFURLEntry *grown = realloc(entries, (size_t)larger * sizeof(*entries));
            if (grown == NULL) {
                failed = true;
                break;
            }
            entries = grown;
            capacity = larger;
        }
        CFStringRef name = CFStringCreateWithBytes(kCFAllocatorDefault, (const UInt8 *)current->d_name, strlen(current->d_name), kCFStringEncodingUTF8, false);
        if (name == NULL) {
            continue; // not UTF-8: no URL can be made of it
        }
        hasContents = hasContents || strcasecmp(current->d_name, "Contents") == 0;
        entries[count].name = name;
        entries[count].type = type;
        count++;
    }
    closedir(dir);

    if (!failed && enumerator->levelCount == enumerator->levelCapacity) {
        CFIndex larger = enumerator->levelCapacity != 0 ? enumerator->levelCapacity * 2 : 16;
        struct CFURLLevel *grown = realloc(enumerator->levels, (size_t)larger * sizeof(*grown));
        if (grown == NULL) {
            failed = true;
        } else {
            enumerator->levels = grown;
            enumerator->levelCapacity = larger;
        }
    }
    if (failed) {
        releaseEntries(entries, 0, count);
        errno = ENOMEM;
        readError(error, url, urlPath);
        CFRelease(urlPath);
        return kCFNotFound;
    }
    CFRelease(urlPath);

    if (count > 1) {
        // Stable, like the order of equal names in the directory. If it runs out of memory, that order stays.
        mergesort(entries, (size_t)count, sizeof(*entries), compareEntries);
    }

    struct CFURLLevel *level = &enumerator->levels[enumerator->levelCount++];
    level->url = (CFURLRef)CFRetain(url);
    level->entries = entries;
    level->count = count;
    level->next = 0;
    level->hasContents = hasContents;
    return enumerator->levelCount;
}

// Leaves the deepest directory. Returns the number of those that are left.
static CFIndex CFURLEnumeratorPopURL(struct __CFURLEnumerator *enumerator) {
    if (enumerator->levelCount == 0) {
        return 0;
    }
    struct CFURLLevel *level = &enumerator->levels[--enumerator->levelCount];
    releaseEntries(level->entries, level->next, level->count);
    CFRelease(level->url);
    return enumerator->levelCount;
}

// Whether the caller asked for the answer to "is it a package" as a resource value of each item.
static Boolean CFURLEnumeratorAsksForPackages(struct __CFURLEnumerator *enumerator) {
    CFArrayRef keys = enumerator->propertyKeys;
    return keys != NULL && CFArrayContainsValue(keys, CFRangeMake(0, CFArrayGetCount(keys)), kCFURLIsPackageKey);
}

// Whether a directory is a package, from the resource values of its URL.
static Boolean CFURLEnumeratorPackageValue(CFURLRef url) {
    CFTypeRef value = NULL;
    Boolean isPackage = CFURLCopyResourcePropertyForKey(url, kCFURLIsPackageKey, &value, NULL) && value == kCFBooleanTrue;
    if (value != NULL) {
        CFRelease(value);
    }
    return isPackage;
}

// Whether a directory is a package by its name alone.
static Boolean CFURLEnumeratorNameIsPackage(struct __CFURLEnumerator *enumerator, CFURLRef url, CFStringRef name) {
    CFIndex length = CFStringGetLength(name);
    CFRange dot;
    if (!CFStringFindWithOptions(name, CFSTR("."), CFRangeMake(0, length), kCFCompareBackwards, &dot)) {
        return false; // no extension
    }
    if (dot.location == 0 || dot.location == length - 1) {
        return _CFURLDirectoryTypeIsPackage(url, false);
    }

    CFStringRef extension = CFStringCreateWithSubstring(kCFAllocatorDefault, name, CFRangeMake(dot.location + 1, length - dot.location - 1));
    CFBooleanRef known = NULL;
    if (enumerator->packageExtensions == NULL) {
        enumerator->packageExtensions = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    } else {
        known = CFDictionaryGetValue(enumerator->packageExtensions, extension);
    }
    if (known == NULL) {
        known = _CFURLDirectoryTypeIsPackage(url, false) ? kCFBooleanTrue : kCFBooleanFalse;
        CFDictionarySetValue(enumerator->packageExtensions, extension, known);
    }
    CFRelease(extension);
    return known == kCFBooleanTrue;
}

CFURLEnumeratorRef CFURLEnumeratorCreateForDirectoryURL(CFAllocatorRef alloc, CFURLRef directoryURL, CFURLEnumeratorOptions option, CFArrayRef propertyKeys) {
    struct __CFURLEnumerator *enumerator = _CFURLEnumeratorCreate(alloc);
    enumerator->directoryURL = (CFURLRef)CFRetain(directoryURL);
    enumerator->options = option;
    if (propertyKeys != NULL) {
        enumerator->propertyKeys = CFArrayCreateCopy(alloc, propertyKeys);
    }

    if (CFURLEnumeratorPushURL(enumerator, directoryURL, NULL, NULL) <= 0) {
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

    while (enumerator->levelCount > 0 &&
           enumerator->levels[enumerator->levelCount - 1].next == enumerator->levels[enumerator->levelCount - 1].count) {
        CFURLEnumeratorPopURL(enumerator);
    }
    if (enumerator->levelCount == 0) {
        return kCFURLEnumeratorEnd;
    }

    struct CFURLLevel *level = &enumerator->levels[enumerator->levelCount - 1];
    struct CFURLEntry entry = level->entries[level->next++];
    Boolean isDir = S_ISDIR(entry.type);
    CFURLRef item = CFURLCreateCopyAppendingPathComponent(kCFAllocatorDefault, level->url, entry.name, isDir);

    if (item == NULL) {
        CFRelease(entry.name);
        return kCFURLEnumeratorError;
    }

    // the contents of a directory given by a file reference URL are file reference URLs too
    if (CFURLIsFileReferenceURL(enumerator->levels[0].url)) {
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

    // A package is returned itself, but its contents are skipped when asked. A directory that is not one by its type is
    // read anyway, and that tells whether it is worth looking for what makes it a package inside.
    Boolean skipPackages = (enumerator->options & kCFURLEnumeratorSkipPackageContents) != 0;
    if (isDir && (enumerator->options & kCFURLEnumeratorDescendRecursively) != 0) {
        Boolean asValue = skipPackages && CFURLEnumeratorAsksForPackages(enumerator);
        Boolean isPackage = skipPackages && (asValue ? CFURLEnumeratorPackageValue(item) : CFURLEnumeratorNameIsPackage(enumerator, item, entry.name));

        if (!isPackage) {
            CFIndex pushed = CFURLEnumeratorPushURL(enumerator, item, skipPackages && !asValue ? &isPackage : NULL, error);
            if (isPackage) {
                // the Finder's bundle bit says so
            } else if (pushed <= 0) {
                result = kCFURLEnumeratorError; // error populated by push
            } else if (skipPackages && enumerator->levels[enumerator->levelCount - 1].hasContents &&
                       (asValue ? CFURLEnumeratorPackageValue(item) : _CFURLDirectoryTypeIsPackage(item, true))) {
                CFURLEnumeratorPopURL(enumerator);
            } else {
                enumerator->pushedLastItem = true;
            }
        }
    }
    CFRelease(entry.name);

    if (result == kCFURLEnumeratorSuccess && enumerator->propertyKeys != NULL) {
        // QUIRK: an item that was deleted or replaced after its directory was read is returned without an error, and its
        // kind is the one it had then, until the cached resource values are removed. Not documented. Evidence: black-box
        // observation on Mac OS X 10.14.4 (tier 2). Test: tests/CFURLEnumeratorEntryTypes.m (a removed item).
        if (entry.type != 0) {
            _CFURLCacheEntryType(item, entry.type, enumerator->propertyKeys);
        }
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
    if (enumerator->levelCount == 0 || enumerator->lastURL == NULL) {
        return 0;
    }
    // A directory can already be on the stack before any of its children
    // are returned. The current item is still in the parent directory.
    return enumerator->levelCount - enumerator->pushedLastItem;
}

// Nothing here notices a change of the source while enumerating; macOS answers false until one is seen.
Boolean CFURLEnumeratorGetSourceDidChange(CFURLEnumeratorRef enumerator) {
    return false;
}
