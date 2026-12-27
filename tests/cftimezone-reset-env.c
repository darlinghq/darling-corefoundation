// CFTimeZoneResetSystem() (and +[NSTimeZone resetSystemTimeZone]) picks up a TZ variable set after the process
// started. Black-box observation on macOS 26.7.3.
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;

static void expectZone(const char* zone)
{
	setenv("TZ", zone, 1);
	CFTimeZoneResetSystem();
	CFTimeZoneRef system = CFTimeZoneCopySystem();
	CFStringRef want = CFStringCreateWithCString(NULL, zone, kCFStringEncodingUTF8);
	Boolean ok = CFStringCompare(CFTimeZoneGetName(system), want, 0) == kCFCompareEqualTo;
	printf("%s TZ=%s\n", ok ? "PASS" : "FAIL", zone);
	failures += !ok;
	CFRelease(want);
	CFRelease(system);
}

int main(void)
{
	CFRelease(CFTimeZoneCopySystem());
	expectZone("Asia/Tokyo");
	expectZone("America/New_York");
	return failures != 0;
}
