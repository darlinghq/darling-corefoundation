// Guest test (exact-value checks, not smoke checks: each value was read on macOS): string constants that macOS exports from CoreFoundation and Darling's CoreFoundation did not define. Each name is
// found by its exported symbol, must come from the CoreFoundation image and hold the value observed on macOS 26.1 (read through
// dlsym there). Before the change the lookups fail (no symbol) and a program that read one faulted on the address the loader keeps
// for a missing export.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static const struct { const char *name, *value; } constants[] = {
    { "NSCalendarIdentifierBangla", "bangla" },
    { "NSCalendarIdentifierDangi", "dangi" },
    { "NSCalendarIdentifierGujarati", "gujarati" },
    { "NSCalendarIdentifierKannada", "kannada" },
    { "NSCalendarIdentifierMalayalam", "malayalam" },
    { "NSCalendarIdentifierMarathi", "marathi" },
    { "NSCalendarIdentifierOdia", "odia" },
    { "NSCalendarIdentifierTamil", "tamil" },
    { "NSCalendarIdentifierTelugu", "telugu" },
    { "NSCalendarIdentifierVietnamese", "vietnamese" },
    { "NSCalendarIdentifierVikram", "vikram" },
    { "NSLocaleMeasurementSystemMetric", "Metric" },
    { "NSLocaleMeasurementSystemUK", "U.K." },
    { "NSLocaleMeasurementSystemUS", "U.S." },
    { "NSLocaleTemperatureUnit", "kCFLocaleTemperatureUnitKey" },
    { "NSLocaleTemperatureUnitCelsius", "Celsius" },
    { "NSLocaleTemperatureUnitFahrenheit", "Fahrenheit" },
    { "kCFNotificationAnyName", "kCFNotificationAnyName" },
    { "kCFNotificationAnyObject", "kCFNotificationAnyObject" },
    { "kCFPreferencesDidChangeObject", "com.apple.CFPreferences" },
    { "_kCFStreamPropertyHTTPTrailer", "_kCFStreamPropertyHTTPTrailer" },
};

int main(void)
{
    int failures = 0;
    for (size_t i = 0; i < sizeof(constants) / sizeof(constants[0]); i++) {
        NSString *const *slot = (NSString *const *)dlsym(RTLD_DEFAULT, constants[i].name);
        Dl_info info;
        BOOL inImage = slot && dladdr(slot, &info) && info.dli_fname && strstr(info.dli_fname, "/CoreFoundation.framework/");
        BOOL ok = inImage && [*slot isKindOfClass:[NSString class]] && [*slot isEqualToString:[NSString stringWithUTF8String:constants[i].value]];
        if (!ok) {
            printf("FAIL %s (%s)\n", constants[i].name, !slot ? "no symbol" : !inImage ? "not from CoreFoundation" : "wrong value");
            failures++;
        }
    }
    printf("%s: %zu constants, %d failures\n", failures ? "FAIL" : "PASS", sizeof(constants) / sizeof(constants[0]), failures);
    return failures ? 1 : 0;
}
