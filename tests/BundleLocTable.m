#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

CF_EXPORT CFStringRef CFBundleCopyLocalizedStringForLocalization(CFBundleRef, CFStringRef, CFStringRef, CFStringRef, CFStringRef);
CF_EXPORT CFDictionaryRef CFBundleCopyLocalizedStringTableForLocalization(CFBundleRef, CFStringRef, CFStringRef);

static int failures;

static void expect(const char *label, NSString *actual, NSString *expected) {
    BOOL ok = [actual isKindOfClass:[NSString class]] && [actual isEqualToString:expected];
    printf("%s %s: got \"%s\"\n", ok ? "PASS" : "FAIL", label, [[actual description] UTF8String]);
    failures += !ok;
}

static void writePlist(id plist, NSString *path, NSPropertyListFormat format) {
    NSError *error = nil;
    NSData *data = [NSPropertyListSerialization dataWithPropertyList:plist format:format options:0 error:&error];
    if (![data writeToFile:path options:0 error:&error]) {
        printf("cannot write %s: %s\n", [path UTF8String], [[error description] UTF8String]);
        exit(2);
    }
}

int main(void) {
    @autoreleasepool {
        char temp[] = "/tmp/darling-loctable-XXXXXX";
        if (!mkdtemp(temp)) return 2;
        NSString *root = [NSString stringWithUTF8String:temp];
        NSString *bundlePath = [root stringByAppendingPathComponent:@"LocTable.bundle"];
        NSString *resources = [bundlePath stringByAppendingPathComponent:@"Contents/Resources"];
        // mkdir(2) rather than NSFileManager: VibeDarling/darling#860 breaks intermediate directory creation.
        for (NSString *dir in @[@"LocTable.bundle", @"LocTable.bundle/Contents", @"LocTable.bundle/Contents/Resources",
                                @"LocTable.bundle/Contents/Resources/en.lproj", @"LocTable.bundle/Contents/Resources/de.lproj"])
            if (mkdir([[root stringByAppendingPathComponent:dir] fileSystemRepresentation], 0700) != 0) return 2;

        writePlist(@{@"CFBundleIdentifier": @"org.darlinghq.loctable-test", @"CFBundleDevelopmentRegion": @"en"},
                   [bundlePath stringByAppendingPathComponent:@"Contents/Info.plist"], NSPropertyListXMLFormat_v1_0);
        writePlist(@{@"LocProvenance": @{},
                     @"en": @{@"GREETING": @"Hello", @"PLURAL": @{@"NSStringLocalizedFormatKey": @"%#@n@"},
                              @"STYLES %lld": @{@"NSStringLocalizedFormatKey": @"%#@style@",
                                                @"style": @{@"NSStringFormatSpecTypeKey": @"NSStringPluralRuleType", @"NSStringFormatValueTypeKey": @"lld",
                                                            @"one": @"%lld style", @"other": @"%lld styles"}}},
                     @"de": @{@"GREETING": @"Hallo"}},
                   [resources stringByAppendingPathComponent:@"Localizable.loctable"], NSPropertyListBinaryFormat_v1_0);
        writePlist(@{@"en": @{@"SOURCE": @"loctable"}},
                   [resources stringByAppendingPathComponent:@"Other.loctable"], NSPropertyListBinaryFormat_v1_0);
        writePlist(@{@"SOURCE": @{@"NSStringLocalizedFormatKey": @"stringsdict"}, @"ONLY": @{@"NSStringLocalizedFormatKey": @"stringsdict"}},
                   [resources stringByAppendingPathComponent:@"en.lproj/Both.stringsdict"], NSPropertyListXMLFormat_v1_0);
        writePlist(@{@"en": @{@"SOURCE": @"loctable", @"OTHER": @"loctable"}},
                   [resources stringByAppendingPathComponent:@"Both.loctable"], NSPropertyListBinaryFormat_v1_0);
        [@"\"SOURCE\" = \"strings\";\n" writeToFile:[resources stringByAppendingPathComponent:@"en.lproj/Other.strings"]
                                           atomically:NO encoding:NSUTF8StringEncoding error:NULL];

        CFURLRef url = (CFURLRef)[NSURL fileURLWithPath:bundlePath];
        CFBundleRef bundle = CFBundleCreate(NULL, url);
        if (!bundle) return 2;

        expect("preferred localization", [(NSString *)CFBundleCopyLocalizedString(bundle, CFSTR("GREETING"), NULL, NULL) autorelease], @"Hello");
        expect("explicit localization", [(NSString *)CFBundleCopyLocalizedStringForLocalization(bundle, CFSTR("GREETING"), NULL, NULL, CFSTR("de")) autorelease], @"Hallo");
        expect("missing key returns value", [(NSString *)CFBundleCopyLocalizedString(bundle, CFSTR("MISSING"), CFSTR("fallback"), NULL) autorelease], @"fallback");
        expect("plural entry returns its format", [(NSString *)CFBundleCopyLocalizedString(bundle, CFSTR("PLURAL"), NULL, NULL) autorelease], @"%#@n@");
        NSString *styles = [[NSBundle bundleWithPath:bundlePath] localizedStringForKey:@"STYLES %lld" value:nil table:nil];
        expect("plural entry, one", [NSString localizedStringWithFormat:styles, 1LL], @"1 style");
        expect("plural entry, other", [NSString localizedStringWithFormat:styles, 4LL], @"4 styles");
        // QUIRK (see CFBundleCopyLocalizedStringTableForLocalization): .loctable wins over .strings.
        expect("quirk: .loctable takes precedence over .strings", [(NSString *)CFBundleCopyLocalizedString(bundle, CFSTR("SOURCE"), NULL, CFSTR("Other")) autorelease], @"loctable");
        expect(".stringsdict takes precedence over .loctable", [(NSString *)CFBundleCopyLocalizedString(bundle, CFSTR("SOURCE"), NULL, CFSTR("Both")) autorelease], @"stringsdict");
        expect("entry only in the .stringsdict", [(NSString *)CFBundleCopyLocalizedString(bundle, CFSTR("ONLY"), NULL, CFSTR("Both")) autorelease], @"stringsdict");
        expect(".loctable beside a .stringsdict", [(NSString *)CFBundleCopyLocalizedString(bundle, CFSTR("OTHER"), NULL, CFSTR("Both")) autorelease], @"loctable");
        expect("NSBundle lookup", [[NSBundle bundleWithPath:bundlePath] localizedStringForKey:@"GREETING" value:nil table:nil], @"Hello");
        expect("table loader, NULL name", [(NSDictionary *)CFBundleCopyLocalizedStringTableForLocalization(bundle, NULL, CFSTR("de")) autorelease][@"GREETING"], @"Hallo");

        NSDictionary *none = [(NSDictionary *)CFBundleCopyLocalizedStringTableForLocalization(bundle, CFSTR("NoSuchTable"), CFSTR("en")) autorelease];
        expect("quirk: missing table is an empty dictionary", [none isKindOfClass:[NSDictionary class]] && none.count == 0 ? @"empty" : @"other", @"empty");
        NSDictionary *nofr = [(NSDictionary *)CFBundleCopyLocalizedStringTableForLocalization(bundle, CFSTR("Localizable"), CFSTR("fr")) autorelease];
        expect("missing localization is an empty dictionary", [nofr isKindOfClass:[NSDictionary class]] && nofr.count == 0 ? @"empty" : @"other", @"empty");

        // A .stringsdict that only has the development language, for a user who prefers one that the .loctable has.
        NSString *regionPath = [root stringByAppendingPathComponent:@"Region.bundle"];
        for (NSString *dir in @[@"", @"Contents", @"Contents/Resources", @"Contents/Resources/en.lproj", @"Contents/Resources/fr.lproj"])
            if (mkdir([[regionPath stringByAppendingPathComponent:dir] fileSystemRepresentation], 0700) != 0) return 2;
        writePlist(@{@"CFBundleIdentifier": @"org.darlinghq.loctable-region-test", @"CFBundleDevelopmentRegion": @"fr"},
                   [regionPath stringByAppendingPathComponent:@"Contents/Info.plist"], NSPropertyListXMLFormat_v1_0);
        writePlist(@{@"en": @{@"SOURCE": @"loctable en"}, @"fr": @{@"SOURCE": @"loctable fr"}},
                   [regionPath stringByAppendingPathComponent:@"Contents/Resources/Both.loctable"], NSPropertyListBinaryFormat_v1_0);
        writePlist(@{@"SOURCE": @{@"NSStringLocalizedFormatKey": @"stringsdict fr"}, @"ONLY": @{@"NSStringLocalizedFormatKey": @"stringsdict fr"}},
                   [regionPath stringByAppendingPathComponent:@"Contents/Resources/fr.lproj/Both.stringsdict"], NSPropertyListXMLFormat_v1_0);
        NSBundle *region = [NSBundle bundleWithPath:regionPath];
        expect(".stringsdict in another language than the .loctable", [region localizedStringForKey:@"SOURCE" value:nil table:@"Both"], @"loctable en");
        expect("entry only in that .stringsdict", [region localizedStringForKey:@"ONLY" value:nil table:@"Both"], @"ONLY");

        CFRelease(bundle);
        [[NSFileManager defaultManager] removeItemAtPath:root error:NULL];
    }
    printf("failures=%d\n", failures);
    return failures ? 1 : 0;
}
