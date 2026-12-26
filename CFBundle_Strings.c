/*
 * Copyright (c) 2015 Apple Inc. All rights reserved.
 *
 * @APPLE_LICENSE_HEADER_START@
 *
 * This file contains Original Code and/or Modifications of Original Code
 * as defined in and that are subject to the Apple Public Source License
 * Version 2.0 (the 'License'). You may not use this file except in
 * compliance with the License. Please obtain a copy of the License at
 * http://www.opensource.apple.com/apsl/ and read it before using this
 * file.
 *
 * The Original Code and all software distributed under the License are
 * distributed on an 'AS IS' basis, WITHOUT WARRANTY OF ANY KIND, EITHER
 * EXPRESS OR IMPLIED, AND APPLE HEREBY DISCLAIMS ALL SUCH WARRANTIES,
 * INCLUDING WITHOUT LIMITATION, ANY WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE, QUIET ENJOYMENT OR NON-INFRINGEMENT.
 * Please see the License for the specific language governing rights and
 * limitations under the License.
 *
 * @APPLE_LICENSE_HEADER_END@
 */

/*      CFBundle_Strings.c
        Copyright (c) 1999-2014, Apple Inc.  All rights reserved.
        Responsibility: Tony Parker
*/

#include "CFBundle_Internal.h"
#if DEPLOYMENT_TARGET_MACOSX

#endif

#include <CoreFoundation/CFPreferences.h>
#include <CoreFoundation/CFURLAccess.h>
#include "CFStringLocalizedFormat.h"

#pragma mark -
#pragma mark Localized Strings

// A <table>.loctable sits at the top of Resources and holds every localization's table, keyed by localization name.
// *foundLocalization is set to the (retained) name of the returned one.
static CFDictionaryRef _CFBundleCopyLocTableStrings(CFBundleRef bundle, CFStringRef tableName, CFStringRef localizationName, CFStringRef *foundLocalization) {
    CFURLRef url = CFBundleCopyResourceURL(bundle, tableName, CFSTR("loctable"), NULL);
    if (!url) return NULL;
    CFDataRef data = NULL;
    SInt32 errCode;
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated"
    Boolean read = CFURLCreateDataAndPropertiesFromResource(kCFAllocatorSystemDefault, url, &data, NULL, NULL, &errCode);
#pragma GCC diagnostic pop
    CFRelease(url);
    if (!read) return NULL;
    CFErrorRef error = NULL;
    CFDictionaryRef locTable = (CFDictionaryRef)CFPropertyListCreateWithData(CFGetAllocator(bundle), data, kCFPropertyListImmutable, NULL, &error);
    CFRelease(data);
    if (!locTable) {
        CFLog(kCFLogLevelError, CFSTR("Unable to load loctable file: %@ / %@: %@"), bundle, tableName, error);
        if (error) CFRelease(error);
        return NULL;
    }
    CFDictionaryRef result = NULL;
    if (CFGetTypeID(locTable) == CFDictionaryGetTypeID()) {
        CFArrayRef languages = localizationName ? CFArrayCreate(kCFAllocatorSystemDefault, (const void **)&localizationName, 1, &kCFTypeArrayCallBacks) : _CFBundleCopyLanguageSearchListInBundle(bundle);
        for (CFIndex i = 0; !result && i < CFArrayGetCount(languages); i++) {
            CFStringRef language = (CFStringRef)CFArrayGetValueAtIndex(languages, i);
            CFTypeRef table = CFDictionaryGetValue(locTable, language);
            if (table && CFGetTypeID(table) == CFDictionaryGetTypeID()) {
                result = (CFDictionaryRef)CFRetain(table);
                *foundLocalization = (CFStringRef)CFRetain(language);
            }
        }
        CFRelease(languages);
    }
    CFRelease(locTable);
    return result;
}

