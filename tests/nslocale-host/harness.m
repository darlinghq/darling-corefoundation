// SPDX-License-Identifier: GPL-3.0-or-later
#include "mock_objc.inc"
#include "nslocale_body.inc"

@interface MockSubLocale : NSLocale {
@public
    NSString *_ident;
}
@end

@implementation MockSubLocale
- (id)initWithLocaleIdentifier:(NSString *)identifier {
    self = [super init];
    if (self) _ident = [identifier retain];
    return self;
}
- (id)localeIdentifier { return _ident; }
- (void)dealloc {
    [_ident release];
    g_sub_deallocs++;
    [super dealloc];
}
@end

@interface MockDevLangNil : NSLocale @end
@implementation MockDevLangNil
+ (NSArray *)preferredLanguages { return nil; }
@end

@interface MockDevLangEmpty : NSLocale @end
@implementation MockDevLangEmpty
+ (NSArray *)preferredLanguages { return [[[NSArray alloc] init] autorelease]; }
@end

@interface MockDevLangEmptyStr : NSLocale @end
@implementation MockDevLangEmptyStr
+ (NSArray *)preferredLanguages { return [NSArray arrayWithObject:@""]; }
@end

@interface MockDevLangNonStr : NSLocale @end
@implementation MockDevLangNonStr
+ (NSArray *)preferredLanguages { return [NSArray arrayWithObject:[[[NSArray alloc] init] autorelease]]; }
@end

@interface MockDevLangCustom : NSLocale @end
@implementation MockDevLangCustom
+ (NSArray *)preferredLanguages { return [NSArray arrayWithObject:@"fr-CA"]; }
@end

static int g_pass = 0, g_fail = 0;
static void check(int cond, const char *name) {
    if (cond) g_pass++;
    else { g_fail++; fprintf(stderr, "FAIL: %s\n", name); }
}

