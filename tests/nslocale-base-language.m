// Copyright (C) 2026 cristim and Lubos Dolezel
//
// +[NSLocale baseLanguageFromLanguage:] (a private selector; see the QUIRK note in NSLocale.m): the language
// tag without region, variants and extensions, with its script. Expected values were observed on macOS 26.7.3
// (probe vd-upstream/mac-probes/cristim/r3b/p145.m). MRC.
#import <Foundation/Foundation.h>
#include <stdio.h>
#define printf(...) fprintf(stderr, __VA_ARGS__)

@interface NSLocale (B13Base)
+ (NSString *)baseLanguageFromLanguage:(NSString *)language;
@end

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void expect(NSString *in, NSString *want) {
    NSString *got = [NSLocale baseLanguageFromLanguage:in];
    CHECK((got == nil && want == nil) || [got isEqual:want], "%s -> got %s, expected %s", [[in description] UTF8String],
          [[got description] UTF8String], [[want description] UTF8String]);
}

int main(void) {
    @autoreleasepool {
        CHECK([NSLocale respondsToSelector:@selector(baseLanguageFromLanguage:)], "selector missing");
        expect(@"kk", @"kk");
        expect(@"tt", @"tt");
        expect(@"en", @"en");
        expect(@"en-US", @"en");
        expect(@"en_US", @"en");
        expect(@"EN-us", @"en");
        expect(@"pt_BR", @"pt");
        expect(@"pt-PT", @"pt");
        expect(@"es-419", @"es");
        expect(@"nb-NO", @"nb");
        // the script is kept
        expect(@"zh-Hans", @"zh-Hans");
        expect(@"zh-Hans-CN", @"zh-Hans");
        expect(@"zh-Hant-HK", @"zh-Hant");
        expect(@"zh-Hant-TW", @"zh-Hant");
        expect(@"sr-Latn", @"sr-Latn");
        expect(@"sr-Latn-RS", @"sr-Latn");
        expect(@"az-Cyrl", @"az-Cyrl");
        expect(@"ZH-hANS", @"zh-Hans");
        // legacy codes are mapped when a region follows, and stay as they are alone
        expect(@"iw-IL", @"he");
        expect(@"no-NO", @"nb");
        expect(@"iw", @"iw");
        expect(@"no", @"no");
        // nothing to parse: returned as it is
        expect(@"", @"");
        expect(@"@@@", @"@@@");
        expect(nil, nil);
    }
    printf("%s fails=%d\n", fails ? "FAILED" : "PASSED", fails);
    return fails != 0;
}
