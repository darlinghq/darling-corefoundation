// NSNumber writes a double with up to 16 digits and a float with up to 7; CFNumber writes every digit. Measured on
// macOS 26.7.3, where the test also passes.
// Build: clang nsnumber-description.m -framework Foundation
#import <Foundation/Foundation.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;

static void expect(NSString *found, const char *expected, const char *what) {
    if (![found isEqual:[NSString stringWithUTF8String:expected]]) {
        printf("FAIL %s: %s, expected %s\n", what, [found UTF8String], expected);
        failures++;
    }
}

static void expectNumber(NSNumber *number, const char *expected) {
    expect([number description], expected, "description");
    expect([number stringValue], expected, "stringValue");
    expect([number descriptionWithLocale:nil], expected, "descriptionWithLocale:");
    expect([NSString stringWithFormat:@"%@", number], expected, "format");
}

int main(void) {
    @autoreleasepool {
        static const struct { double value; const char *text; } doubles[] = {
            {0, "0"}, {-0.0, "-0"}, {0.1, "0.1"}, {0.1 + 0.2, "0.3"}, {1.0 / 3, "0.3333333333333333"}, {M_PI, "3.141592653589793"},
            {1000, "1000"}, {99.99, "99.98999999999999"}, {1e15, "1000000000000000"}, {1e16, "1e+16"}, {1e-5, "1e-05"},
            {123456789.123456789, "123456789.1234568"}, {INFINITY, "inf"}, {-INFINITY, "-inf"}, {NAN, "nan"}, {-NAN, "nan"},
        };
        for (size_t i = 0; i < sizeof(doubles) / sizeof(doubles[0]); i++)
            expectNumber([NSNumber numberWithDouble:doubles[i].value], doubles[i].text);

        static const struct { float value; const char *text; } floats[] = {
            {0, "0"}, {0.1f, "0.1"}, {1.0f / 3, "0.3333333"}, {3.1415927f, "3.141593"}, {1e6f, "1000000"}, {1e7f, "1e+07"},
            {16777216, "1.677722e+07"}, {123456.78f, "123456.8"}, {INFINITY, "inf"},
        };
        for (size_t i = 0; i < sizeof(floats) / sizeof(floats[0]); i++)
            expectNumber([NSNumber numberWithFloat:floats[i].value], floats[i].text);

        expectNumber([NSNumber numberWithInt:-1234567], "-1234567");
        expectNumber([NSNumber numberWithUnsignedLongLong:18446744073709551615ULL], "18446744073709551615");
        expectNumber([NSNumber numberWithBool:YES], "1");

        NSLocale *german = [[[NSLocale alloc] initWithLocaleIdentifier:@"de_DE"] autorelease];
        expect([[NSNumber numberWithDouble:0.1] descriptionWithLocale:german], "0,1", "German");

        // A property list keeps every digit.
        NSNumber *tenth = [NSNumber numberWithDouble:0.1];
        CFStringRef text = CFStringCreateWithFormat(NULL, NULL, CFSTR("%@"), (CFNumberRef)tenth);
        expect((NSString *)text, "0.10000000000000001", "CFNumber");
        CFRelease(text);
        NSData *data = [NSPropertyListSerialization dataWithPropertyList:tenth format:NSPropertyListXMLFormat_v1_0 options:0 error:NULL];
        NSString *list = [[[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding] autorelease];
        if ([list rangeOfString:@"<real>0.10000000000000001</real>"].location == NSNotFound) {
            printf("FAIL property list: %s\n", [list UTF8String]);
            failures++;
        }
    }
    if (failures == 0)
        printf("PASS\n");
    return failures != 0;
}
