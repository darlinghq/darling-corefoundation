/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

// _CFAppVersionCheckLessThan, the SPI with which a framework asks whether the
// running application is a given one, older than a given version. Its
// behaviour is that observed on macOS 26.7.3 and Mac OS X 10.14.4 (test:
// tests/CFAppVersionCheckLessThan.c); _CFAppVersionCheck and
// _CFAppVersionLessThan below are the plainer forms, as a black-box probe saw
// them on macOS 26.1 (test: tests/CFAppVersionCheck.c):
//  - the main bundle's identifier has to equal the one asked about, case and
//    all;
//  - the version is the leading decimal number of CFBundleShortVersionString
//    ("2.5.3" is 2.5), and an application without one, or whose string does
//    not start with a number, has version 0; CFBundleVersion is not read.
#include <CoreFoundation/CFBundle.h>
#include <CoreFoundation/CFString.h>
#include <stdlib.h>
#include <xlocale.h>

CF_EXPORT Boolean _CFAppVersionCheckLessThan(CFStringRef bundleID, int linkedOnAnOlderSystemThan, double versionNumberLessThan);
CF_EXPORT Boolean _CFAppVersionCheck(CFStringRef bundleID, void *secondArgument, int thirdArgument);
CF_EXPORT Boolean _CFAppVersionLessThan(CFStringRef bundleID, double versionNumberLessThan);

static double mainBundleShortVersion(CFBundleRef bundle)
{
    CFTypeRef value = CFBundleGetValueForInfoDictionaryKey(bundle, CFSTR("CFBundleShortVersionString"));
    if (value == NULL || CFGetTypeID(value) != CFStringGetTypeID())
        return 0;

    char text[64];
    if (!CFStringGetCString((CFStringRef) value, text, sizeof text, kCFStringEncodingUTF8))
        return 0;
    // The C locale: a version is written with a full stop wherever it runs.
    return strtod_l(text, NULL, LC_C_LOCALE);
}

// The main bundle when its identifier is bundleID, else NULL. The comparison
// is made with case, as observed for _CFAppVersionCheckLessThan; for the other
// two functions the case was not probed. A NULL bundleID is no
// application's: macOS 26.7.3 and 26.1 trap on it.
static CFBundleRef mainBundleWithIdentifier(CFStringRef bundleID)
{
    if (bundleID == NULL)
        return NULL;
    CFBundleRef bundle = CFBundleGetMainBundle();
    if (bundle == NULL)
        return NULL;
    CFStringRef identifier = CFBundleGetIdentifier(bundle);
    if (identifier == NULL || CFStringCompare(identifier, bundleID, 0) != kCFCompareEqualTo)
        return NULL;
    return bundle;
}

static Boolean mainBundleOlderThan(CFStringRef bundleID, double version)
{
    CFBundleRef bundle = mainBundleWithIdentifier(bundleID);
    return bundle != NULL && mainBundleShortVersion(bundle) < version;
}

Boolean _CFAppVersionCheckLessThan(CFStringRef bundleID, int linkedOnAnOlderSystemThan, double versionNumberLessThan)
{
    // QUIRK: only -1 (no SDK condition, the value callers pass) has been seen
    // to give true; 0, 1 and 100000 give false whatever the application and
    // version are, and what the argument compares against was not determined.
    // Evidence: black-box observation on macOS 26.7.3 and Mac OS X 10.14.4
    // (tier 2). Test: "quirk: a linked-on condition is never met" in
    // tests/CFAppVersionCheckLessThan.c.
    if (linkedOnAnOlderSystemThan != -1)
        return false;

    return mainBundleOlderThan(bundleID, versionNumberLessThan);
}

Boolean _CFAppVersionCheck(CFStringRef bundleID, void *secondArgument, int thirdArgument)
{
    // QUIRK: macOS 26.1 dereferences the second argument when the identifier
    // is the application's: -1, 1 and 100000 crashed it there, and only 0 was
    // passed on purpose with a true answer. Whether it reads or writes through
    // it is not known, so it is never touched here. The third argument gave the
    // same answer as 0 and -1 and is ignored.
    // Evidence: a black-box probe on macOS 26.1 (tier 2): _CFAppVersionCheck
    // with an int pair (0,0) and (0,-1) gave true for the application's own
    // identifier, (-1,0), (1,1) and (100000,0) crashed with it, and every pair
    // gave false for another identifier. Test: tests/CFAppVersionCheck.c.
    (void) secondArgument;
    (void) thirdArgument;
    return mainBundleWithIdentifier(bundleID) != NULL;
}

Boolean _CFAppVersionLessThan(CFStringRef bundleID, double versionNumberLessThan)
{
    // The sibling of _CFAppVersionCheckLessThan without the linked-on argument.
    // Evidence: the same probe: for the application's own identifier and
    // version 2.5.3, 0, 1 and 2.5 gave false and 2.51, 3 and 100 true; another
    // identifier gave false; the same answers whatever an int slot before the
    // version held (0, 1, -1, 100000).
    return mainBundleOlderThan(bundleID, versionNumberLessThan);
}
