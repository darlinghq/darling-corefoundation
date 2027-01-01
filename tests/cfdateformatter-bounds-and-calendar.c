// CFDateFormatter: AM/PM stripping, user preferences across resets and calendar changes, argument bounds.
#include <CoreFoundation/CoreFoundation.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

extern const CFStringRef kCFDateFormatterUsesCharacterDirection;
extern CFLocaleRef _CFLocaleCopyAsIfCurrentWithOverrides(CFStringRef name, CFDictionaryRef overrides);

static int failures = 0;

#define CHECK(cond, ...) do { \
    int _ok = !!(cond); \
    printf("%s: ", _ok ? "PASS" : "FAIL"); \
    if (!_ok) failures++; \
    printf(__VA_ARGS__); \
    printf("\n"); \
} while (0)

static int runGuarded(int (*fn)(void), int timeoutMs)
{
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) _exit(fn() ? 0 : 1);
    int status = 0, waited = 0;
    while (waited < timeoutMs) {
        pid_t r = waitpid(pid, &status, WNOHANG);
        if (r == pid) {
            if (WIFEXITED(status)) return WEXITSTATUS(status) == 0 ? 1 : 0;
            return -2;
        }
        usleep(10000);
        waited += 10;
    }
    kill(pid, SIGKILL);
    waitpid(pid, &status, 0);
    return -3;
}

static const char *utf8(CFStringRef s, char *buf, size_t size)
{
    if (!s || !CFStringGetCString(s, buf, size, kCFStringEncodingUTF8)) buf[0] = '\0';
    return buf;
}

static int testNullTemplate(void)
{
    CFLocaleRef loc = CFLocaleCreate(kCFAllocatorDefault, CFSTR("en_US"));
    CFStringRef s = CFDateFormatterCreateDateFormatFromTemplate(kCFAllocatorDefault, NULL, 0, loc);
    CFRelease(loc);
    return s == NULL;
}

// The buffer goes on past the string's end, so an unchecked range parses a whole date.
static void testOutOfBoundsRange(void)
{
    static const UniChar chars[] = { '2', '0', '2', '5', '-', '0', '1', '-', '1', '5' };
    CFStringRef string = CFStringCreateWithCharactersNoCopy(kCFAllocatorDefault, chars, 5, kCFAllocatorNull);
    CFLocaleRef loc = CFLocaleCreate(kCFAllocatorDefault, CFSTR("en_US_POSIX"));
    CFDateFormatterRef fmt = CFDateFormatterCreate(kCFAllocatorDefault, loc, kCFDateFormatterNoStyle, kCFDateFormatterNoStyle);
    CFDateFormatterSetFormat(fmt, CFSTR("yyyy-MM-dd"));
    CFRange range = CFRangeMake(0, 10);
    CFAbsoluteTime at = 0.0;
    Boolean parsed = CFDateFormatterGetAbsoluteTimeFromString(fmt, string, &range, &at);
    CHECK(!parsed, "hardening: an out-of-range rangep gives false (parsed=%d)", parsed);
    CFRelease(fmt);
    CFRelease(loc);
    CFRelease(string);
}

// ICU's ee pattern is "a 'ga' h:mm": a leading day period and a literal containing 'a'.
static void testStripKeepsQuotedLiteral(void)
{
    char buf[64];
    CFLocaleRef loc = CFLocaleCreate(kCFAllocatorDefault, CFSTR("ee"));
    CFStringRef pattern = CFDateFormatterCreateDateFormatFromTemplate(kCFAllocatorDefault, CFSTR("Jmm"), 0, loc);
    CHECK(pattern && CFEqual(pattern, CFSTR("'ga' h:mm")),
          "ee Jmm keeps the literal 'ga': got \"%s\"", utf8(pattern, buf, sizeof(buf)));
    if (pattern) CFRelease(pattern);
    CFRelease(loc);
}

// ICU separates en_US's day period with U+202F.
static void testStripRemovesNarrowSpace(void)
{
    char buf[64];
    CFLocaleRef loc = CFLocaleCreate(kCFAllocatorDefault, CFSTR("en_US"));
    CFStringRef pattern = CFDateFormatterCreateDateFormatFromTemplate(kCFAllocatorDefault, CFSTR("Jmm"), 0, loc);
    CHECK(pattern && CFEqual(pattern, CFSTR("h:mm")),
          "en_US Jmm leaves no space behind: got \"%s\"", utf8(pattern, buf, sizeof(buf)));
    if (pattern) CFRelease(pattern);
    CFRelease(loc);
}

