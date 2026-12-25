// CFLAGS: -framework Foundation -framework CoreFoundation -fno-objc-arc
// Guest test: +[NSLocale _deviceLanguage] returns the first entry of +preferredLanguages,
// falling back to @"en" when +preferredLanguages is empty or nil.
#import <Foundation/Foundation.h>
#include <stdio.h>

static int pass, total;

static void expect(const char *label, int ok) {
    total++;
    pass += ok;
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
}

@interface EmptyPreferredLocale : NSLocale
@end
@implementation EmptyPreferredLocale
+ (NSArray *)preferredLanguages {
    return [NSArray array];
}
@end

@interface NilPreferredLocale : NSLocale
@end
@implementation NilPreferredLocale
+ (NSArray *)preferredLanguages {
    return nil;
}
@end

@interface EmptyStrPreferredLocale : NSLocale
@end
@implementation EmptyStrPreferredLocale
+ (NSArray *)preferredLanguages {
    return [NSArray arrayWithObject:@""];
}
@end

@interface NonStrPreferredLocale : NSLocale
@end
@implementation NonStrPreferredLocale
+ (NSArray *)preferredLanguages {
    return [NSArray arrayWithObject:[NSNull null]];
}
@end

@interface CustomPreferredLocale : NSLocale
@end
@implementation CustomPreferredLocale
+ (NSArray *)preferredLanguages {
    return [NSArray arrayWithObjects:@"fr-CA", @"en", nil];
}
@end

int main(void) {
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

    SEL sel = @selector(_deviceLanguage);
    BOOL responds = [NSLocale respondsToSelector:sel];
    expect("NSLocale responds to +_deviceLanguage", responds);
    if (!responds) {
        printf("%d/%d passed\n", pass, total);
        [pool drain];
        return 1;
    }

    NSString *lang = [NSLocale performSelector:sel];
    expect("_deviceLanguage returns non-nil NSString", lang != nil && [lang isKindOfClass:[NSString class]] && [lang length] > 0);

    NSArray *preferred = [NSLocale preferredLanguages];
    NSString *expected = ([preferred count] > 0) ? [preferred objectAtIndex:0] : @"en";
    expect("_deviceLanguage matches primary preferredLanguage or en fallback", [lang isEqualToString:expected]);

    NSString *emptyLang = [EmptyPreferredLocale performSelector:sel];
    expect("empty preferredLanguages falls back to en", [emptyLang isEqualToString:@"en"]);

    NSString *nilLang = [NilPreferredLocale performSelector:sel];
    expect("nil preferredLanguages falls back to en", [nilLang isEqualToString:@"en"]);

    NSString *emptyStrLang = [EmptyStrPreferredLocale performSelector:sel];
    expect("empty string preferredLanguages entry falls back to en", [emptyStrLang isEqualToString:@"en"]);

    NSString *nonStrLang = [NonStrPreferredLocale performSelector:sel];
    expect("non-NSString preferredLanguages entry falls back to en", [nonStrLang isEqualToString:@"en"]);

    NSString *customLang = [CustomPreferredLocale performSelector:sel];
    expect("custom preferredLanguages returns first entry", [customLang isEqualToString:@"fr-CA"]);

    printf("%d/%d passed\n", pass, total);
    [pool drain];
    return pass == total ? 0 : 1;
}
