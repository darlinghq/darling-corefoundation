#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

static int failures;

static void expect(const char *label, NSString *actual, NSString *expected) {
    BOOL ok = [actual isKindOfClass:[NSString class]] && [actual isEqualToString:expected];
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    if (!ok)
        printf("  got \"%s\"\n", [[actual description] UTF8String]);
    failures += !ok;
}

int main(void) {
    @autoreleasepool {
        // U+2019 RIGHT SINGLE QUOTATION MARK, U+201C and U+201D, and U+1F600 as a surrogate pair of two escapes.
        NSString *quote = @"’";
        NSString *source = @"\"CANT\" = \"The operation couldn\\U2019t be completed.\";\n"
                           @"\"QUOTED\" = \"\\U201cname\\U201d\";\n"
                           @"\"PAIR\" = \"\\UD83D\\UDE00\";\n"
                           @"\"ESCAPED_KEY couldn\\U2019t\" = \"value\";\n"
                           @"\"PLAIN\" = \"tab\\there \\\"q\\\" \\\\ end\";\n";
        NSString *pair = [NSString stringWithFormat:@"%C%C", (unichar)0xD83D, (unichar)0xDE00];

        char temp[] = "/tmp/darling-strings-escape-XXXXXX";
        if (!mkdtemp(temp))
            return 2;
        NSString *root = [NSString stringWithUTF8String:temp];
        NSString *bundlePath = [root stringByAppendingPathComponent:@"Strings.bundle"];
        NSString *resources = [bundlePath stringByAppendingPathComponent:@"Contents/Resources"];
        // mkdir(2) rather than NSFileManager: intermediate directory creation is not relied on here.
        for (NSString *dir in @[@"Strings.bundle", @"Strings.bundle/Contents", @"Strings.bundle/Contents/Resources",
                                @"Strings.bundle/Contents/Resources/en.lproj"])
            if (mkdir([[root stringByAppendingPathComponent:dir] fileSystemRepresentation], 0700) != 0)
                return 2;

        NSDictionary *info = @{@"CFBundleIdentifier": @"org.darlinghq.strings-escape-test", @"CFBundleDevelopmentRegion": @"en"};
        if (![info writeToFile:[bundlePath stringByAppendingPathComponent:@"Contents/Info.plist"] atomically:NO])
            return 2;
        NSString *stringsPath = [resources stringByAppendingPathComponent:@"en.lproj/Localizable.strings"];
        NSError *error = nil;
        if (![source writeToFile:stringsPath atomically:NO encoding:NSUTF8StringEncoding error:&error]) {
            printf("cannot write strings file: %s\n", [[error description] UTF8String]);
            return 2;
        }

        // The documented route of an application: a localized string of a bundle.
        NSBundle *bundle = [NSBundle bundleWithPath:bundlePath];
        expect("NSBundle: \\U2019 in a value", [bundle localizedStringForKey:@"CANT" value:nil table:nil],
               [NSString stringWithFormat:@"The operation couldn%@t be completed.", quote]);
        expect("NSBundle: \\U201c and \\U201d", [bundle localizedStringForKey:@"QUOTED" value:nil table:nil],
               @"“name”");
        expect("NSBundle: two escapes form a surrogate pair", [bundle localizedStringForKey:@"PAIR" value:nil table:nil], pair);
        expect("NSBundle: \\U2019 in a key", [bundle localizedStringForKey:[NSString stringWithFormat:@"ESCAPED_KEY couldn%@t", quote]
                                                                     value:nil table:nil], @"value");
        expect("NSBundle: ordinary escapes", [bundle localizedStringForKey:@"PLAIN" value:nil table:nil], @"tab\there \"q\" \\ end");
        expect("NSBundle: a key that is absent comes back unchanged", [bundle localizedStringForKey:@"MISSING \\U2019" value:nil table:nil],
               @"MISSING \\U2019");

        CFBundleRef cfBundle = CFBundleCreate(NULL, (CFURLRef)[NSURL fileURLWithPath:bundlePath]);
        if (!cfBundle)
            return 2;
        expect("CFBundleCopyLocalizedString", [(NSString *)CFBundleCopyLocalizedString(cfBundle, CFSTR("CANT"), NULL, NULL) autorelease],
               [NSString stringWithFormat:@"The operation couldn%@t be completed.", quote]);
        CFRelease(cfBundle);

        // The other routes to the same parser.
        NSDictionary *fromString = [source propertyListFromStringsFileFormat];
        expect("propertyListFromStringsFileFormat", fromString[@"CANT"], [NSString stringWithFormat:@"The operation couldn%@t be completed.", quote]);
        NSData *data = [source dataUsingEncoding:NSUTF8StringEncoding];
        NSDictionary *fromData = [NSPropertyListSerialization propertyListWithData:data options:0 format:NULL error:&error];
        expect("NSPropertyListSerialization, old-style text", fromData[@"QUOTED"], @"“name”");
        expect("-[NSString propertyList]", [@"\"couldn\\U2019t\"" propertyList], [NSString stringWithFormat:@"couldn%@t", quote]);

        // The generic text of an error that no table describes holds the real character, not the escape.
        NSError *generic = [NSError errorWithDomain:@"StringsEscapeTestDomain" code:1 userInfo:nil];
        NSString *description = [generic localizedDescription];
        NSString *genericPrefix = [NSString stringWithFormat:@"The operation couldn%@t be completed", quote];
        expect("generic error text starts with a real quote", [description hasPrefix:genericPrefix] ? genericPrefix : description,
               genericPrefix);
        printf("%s no literal escape in the generic error text\n", [description rangeOfString:@"\\U"].location == NSNotFound ? "PASS" : "FAIL");
        failures += [description rangeOfString:@"\\U"].location != NSNotFound;

        [[NSFileManager defaultManager] removeItemAtPath:root error:NULL];
    }
    printf(failures ? "FAILED\n" : "PASSED\n");
    return failures != 0;
}
