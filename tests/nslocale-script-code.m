// CFLAGS: -framework Foundation
//
// +[NSLocale scriptCodeFromLanguage:] (a private selector; see the QUIRK note in NSLocale.m, which lists the inputs
// whose values were observed on macOS 26.7.3; the others are derived). MRC.
#import <Foundation/Foundation.h>
#include <stdio.h>
#define printf(...) fprintf(stderr, __VA_ARGS__)

@interface NSLocale (ScriptCode)
+ (NSString *)scriptCodeFromLanguage:(NSString *)language;
@end

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void expect(NSString *in, NSString *want) {
    NSString *got = [NSLocale scriptCodeFromLanguage:in];
    CHECK((got == nil && want == nil) || [got isEqual:want], "%s -> got %s, expected %s", [[in description] UTF8String],
          [[got description] UTF8String], [[want description] UTF8String]);
}

int main(void) {
    @autoreleasepool {
        if (![NSLocale respondsToSelector:@selector(scriptCodeFromLanguage:)]) {
            printf("FAILED selector missing\n");
            return 1;
        }
        // the likely script of the language
        expect(@"en", @"Latn");
        expect(@"en-US", @"Latn");
        expect(@"de_DE", @"Latn");
        expect(@"ru", @"Cyrl");
        expect(@"ar", @"Arab");
        expect(@"he", @"Hebr");
        expect(@"iw", @"Hebr");
        expect(@"ja", @"Jpan");
        expect(@"ko", @"Kore");
        // the region changes it
        expect(@"zh", @"Hans");
        expect(@"zh-TW", @"Hant");
        expect(@"zh_CN", @"Hans");
        // a script in the identifier wins
        expect(@"zh-Hans", @"Hans");
        expect(@"zh-Hant-CN", @"Hant");
        expect(@"sr", @"Cyrl");
        expect(@"sr-Latn", @"Latn");
        expect(@"sr_Latn_RS", @"Latn");
        // also where the script is the language's default, or not
        expect(@"uz-Cyrl", @"Cyrl");
        expect(@"uz_Cyrl_UZ", @"Cyrl");
        expect(@"shi-Latn", @"Latn");
        expect(@"swc-Latn", @"Latn");
        expect(@"en@calendar=buddhist", @"Latn");
        // without a language: the likely subtags of und
        expect(@"und", @"Latn");
        expect(@"@@@", @"Latn");
        expect(@"und_TW", @"Hant");
        // nothing, or a language without a known script
        expect(nil, nil);
        expect(@"English", nil);
        expect(@"", nil);
        expect(@"qqq", nil);
        expect(@"\u00e9\u00e9", nil);
    }
    printf("%s fails=%d\n", fails ? "FAILED" : "PASSED", fails);
    return fails != 0;
}