// The strings table of one localization (NULL: the bundle's language search list); never NULL, an empty dictionary stands for "no table".
// A <table>.loctable is consulted before <table>.strings, and a NULL or empty table name means Localizable.
// QUIRK: macOS prefers the .loctable entry over a <table>.strings file of the same name, and
// returns an empty dictionary for a missing table. Neither is documented. Evidence: black-box
// observation on macOS 27, arm64 (tier 2), vd-upstream/mac-probes/cf-loctable-loader.m.
// Test: tests/BundleLocTable.m (loctable precedence, missing table).
// The dictionary in the <tableName>.<type> resource of one localization (NULL: the bundle's language search list), or NULL.
static CFDictionaryRef _CFBundleCopyTableResource(CFBundleRef bundle, CFStringRef tableName, CFStringRef type, CFStringRef localizationName) {
    CFDictionaryRef table = NULL;
    CFURLRef tableURL = NULL;
    if (localizationName) {
        tableURL = CFBundleCopyResourceURLForLocalization(bundle, tableName, type, NULL, localizationName);
    } else {
        tableURL = CFBundleCopyResourceURL(bundle, tableName, type, NULL);
    }

    if (tableURL) {
        CFDataRef tableData = NULL;
        SInt32 errCode;
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated"
        if (CFURLCreateDataAndPropertiesFromResource(kCFAllocatorSystemDefault, tableURL, &tableData, NULL, NULL, &errCode)) {
#pragma GCC diagnostic pop
            CFErrorRef error = NULL;
            table = (CFDictionaryRef)CFPropertyListCreateWithData(CFGetAllocator(bundle), tableData, kCFPropertyListImmutable, NULL, &error);
            if (table && CFDictionaryGetTypeID() != CFGetTypeID(table)) {
                CFRelease(table);
                table = NULL;
            }
            if (!table && error) {
                CFLog(kCFLogLevelError, CFSTR("Unable to load string table file: %@ / %@.%@: %@"), bundle, tableName, type, error);
            }
            if (error) CFRelease(error);
            CFRelease(tableData);
        }
        CFRelease(tableURL);
    }
    return table;
}

static void _CFBundleMergeStringsDictEntry(const void *key, const void *value, void *context) {
    CFMutableDictionaryRef table = (CFMutableDictionaryRef)context;
    if (CFGetTypeID(key) != CFStringGetTypeID()) return;
    if (CFGetTypeID(value) == CFStringGetTypeID()) {
        CFDictionarySetValue(table, key, value);
    } else if (CFGetTypeID(value) == CFDictionaryGetTypeID()) {
        CFStringRef format = (CFStringRef)CFDictionaryGetValue((CFDictionaryRef)value, CFSTR("NSStringLocalizedFormatKey"));
        if (!format || CFGetTypeID(format) != CFStringGetTypeID()) return;
        CFStringRef string = __CFStringCreateLocalizedFormat(format, (CFDictionaryRef)value);
        if (string) {
            CFDictionarySetValue(table, key, string);
            CFRelease(string);
        }
    }
}

