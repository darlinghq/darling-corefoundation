// The CFAttributedString functions work with an Objective-C subclass, which has only the primitive methods.
// The test also passes on macOS.
// Build: clang attributed-string-objc-subclass.m -framework Foundation
#import <Foundation/Foundation.h>
#include <stdio.h>

@interface Storage : NSMutableAttributedString {
    NSMutableAttributedString *_text;
}
@end

@implementation Storage
- (id)initWithString:(NSString *)string {
    if ((self = [super init]))
        _text = [[NSMutableAttributedString alloc] initWithString:string];
    return self;
}
- (void)dealloc {
    [_text release];
    [super dealloc];
}
- (NSString *)string { return [_text string]; }
- (NSDictionary *)attributesAtIndex:(NSUInteger)location effectiveRange:(NSRangePointer)range {
    return [_text attributesAtIndex:location effectiveRange:range];
}
- (void)replaceCharactersInRange:(NSRange)range withString:(NSString *)string { [_text replaceCharactersInRange:range withString:string]; }
- (void)setAttributes:(NSDictionary *)attributes range:(NSRange)range { [_text setAttributes:attributes range:range]; }
@end

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

int main(void) {
    @autoreleasepool {
        Storage *storage = [[[Storage alloc] initWithString:@"abcdef"] autorelease];
        CFMutableAttributedStringRef string = (CFMutableAttributedStringRef)storage;
        @try {
            CFAttributedStringSetAttribute(string, CFRangeMake(1, 3), CFSTR("K"), CFSTR("x"));
            CFRange range = {0, 0};
            CHECK([(id)CFAttributedStringGetAttribute(string, 2, CFSTR("K"), &range) isEqual:@"x"] && range.location == 1 && range.length == 3);
            CHECK(CFAttributedStringGetAttribute(string, 0, CFSTR("K"), NULL) == NULL);
            CHECK([(id)CFAttributedStringGetAttributeAndLongestEffectiveRange(string, 2, CFSTR("K"), CFRangeMake(2, 4), &range) isEqual:@"x"] &&
                  range.location == 2 && range.length == 2);

            CFAttributedStringSetAttributes(string, CFRangeMake(1, 3), (CFDictionaryRef)@{ @"L": @"y" }, false);
            CHECK([(id)CFAttributedStringGetAttributes(string, 2, NULL) isEqual:@{ @"K": @"x", @"L": @"y" }]);
            CFAttributedStringSetAttributes(string, CFRangeMake(1, 3), (CFDictionaryRef)@{ @"M": @"z" }, true);
            CHECK([(id)CFAttributedStringGetAttributes(string, 2, NULL) isEqual:@{ @"M": @"z" }]);

            NSAttributedString *other = [[[NSAttributedString alloc] initWithString:@"new" attributes:@{ @"N": @"n" }] autorelease];
            CFAttributedStringReplaceAttributedString(string, CFRangeMake(0, 2), (CFAttributedStringRef)other);
            CHECK([[storage string] isEqual:@"newcdef"]);
            CHECK([(id)CFAttributedStringGetAttributes(string, 1, NULL) isEqual:@{ @"N": @"n" }]);

            // Both copies keep the text and its attributes, and do not follow the original.
            NSAttributedString *copy = [(id)CFAttributedStringCreateCopy(NULL, string) autorelease];
            NSMutableAttributedString *mutable = [(id)CFAttributedStringCreateMutableCopy(NULL, 0, string) autorelease];
            NSAttributedString *before = [[[NSAttributedString alloc] initWithAttributedString:storage] autorelease];
            [storage replaceCharactersInRange:NSMakeRange(0, 7) withString:@"gone"];
            for (NSAttributedString *each in @[ copy, mutable, before ]) {
                CHECK([[each string] isEqual:@"newcdef"]);
                CHECK([[each attributesAtIndex:1 effectiveRange:NULL] isEqual:@{ @"N": @"n" }]);
                CHECK([[each attributesAtIndex:3 effectiveRange:NULL] isEqual:@{ @"M": @"z" }]);
                CHECK([[each attributesAtIndex:6 effectiveRange:NULL] count] == 0);
            }
            CFAttributedStringReplaceString((CFMutableAttributedStringRef)mutable, CFRangeMake(0, 3), CFSTR("old "));
            CHECK([[mutable string] isEqual:@"old cdef"]);

            Storage *empty = [[[Storage alloc] initWithString:@""] autorelease];
            CHECK([[(id)CFAttributedStringCreateCopy(NULL, (CFAttributedStringRef)empty) autorelease] length] == 0);
            CHECK([[(id)CFAttributedStringCreateMutableCopy(NULL, 0, (CFAttributedStringRef)empty) autorelease] length] == 0);
        } @catch (NSException *exception) {
            printf("FAIL %s\n", [[exception reason] UTF8String]);
            failures++;
        }
    }
    if (failures == 0)
        printf("PASS\n");
    return failures != 0;
}
