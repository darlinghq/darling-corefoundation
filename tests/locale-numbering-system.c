// _CFLocaleCopyNumberingSystemForLocaleIdentifier: values as measured on macOS 26.7.3. The test also passes on macOS.
// Build: clang locale-numbering-system.c -framework CoreFoundation
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <string.h>

extern CFStringRef _CFLocaleCopyNumberingSystemForLocaleIdentifier(CFStringRef);

static const struct { const char *locale, *system; } cases[] = {
    {"ar_SA", "arab"},
    {"ar_AE", "latn"},
    {"ar_MA", "latn"},
    {"ar_IQ", "arab"},
    {"fa", "arabext"},
    {"fa_AF", "arabext"},
    {"ps", "arabext"},
    {"ur", "latn"},
    {"ur_IN", "latn"},
    {"ks", "arabext"},
    {"mr_IN", "latn"},
    {"ne", "deva"},
    {"ne_NP", "deva"},
    {"bn", "latn"},
    {"bn_BD", "latn"},
    {"as", "beng"},
    {"my", "mymr"},
    {"my_MM", "mymr"},
    {"dz", "tibt"},
    {"ckb", "arab"},
    {"sat", "olck"},
    {"mni", "beng"},
    {"th_TH", "latn"},
    {"zh_CN", "latn"},
    {"ja_JP", "latn"},
    {"ta_IN", "latn"},
    {"en_US@numbers=native", "native"},
    {"ar@numbers=arab", "arab"},
    {"en@numbers=traditional", "traditional"},
    {"en@numbers=finance", "finance"},
    {"en@numbers=bogus", "bogus"},
    {"zh@numbers=hans", "hans"},
    {"zh@numbers=native", "native"},
    {"en-US-u-nu-deva", "deva"},
    {"ar-EG", "arab"},
    {"xx_YY", "latn"},
};

int main(void) {
    int failures = 0;
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        char found[64] = "nothing";
        CFStringRef locale = CFStringCreateWithCString(NULL, cases[i].locale, kCFStringEncodingUTF8);
        CFStringRef system = _CFLocaleCopyNumberingSystemForLocaleIdentifier(locale);
        if (system) {
            CFStringGetCString(system, found, sizeof(found), kCFStringEncodingUTF8);
            CFRelease(system);
        }
        CFRelease(locale);
        if (strcmp(found, cases[i].system) != 0) {
            printf("FAIL %s has %s, not %s\n", cases[i].locale, found, cases[i].system);
            failures++;
        }
    }
    CFStringRef current = _CFLocaleCopyNumberingSystemForLocaleIdentifier(NULL);
    if (current == NULL) {
        printf("FAIL no system without a locale\n");
        failures++;
    } else {
        CFRelease(current);
    }

    // Not measured: a name that fills ICU's buffer must not be read past its end.
    char text[128] = "en@numbers=";
    memset(text + strlen(text), 'a', 96);
    CFStringRef locale = CFStringCreateWithCString(NULL, text, kCFStringEncodingUTF8);
    CFStringRef system = _CFLocaleCopyNumberingSystemForLocaleIdentifier(locale);
    if (system != NULL) {
        if (CFStringGetLength(system) > 96) {
            printf("FAIL the long name has %ld characters\n", (long)CFStringGetLength(system));
            failures++;
        }
        CFRelease(system);
    }
    CFRelease(locale);

    if (failures == 0)
        printf("PASS\n");
    return failures != 0;
}