// The strings table of one localization (NULL: the bundle's language search list); never NULL, an empty dictionary stands for "no table".
// A <table>.loctable is consulted before <table>.strings, and a NULL or empty table name means Localizable.
// The entries of a <table>.stringsdict take precedence over the entries of the other two with the same key (seen on macOS 26.7.3).
// An entry of a .loctable or .stringsdict with an NSStringLocalizedFormatKey becomes a string with that format which carries the whole
// entry, so that formatting it expands its %#@variable@ specifiers.
// QUIRK: macOS prefers the .loctable entry over a <table>.strings file of the same name, and
// returns an empty dictionary for a missing table. Neither is documented. Evidence: black-box
// observation on macOS 27, arm64 (tier 2), vd-upstream/mac-probes/cf-loctable-loader.m.
// Test: tests/BundleLocTable.m (loctable precedence, missing table).
CF_EXPORT CFDictionaryRef CFBundleCopyLocalizedStringTableForLocalization(CFBundleRef bundle, CFStringRef tableName, CFStringRef localizationName) {
    CFDictionaryRef stringTable = NULL;
    if (!tableName || CFEqual(tableName, CFSTR(""))) tableName = _CFBundleDefaultStringTableName;
    CFStringRef locTableLocalization = NULL;
    CFDictionaryRef locTable = _CFBundleCopyLocTableStrings(bundle, tableName, localizationName, &locTableLocalization);
    if (locTable) {
        CFMutableDictionaryRef strings = CFDictionaryCreateMutable(CFGetAllocator(bundle), 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFDictionaryApplyFunction(locTable, _CFBundleMergeStringsDictEntry, strings);
        CFRelease(locTable);
        stringTable = strings;
        // Beside a .loctable, only a .stringsdict in the same language is used. macOS 26.7.3 does not use one that only has a
        // less preferred language; one in a more preferred language (en_GB before en) or in Base.lproj was not measured.
        localizationName = locTableLocalization;
    } else {
        stringTable = _CFBundleCopyTableResource(bundle, tableName, _CFBundleStringTableType, localizationName);
    }

    CFDictionaryRef stringsDict = _CFBundleCopyTableResource(bundle, tableName, _CFBundleStringDictTableType, localizationName);
    if (locTableLocalization) CFRelease(locTableLocalization);
    if (stringsDict) {
        CFMutableDictionaryRef merged = stringTable
            ? CFDictionaryCreateMutableCopy(CFGetAllocator(bundle), 0, stringTable)
            : CFDictionaryCreateMutable(CFGetAllocator(bundle), 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFDictionaryApplyFunction(stringsDict, _CFBundleMergeStringsDictEntry, merged);
        CFRelease(stringsDict);
        if (stringTable) CFRelease(stringTable);
        stringTable = merged;
    }

    if (!stringTable) stringTable = CFDictionaryCreate(CFGetAllocator(bundle), NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    return stringTable;
}


CF_EXPORT CFStringRef CFBundleCopyLocalizedString(CFBundleRef bundle, CFStringRef key, CFStringRef value, CFStringRef tableName) {
    return CFBundleCopyLocalizedStringForLocalization(bundle, key, value, tableName, NULL);
}

CF_EXPORT CFStringRef CFBundleCopyLocalizedStringForLocalization(CFBundleRef bundle, CFStringRef key, CFStringRef value, CFStringRef tableName, CFStringRef localizationName) {
    CFStringRef result = NULL;
    CFDictionaryRef stringTable = NULL;
    
    if (!key) return (value ? (CFStringRef)CFRetain(value) : (CFStringRef)CFRetain(CFSTR("")));
    
    // Make sure to check the mixed localizations key early -- if the main bundle has not yet been cached, then we need to create the cache of the Info.plist before we start asking for resources (11172381)
    (void)CFBundleAllowMixedLocalizations();
    
    if (!tableName || CFEqual(tableName, CFSTR(""))) tableName = _CFBundleDefaultStringTableName;
    
    __CFLock(&bundle->_lock);
    // Only consult the cache when a specific localization has not been requested. We only cache results for the preferred language as determined by normal bundle lookup rules.
    if (!localizationName && bundle->_stringTable) {
        stringTable = (CFDictionaryRef)CFDictionaryGetValue(bundle->_stringTable, tableName);
        if (stringTable) CFRetain(stringTable);
    }
    
    if (!stringTable) {
        // Go load the table. First, unlock so we don't hold the lock across file system access.
        __CFUnlock(&bundle->_lock);
        
        stringTable = CFBundleCopyLocalizedStringTableForLocalization(bundle, tableName, localizationName);
        
        if ((!CFStringHasSuffix(tableName, CFSTR(".nocache")) || !_CFExecutableLinkedOnOrAfter(CFSystemVersionLeopard)) && localizationName == NULL) {
            // Take lock again, because this we will unlock after getting the value out of the table.
            __CFLock(&bundle->_lock);
            if (!bundle->_stringTable) bundle->_stringTable = CFDictionaryCreateMutable(CFGetAllocator(bundle), 0, &kCFCopyStringDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
            
            // If another thread beat us to setting this tableName, then we'll just replace it here.
            CFDictionarySetValue(bundle->_stringTable, tableName, stringTable);
        } else {
            // Take lock again, because this we will unlock after getting the value out of the table.
            __CFLock(&bundle->_lock);
        }
    }
    
    result = (CFStringRef)CFDictionaryGetValue(stringTable, key);
    if (result && CFGetTypeID(result) != CFStringGetTypeID()) result = NULL;
    if (result) {
        CFRetain(result);
    }
    
    __CFUnlock(&bundle->_lock);
    CFRelease(stringTable);
    
    if (!result) {
        if (!value) {
            result = (CFStringRef)CFRetain(key);
        } else if (CFEqual(value, CFSTR(""))) {
            result = (CFStringRef)CFRetain(key);
        } else {
            result = (CFStringRef)CFRetain(value);
        }
        static Boolean capitalize = false;
        if (capitalize) {
            CFMutableStringRef capitalizedResult = CFStringCreateMutableCopy(kCFAllocatorSystemDefault, 0, result);
            CFLog(__kCFLogBundle, CFSTR("Localizable string \"%@\" not found in strings table \"%@\" of bundle %@."), key, tableName, bundle);
            CFStringUppercase(capitalizedResult, NULL);
            CFRelease(result);
            result = capitalizedResult;
        }
    }
    
    return result;
}