int main(void) {
    g_nscf_locale_class = [__NSCFLocale class];
    g_dummy_lang = @"en";

    /* 1. _NSPlaceholderLocale inherits from NSLocale (not __NSCFLocale) and uses SINGLETON_RR */
    id ph = [NSLocale alloc];
    check([ph isKindOfClass:[NSLocale class]] && ![ph isKindOfClass:[__NSCFLocale class]],
          "placeholder locale inherits from NSLocale, not __NSCFLocale");
    int phRcBefore = ((NSObject *)ph)->_rc;
    [ph retain];
    [ph release];
    [ph release];
    check([ph retainCount] == (NSUInteger)-1 && [ph _tryRetain] == YES && [ph _isDeallocating] == NO &&
          ((NSObject *)ph)->_rc == phRcBefore,
          "placeholder locale uses SINGLETON_RR and overrides _tryRetain/_isDeallocating without touching _rc");
    check([ph isEqual:ph] == YES && [ph isEqual:nil] == NO && [ph hash] == (NSUInteger)(uintptr_t)ph,
          "placeholder locale isEqual:/hash safe");

    /* 2. nil identifier guards on factory, placeholder, and __NSCFLocale */
    check([NSLocale localeWithLocaleIdentifier:nil] == nil, "localeWithLocaleIdentifier:nil returns nil");
    check([(id)[NSLocale alloc] initWithLocaleIdentifier:nil] == nil, "placeholder initWithLocaleIdentifier:nil returns nil");

    /* 3. __NSCFLocale isEqual: self/nil/distinct/placeholder */
    id loc1 = [(id)[NSLocale alloc] initWithLocaleIdentifier:@"en_US"];
    id loc2 = [(id)[NSLocale alloc] initWithLocaleIdentifier:@"fr_FR"];
    check(loc1 != nil && loc2 != nil, "created valid locales");
    g_cfequal_calls = 0;
    check([loc1 isEqual:loc1] == YES && [loc1 isEqual:nil] == NO && g_cfequal_calls == 0,
          "__NSCFLocale isEqual: short-circuits self and nil");
    check([loc1 isEqual:loc2] == NO && g_cfequal_calls == 1, "__NSCFLocale isEqual: dispatches distinct locales to CFEqual");
    check([loc1 isEqual:ph] == NO && [ph isEqual:loc1] == NO,
          "__NSCFLocale isEqual: placeholder does not recurse");
    check([loc1 initWithLocaleIdentifier:nil] == nil, "__NSCFLocale initWithLocaleIdentifier:nil returns nil");
    [loc1 release];
    [loc2 release];

    /* 4. initWithCoder: validation and subclass leak prevention */
    NSCoder *coder = [[[NSCoder alloc] init] autorelease];
    g_coder_allows_keyed = 1;
    g_coder_ident = nil;
    check([(id)[NSLocale alloc] initWithCoder:coder] == nil, "initWithCoder rejects nil identifier");
    g_coder_ident = [[[NSArray alloc] init] autorelease];
    check([(id)[NSLocale alloc] initWithCoder:coder] == nil, "initWithCoder rejects non-NSString identifier");
    g_coder_ident = [[[NSString alloc] initWithUTF8String:"en_US"] autorelease];
    id dec = [(id)[NSLocale alloc] initWithCoder:coder];
    check(dec != nil, "initWithCoder accepts heap NSString");
    [dec release];
    g_coder_ident = @"de_DE";
    dec = [(id)[NSLocale alloc] initWithCoder:coder];
    check(dec != nil, "initWithCoder accepts constant NSString");
    [dec release];

    g_sub_deallocs = 0;
    g_coder_ident = nil;
    check([(id)[MockSubLocale alloc] initWithCoder:coder] == nil && g_sub_deallocs == 1,
          "initWithCoder releases subclass on nil identifier");
    g_sub_deallocs = 0;
    g_coder_ident = [[[NSArray alloc] init] autorelease];
    check([(id)[MockSubLocale alloc] initWithCoder:coder] == nil && g_sub_deallocs == 1,
          "initWithCoder releases subclass on non-NSString identifier");
    g_coder_allows_keyed = 0;
    g_raised = 0;
    g_sub_deallocs = 0;
    check([(id)[MockSubLocale alloc] initWithCoder:coder] == nil && g_raised == 1 && g_sub_deallocs == 1,
          "initWithCoder releases subclass on non-keyed coder");
    g_raised = 0;
    check([(id)[NSLocale alloc] initWithCoder:coder] == nil && g_raised == 1 && [ph retainCount] == (NSUInteger)-1,
          "initWithCoder non-keyed coder leaves placeholder alive");

    /* 5. NSLocale subclass isEqual: reflexivity with nil and string identifiers */
    MockSubLocale *sNil1 = [[MockSubLocale alloc] initWithLocaleIdentifier:nil];
    MockSubLocale *sNil2 = [[MockSubLocale alloc] initWithLocaleIdentifier:nil];
    MockSubLocale *sEn1 = [[MockSubLocale alloc] initWithLocaleIdentifier:@"en"];
    MockSubLocale *sEn2 = [[MockSubLocale alloc] initWithLocaleIdentifier:@"en"];
    MockSubLocale *sFr = [[MockSubLocale alloc] initWithLocaleIdentifier:@"fr"];
    check([sNil1 isEqual:sNil1] == YES && [sNil1 isEqual:sNil2] == YES,
          "NSLocale isEqual: is reflexive when localeIdentifier is nil");
    check([sEn1 isEqual:sEn2] == YES && [sEn1 isEqual:sFr] == NO && [sEn1 isEqual:@"en"] == NO,
          "NSLocale isEqual: compares identifiers and rejects non-NSLocale");
    [sNil1 release];
    [sNil2 release];
    [sEn1 release];
    [sEn2 release];
    [sFr release];

    /* 6. mostPreferredLanguageOf: handles CFArrayCreate returning NULL without leak */
    NSArray *avail = [NSArray arrayWithObject:@"en"];
    NSArray *pref = [NSArray arrayWithObject:@"en"];
    int liveBefore = g_cf_live;
    g_fail_cfarray_create = 1;
    check([NSLocale mostPreferredLanguageOf:avail withPreferredLanguages:pref forUsage:0 options:0] == nil &&
          g_cf_live == liveBefore,
          "mostPreferredLanguageOf: handles NULL CFArrayCreate without leak");
    g_fail_cfarray_create = 0;

    /* 7. _deviceLanguage falls back to @"en" on nil/empty/invalid entries and returns first valid string */
    check([[MockDevLangNil _deviceLanguage] isEqualToString:@"en"], "_deviceLanguage nil preferredLanguages -> en");
    check([[MockDevLangEmpty _deviceLanguage] isEqualToString:@"en"], "_deviceLanguage empty preferredLanguages -> en");
    check([[MockDevLangEmptyStr _deviceLanguage] isEqualToString:@"en"], "_deviceLanguage empty string entry -> en");
    check([[MockDevLangNonStr _deviceLanguage] isEqualToString:@"en"], "_deviceLanguage non-NSString entry -> en");
    check([[MockDevLangCustom _deviceLanguage] isEqualToString:@"fr-CA"], "_deviceLanguage returns first valid entry");

    mock_drain_pool();
    check(g_cf_live == 0, "no leaked CF objects");
    printf("PASS=%d FAIL=%d cf_live=%d\n", g_pass, g_fail, g_cf_live);
    return g_fail ? 1 : 0;
}