// As measured on macOS 26.7.3, the spaces on both sides of the day period go with it.
static void testStripDropsBothSpaces(void)
{
    static const struct { CFStringRef locale, tmplate, part; } cases[] = {
        { CFSTR("en_US"), CFSTR("Jmmz"), CFSTR("h:mmz") },
        { CFSTR("en_US"), CFSTR("Jmmssz"), CFSTR("h:mm:ssz") },
        { CFSTR("zh_Hans_HK"), CFSTR("yMdJmm"), CFSTR("yh:mm") },
        { CFSTR("ko_KR"), CFSTR("yMdJmm"), CFSTR("d.h:mm") },
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        char name[64], tmpl[64], buf[64];
        CFLocaleRef loc = CFLocaleCreate(kCFAllocatorDefault, cases[i].locale);
        CFStringRef pattern = CFDateFormatterCreateDateFormatFromTemplate(kCFAllocatorDefault, cases[i].tmplate, 0, loc);
        CHECK(pattern && CFStringFind(pattern, cases[i].part, 0).location != kCFNotFound,
              "%s %s drops the spaces around the day period: got \"%s\"", utf8(cases[i].locale, name, sizeof(name)),
              utf8(cases[i].tmplate, tmpl, sizeof(tmpl)), utf8(pattern, buf, sizeof(buf)));
        if (pattern) CFRelease(pattern);
        CFRelease(loc);
    }
}

