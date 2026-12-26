// Journal and System Information call _CFCopySupplementalVersionDictionary. Without a supplemental update it is the
// dictionary of the system version, as on macOS 26.7.3.
// Build: clang supplemental-version-dictionary.c -framework CoreFoundation
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>

extern CFDictionaryRef _CFCopySystemVersionDictionary(void);
extern CFDictionaryRef _CFCopySupplementalVersionDictionary(void);

int main(void) {
    CFDictionaryRef system = _CFCopySystemVersionDictionary(), supplemental = _CFCopySupplementalVersionDictionary();
    int ok = system && supplemental && CFDictionaryContainsKey(supplemental, CFSTR("ProductVersion")) && CFEqual(system, supplemental);
    if (system) CFRelease(system);
    if (supplemental) CFRelease(supplemental);
    puts(ok ? "PASS" : "FAIL");
    return !ok;
}
