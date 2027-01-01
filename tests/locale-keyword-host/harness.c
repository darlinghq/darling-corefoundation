// SPDX-License-Identifier: GPL-3.0-or-later
// Host test: a locale keyword value or variant that fills ICU's output buffer exactly has no terminator.
// run.sh extracts the functions that read one from CFLocaleIdentifier.c and CFLocale.c.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unicode/uenum.h>
#include <unicode/uloc.h>

#define DEPLOYMENT_TARGET_LINUX 1
#define ULOC_KEYWORD_SEPARATOR '@'
#define ULOC_KEYWORD_AND_VALUES_CAPACITY 100
#define kLocaleIdentifierCStringMax (ULOC_FULLNAME_CAPACITY + ULOC_KEYWORD_AND_VALUES_CAPACITY)

typedef const char *CFStringRef;
typedef const void *CFTypeRef, *CFAllocatorRef;
typedef long CFIndex;
typedef uint8_t UInt8;
struct dict { int count; const char *keys[8], *values[8]; };
typedef struct dict *CFMutableDictionaryRef, *CFDictionaryRef;
typedef const struct locale { CFStringRef _identifier; } *CFLocaleRef;

#define kCFStringEncodingASCII 0x600
#define kCFAllocatorSystemDefault NULL
#define kCFLocaleLanguageCodeKey "language"
#define kCFLocaleScriptCodeKey "script"
#define kCFLocaleCountryCodeKey "country"
#define kCFLocaleVariantCodeKey "variant"
static const int kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks;
#define CFRangeMake(location, length) 0, (length)

static CFStringRef CFStringCreateWithCString(CFAllocatorRef a, const char *s, int e) { return strdup(s); }
static CFStringRef CFStringCreateWithBytes(CFAllocatorRef a, const UInt8 *s, CFIndex n, int e, bool x) { return strndup((const char *)s, n); }
static CFIndex CFStringGetLength(CFStringRef s) { return strlen(s); }
static void CFStringGetBytes(CFStringRef s, int loc, CFIndex n, int e, UInt8 loss, bool x, unsigned char *out, CFIndex cap, CFIndex *used) {
    *used = n < cap ? n : cap;
    memcpy(out, s, *used);
}
static bool CFStringGetCString(CFStringRef s, char *out, CFIndex cap, int e) {
    if ((CFIndex)strlen(s) >= cap) return false;
    strcpy(out, s);
    return true;
}
// Nothing is freed: the results are read after the calls, and run.sh turns leak detection off.
static void CFRelease(const void *p) {}
static CFMutableDictionaryRef CFDictionaryCreateMutable(CFAllocatorRef a, CFIndex n, const void *k, const void *v) { return calloc(1, sizeof(struct dict)); }
static void CFDictionaryAddValue(CFMutableDictionaryRef d, const char *k, const char *v) { d->keys[d->count] = k; d->values[d->count++] = v; }
static CFDictionaryRef CFDictionaryCreateCopy(CFAllocatorRef a, CFDictionaryRef d) { return d; }

typedef unsigned char Boolean;
typedef int16_t LangCode, RegionCode, ScriptCode;
typedef uint32_t CFStringEncoding;
typedef struct { const char *locale; LangCode langCode; RegionCode regCode; CFStringEncoding encoding; } LocaleToLegacyCodes;
static const LocaleToLegacyCodes localeToLegacyCodes[] = { { "en", 0, 0, 0 } };
#define kNumLocaleToLegacyCodes 1
static CFStringRef CFLocaleCreateCanonicalLocaleIdentifierFromString(CFAllocatorRef a, CFStringRef s) { return strdup(s); }

// ASan does not see into libc's strlcat; strlen it does
static size_t checked_strlcat(char *to, const char *from, size_t size) {
    size_t used = strlen(to), more = strlen(from);
    if (used + 1 < size) snprintf(to + used, size - used, "%s", from);
    return used + more;
}
#undef strlcat
#define strlcat checked_strlcat

#include "body.inc"

int main(void) {
    int fails = 0;
    // 95, 96, 97: around ULOC_KEYWORDS_CAPACITY; 99, 100, 101: around ULOC_KEYWORD_AND_VALUES_CAPACITY
    const int lengths[] = { 95, 96, 97, 99, 100, 101 };
    for (size_t i = 0; i < sizeof(lengths) / sizeof(lengths[0]); i++) {
        int n = lengths[i];
        char value[128], identifier[160], keywords[160], out[160] = "en";
        memset(value, 'a', n);
        value[n] = 0;
        snprintf(identifier, sizeof(identifier), "en@collation=%s", value);

        // canonicalization keeps a value of up to 96 characters, and drops a longer one
        snprintf(keywords, sizeof(keywords), "@collation=%s", value);
        _AppendKeyValueString(out, sizeof(out), keywords);
        if (strcmp(out, n <= 96 ? identifier : "en") != 0) {
            printf("FAIL canonicalize %d: %s\n", n, out);
            fails++;
        }

        // the other two keep up to 100
        const char *got = NULL;
        CFDictionaryRef components = CFLocaleCreateComponentsFromLocaleIdentifier(NULL, identifier);
        for (int j = 0; j < components->count; j++) {
            if (strcmp(components->keys[j], "collation") == 0) got = components->values[j];
        }
        if (n <= 100 ? got == NULL || strcmp(got, value) != 0 : got != NULL) {
            printf("FAIL components %d: %s\n", n, got ? got : "(none)");
            fails++;
        }

        struct locale locale = { identifier };
        CFTypeRef copied = NULL;
        bool found = __CFLocaleCopyICUKeyword(&locale, false, &copied, NULL, "collation");
        if (found != (n <= 100) || (found && strcmp(copied, value) != 0)) {
            printf("FAIL keyword %d\n", n);
            fails++;
        }
    }
    // a variant of exactly ULOC_FULLNAME_CAPACITY characters, with no script or region before it
    char variant[200] = "en__";
    for (int i = 4; i < 4 + ULOC_FULLNAME_CAPACITY; i++) variant[i] = i % 9 == 3 ? '_' : 'A';
    LangCode language = -1;
    if (!CFLocaleGetLanguageRegionEncodingForLocaleIdentifier(variant, &language, NULL, NULL, NULL) || language != 0) {
        printf("FAIL variant\n");
        fails++;
    }
    printf("%s fails=%d\n", fails ? "FAILED" : "PASSED", fails);
    return fails != 0;
}
