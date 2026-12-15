// Copyright (C) 2026 Lubos Dolezel
//
// Regression test: with no AppleLanguages preference CFLocaleCopyPreferredLanguages returns one language instead of an
// empty array. Clients such as the AppCenter SDK index [NSLocale preferredLanguages][0] and abort with NSRangeException
// otherwise. An explicit AppleLanguages, even an empty one, is returned as is (observed on macOS 26.1: an empty array
// in the argument domain gives an empty preferredLanguages).
// Build as a Darwin executable linked against CoreFoundation, then run inside Darling; see preferred-languages-fallback.md.

#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <string.h>

static int failures, skipped;

static void check(const char *label, int ok)
{
	printf("%s %s\n", ok ? "PASS" : "FAIL", label);
	failures += !ok;
}

static int elementIs(CFArrayRef langs, CFIndex idx, const char *want)
{
	char buf[64] = {0};
	CFStringRef str = CFArrayGetValueAtIndex(langs, idx);
	return CFStringGetCString(str, buf, sizeof(buf), kCFStringEncodingUTF8) && strcmp(buf, want) == 0;
}

int main(void)
{
	CFArrayRef langs;

	// Absent preference. A prefix whose global domain defines AppleLanguages cannot show this case.
	CFPreferencesSetAppValue(CFSTR("AppleLanguages"), NULL, kCFPreferencesCurrentApplication);
	CFPropertyListRef present = CFPreferencesCopyAppValue(CFSTR("AppleLanguages"), kCFPreferencesCurrentApplication);
	if (present) {
		CFRelease(present);
		printf("SKIPPED: a domain still defines AppleLanguages, so the absent case was not tested\n");
		skipped = 1;
	} else {
		langs = CFLocaleCopyPreferredLanguages();
		check("absent AppleLanguages gives at least one language", CFArrayGetCount(langs) >= 1);
		if (CFArrayGetCount(langs) >= 1) {
			CFStringRef first = CFArrayGetValueAtIndex(langs, 0);
			check("absent AppleLanguages gives a non-empty first element", CFStringGetLength(first) > 0);
		}
		CFRelease(langs);
	}

	const void *values[] = { CFSTR("fr-FR"), CFSTR("en") };
	CFArrayRef set = CFArrayCreate(NULL, values, 2, &kCFTypeArrayCallBacks);
	CFPreferencesSetAppValue(CFSTR("AppleLanguages"), set, kCFPreferencesCurrentApplication);
	CFRelease(set);
	langs = CFLocaleCopyPreferredLanguages();
	check("set AppleLanguages (fr-FR, en) is returned unchanged",
		CFArrayGetCount(langs) == 2 && elementIs(langs, 0, "fr-FR") && elementIs(langs, 1, "en"));
	CFRelease(langs);

	CFArrayRef empty = CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);
	CFPreferencesSetAppValue(CFSTR("AppleLanguages"), empty, kCFPreferencesCurrentApplication);
	CFRelease(empty);
	langs = CFLocaleCopyPreferredLanguages();
	check("explicit empty AppleLanguages stays empty, as on macOS", CFArrayGetCount(langs) == 0);
	CFRelease(langs);

	CFPreferencesSetAppValue(CFSTR("AppleLanguages"), NULL, kCFPreferencesCurrentApplication);
	printf(failures ? "FAILED\n" : skipped ? "SKIPPED\n" : "PASSED\n");
	return failures != 0 || skipped;
}