static CFDictionaryRef createPrefs(CFArrayRef months)
{
    const void *symbolKeys[] = { CFSTR("1") };  // UDAT_MONTHS
    const void *symbolValues[] = { months };
    CFDictionaryRef symbols = CFDictionaryCreate(kCFAllocatorDefault, symbolKeys, symbolValues, 1,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    const void *keys[] = { CFSTR("AppleICUForce24HourTime"), CFSTR("AppleICUDateTimeSymbols") };
    const void *values[] = { kCFBooleanTrue, symbols };
    CFDictionaryRef prefs = CFDictionaryCreate(kCFAllocatorDefault, keys, values, 2,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFRelease(symbols);
    return prefs;
}

static void checkPrefsApplied(CFDateFormatterRef fmt, const char *when)
{
    char buf[64];
    CFStringRef format = CFDateFormatterGetFormat(fmt);
    CHECK(format && CFStringFind(format, CFSTR("H"), 0).location != kCFNotFound,
          "24 hour preference %s: format \"%s\"", when, utf8(format, buf, sizeof(buf)));
    CFArrayRef months = (CFArrayRef)CFDateFormatterCopyProperty(fmt, kCFDateFormatterMonthSymbols);
    CFStringRef first = months && CFArrayGetCount(months) ? (CFStringRef)CFArrayGetValueAtIndex(months, 0) : NULL;
    CHECK(first && CFEqual(first, CFSTR("m1")),
          "month symbol preference %s: \"%s\"", when, utf8(first, buf, sizeof(buf)));
    if (months) CFRelease(months);
}

static void testPreferences(void)
{
    CFMutableArrayRef months = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
    for (int i = 1; i <= 12; i++) {
        CFStringRef name = CFStringCreateWithFormat(kCFAllocatorDefault, NULL, CFSTR("m%d"), i);
        CFArrayAppendValue(months, name);
        CFRelease(name);
    }
    CFDictionaryRef prefs = createPrefs(months);
    CFLocaleRef loc = _CFLocaleCopyAsIfCurrentWithOverrides(CFSTR("en_US"), prefs);
    CFDateFormatterRef fmt = CFDateFormatterCreate(kCFAllocatorDefault, loc, kCFDateFormatterNoStyle, kCFDateFormatterShortStyle);
    checkPrefsApplied(fmt, "at creation");

    CFIndex before = CFGetRetainCount(months);
    for (int i = 0; i < 10; i++) {
        CFDateFormatterSetProperty(fmt, kCFDateFormatterIsLenient, (i & 1) ? kCFBooleanTrue : kCFBooleanFalse);
    }
    CFIndex after = CFGetRetainCount(months);
    CHECK(after == before, "resets do not leak preference values (retain count %ld -> %ld)", (long)before, (long)after);

    // Passes without the leak fix too: guards the release of the old values against locales without preferences.
    CFDateFormatterSetProperty(fmt, kCFDateFormatterCalendarName, kCFGregorianCalendar);
    checkPrefsApplied(fmt, "after setting the calendar identifier");
    CFCalendarRef calendar = CFCalendarCreateWithIdentifier(kCFAllocatorDefault, kCFGregorianCalendar);
    CFDateFormatterSetProperty(fmt, kCFDateFormatterCalendar, calendar);
    checkPrefsApplied(fmt, "after setting the calendar");

    CFRelease(calendar);
    CFRelease(fmt);
    CFRelease(loc);
    CFRelease(prefs);
    CFRelease(months);
}

// Plain regression checks: these pass with and without the fixes.
static void testRegressions(void)
{
    char buf[64];
    CFLocaleRef loc = CFLocaleCreate(kCFAllocatorDefault, CFSTR("en_US_POSIX"));
    CFTimeZoneRef gmt = CFTimeZoneCreateWithTimeIntervalFromGMT(kCFAllocatorDefault, 0);
    CFDateFormatterRef fmt = CFDateFormatterCreate(kCFAllocatorDefault, loc, kCFDateFormatterNoStyle, kCFDateFormatterNoStyle);
    CFDateFormatterSetProperty(fmt, kCFDateFormatterTimeZone, gmt);

    CFMutableStringRef am = CFStringCreateMutable(kCFAllocatorDefault, 0);
    CFStringAppend(am, CFSTR("vorm."));
    CFDateFormatterSetProperty(fmt, kCFDateFormatterAMSymbol, am);
    CFStringRef gotAM = (CFStringRef)CFDateFormatterCopyProperty(fmt, kCFDateFormatterAMSymbol);
    CHECK(gotAM && CFEqual(gotAM, am), "AM symbol round-trip: \"%s\"", utf8(gotAM, buf, sizeof(buf)));
    if (gotAM) CFRelease(gotAM);
    CFRelease(am);

    // Longer than the formatter's 768 character buffers.
    CFMutableStringRef longPattern = CFStringCreateMutable(kCFAllocatorDefault, 0);
    CFStringAppend(longPattern, CFSTR("'"));
    for (int i = 0; i < 800; i++) CFStringAppend(longPattern, CFSTR("A"));
    CFStringAppend(longPattern, CFSTR("'yyyy"));
    CFDateFormatterSetFormat(fmt, longPattern);
    CFStringRef out = CFDateFormatterCreateStringWithAbsoluteTime(kCFAllocatorDefault, fmt, 0.0);
    CHECK(out && CFStringGetLength(out) == 804, "long formatted date (len=%ld)", out ? (long)CFStringGetLength(out) : -1L);
    if (out) CFRelease(out);

    CFLocaleRef arabic = CFLocaleCreate(kCFAllocatorDefault, CFSTR("ar_SA"));
    CFDateFormatterRef rtl = CFDateFormatterCreate(kCFAllocatorDefault, arabic, kCFDateFormatterNoStyle, kCFDateFormatterNoStyle);
    CFDateFormatterSetProperty(rtl, kCFDateFormatterUsesCharacterDirection, kCFBooleanTrue);
    CFDateFormatterSetFormat(rtl, longPattern);
    out = CFDateFormatterCreateStringWithAbsoluteTime(kCFAllocatorDefault, rtl, 0.0);
    CHECK(out && CFStringGetLength(out) == 805 && CFStringGetCharacterAtIndex(out, 0) == 0x200F,
          "long right-to-left date is prefixed with U+200F (len=%ld)", out ? (long)CFStringGetLength(out) : -1L);
    if (out) CFRelease(out);

    CFRelease(rtl);
    CFRelease(arabic);
    CFRelease(longPattern);
    CFRelease(fmt);
    CFRelease(gmt);
    CFRelease(loc);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    // Darling hardening, not documented macOS behaviour: NULL template and out-of-range rangep.
    int rc = runGuarded(testNullTemplate, 10000);
    CHECK(rc == 1, "hardening: a NULL template gives NULL (rc=%d)", rc);
    testOutOfBoundsRange();

    testStripKeepsQuotedLiteral();
    testStripRemovesNarrowSpace();
    testStripDropsBothSpaces();
    testPreferences();
    testRegressions();

    printf("%s (%d failures)\n", failures ? "FAILED" : "ALL PASSED", failures);
    return failures ? 1 : 0;
}
