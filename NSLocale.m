//
//  NSLocale.m
//  CoreFoundation
//
//  Copyright (c) 2014 Apportable. All rights reserved.
//

#import <objc/runtime.h>
#include "CFOnce.h"
#import <Foundation/NSLocale.h>

#import <Foundation/NSArray.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSCoder.h>
#import <Foundation/NSException.h>
#import <Foundation/NSString.h>
#import <CoreFoundation/CFBundle.h>
#import <CoreFoundation/CFLocale.h>
#include <unicode/uloc.h>
#import "NSObjectInternal.h"
#import "ForFoundationOnly.h"

CF_PRIVATE
@interface __NSCFLocale : NSLocale
@end

CF_PRIVATE
@interface _NSPlaceholderLocale : NSLocale
@end

@implementation _NSPlaceholderLocale
SINGLETON_RR()
- (BOOL)_isDeallocating { return NO; }
- (BOOL)_tryRetain { return YES; }
- (BOOL)isEqual:(id)other { return other == self; }
- (NSUInteger)hash { return (NSUInteger)(uintptr_t)self; }
- (id)initWithLocaleIdentifier:(NSString *)identifier
{
    if (identifier == nil)
    {
        return nil;
    }
    return (id)CFLocaleCreate(kCFAllocatorDefault, (CFStringRef)identifier);
}
@end

NSString *const NSCurrentLocaleDidChangeNotification = @"kCFLocaleCurrentLocaleDidChangeNotification";
NSString *const NSLocaleIdentifier = @"kCFLocaleIdentifierKey";
NSString *const NSLocaleLanguageCode = @"kCFLocaleLanguageCodeKey";
NSString *const NSLocaleCountryCode = @"kCFLocaleCountryCodeKey";
NSString *const NSLocaleScriptCode = @"kCFLocaleScriptCodeKey";
NSString *const NSLocaleVariantCode = @"kCFLocaleVariantCodeKey";
NSString *const NSLocaleExemplarCharacterSet = @"kCFLocaleExemplarCharacterSetKey";
NSString *const NSLocaleCalendar = @"kCFLocaleCalendarKey";
NSString *const NSLocaleCollationIdentifier = @"collation";
NSString *const NSLocaleUsesMetricSystem = @"kCFLocaleUsesMetricSystemKey";
NSString *const NSLocaleMeasurementSystem = @"kCFLocaleMeasurementSystemKey";
// Values of the measurement system and temperature unit settings, observed on macOS 26.1 through dlsym.
NSString *const NSLocaleMeasurementSystemMetric = @"Metric";
NSString *const NSLocaleMeasurementSystemUK = @"U.K.";
NSString *const NSLocaleMeasurementSystemUS = @"U.S.";
NSString *const NSLocaleTemperatureUnit = @"kCFLocaleTemperatureUnitKey";
NSString *const NSLocaleTemperatureUnitCelsius = @"Celsius";
NSString *const NSLocaleTemperatureUnitFahrenheit = @"Fahrenheit";
NSString *const NSLocaleDecimalSeparator = @"kCFLocaleDecimalSeparatorKey";
NSString *const NSLocaleGroupingSeparator = @"kCFLocaleGroupingSeparatorKey";
NSString *const NSLocaleCurrencySymbol = @"kCFLocaleCurrencySymbolKey";
NSString *const NSLocaleCurrencyCode = @"currency";
NSString *const NSLocaleCollatorIdentifier = @"kCFLocaleCollatorIdentifierKey";
NSString *const NSLocaleQuotationBeginDelimiterKey = @"kCFLocaleQuotationBeginDelimiterKey";
NSString *const NSLocaleQuotationEndDelimiterKey = @"kCFLocaleQuotationEndDelimiterKey";
NSString *const NSLocaleAlternateQuotationBeginDelimiterKey = @"kCFLocaleAlternateQuotationBeginDelimiterKey";
NSString *const NSLocaleAlternateQuotationEndDelimiterKey = @"kCFLocaleAlternateQuotationEndDelimiterKey";
NSString *const NSGregorianCalendar = @"gregorian";
NSString *const NSBuddhistCalendar = @"buddhist";
NSString *const NSChineseCalendar = @"chinese";
NSString *const NSHebrewCalendar = @"hebrew";
NSString *const NSIslamicCalendar = @"islamic";
NSString *const NSIslamicCivilCalendar = @"islamic-civil";
NSString *const NSJapaneseCalendar = @"japanese";
NSString *const NSRepublicOfChinaCalendar = @"roc";
NSString *const NSPersianCalendar = @"persian";
NSString *const NSIndianCalendar = @"indian";
NSString *const NSISO8601Calendar = @"iso8601";

NSString *const NSLocaleCalendarIdentifier = @"calendar";
NSString *const NSLocaleCalendarIdentifierKey = @"calendar";
NSString *const NSLocaleCalendarKey = @"kCFLocaleCalendarKey";
NSString *const NSLocaleCollationIdentifierKey = @"collation";
NSString *const NSLocaleCollatorIdentifierKey = @"kCFLocaleCollatorIdentifierKey";
NSString *const NSLocaleCountryCodeKey = @"kCFLocaleCountryCodeKey";
NSString *const NSLocaleCurrencyCodeKey = @"currency";
NSString *const NSLocaleCurrencySymbolKey = @"kCFLocaleCurrencySymbolKey";
NSString *const NSLocaleDecimalSeparatorKey = @"kCFLocaleDecimalSeparatorKey";
NSString *const NSLocaleExemplarCharacterSetKey = @"kCFLocaleExemplarCharacterSetKey";
NSString *const NSLocaleGroupingSeparatorKey = @"kCFLocaleGroupingSeparatorKey";
NSString *const NSLocaleIdentifierKey = @"kCFLocaleIdentifierKey";
NSString *const NSLocaleLanguageCodeKey = @"kCFLocaleLanguageCodeKey";
NSString *const NSLocaleMeasurementSystemKey = @"kCFLocaleMeasurementSystemKey";
NSString *const NSLocaleScriptCodeKey = @"kCFLocaleScriptCodeKey";
NSString *const NSLocaleUsesMetricSystemKey = @"kCFLocaleUsesMetricSystemKey";
NSString *const NSLocaleVariantCodeKey = @"kCFLocaleVariantCodeKey";

// QUIRK: public NSDateFormatter keys that macOS exports from CoreFoundation, with the name of the matching CFDateFormatter
// key as the value. Not documented. Evidence (tier 2): black-box observation on macOS 26.7.3 (symbol image and value
// read through dlsym). Test: darling-foundation tests/nsopaque-string-constants.m
NSString *const NSDateFormatterPatternCharacterKey = @"kCFDateFormatterPatternCharacterKey";
NSString *const NSDateFormatterPatternLiteralKey = @"kCFDateFormatterPatternLiteralKey";
NSString *const NSDateFormatterPatternRangeKey = @"kCFDateFormatterPatternRangeKey";
NSString *const NSDateFormatterPatternStringKey = @"kCFDateFormatterPatternStringKey";

@implementation NSLocale

+ (id)internetServicesRegion
{
    // huh wha? ok...
    return nil;
}

+ (NSLocaleLanguageDirection)lineDirectionForLanguage:(NSString *)isoLangCode
{
    return (NSLocaleLanguageDirection)CFLocaleGetLanguageLineDirection((CFStringRef)isoLangCode);
}

+ (NSLocaleLanguageDirection)characterDirectionForLanguage:(NSString *)isoLangCode
{
    return (NSLocaleLanguageDirection)CFLocaleGetLanguageCharacterDirection((CFStringRef)isoLangCode);
}

+ (uint32_t)windowsLocaleCodeFromLocaleIdentifier:(NSString *)localeIdentifier
{
    return CFLocaleGetWindowsLocaleCodeFromLocaleIdentifier((CFStringRef)localeIdentifier);
}

+ (NSString *)localeIdentifierFromWindowsLocaleCode:(uint32_t)lcid
{
    return [(NSString *)CFLocaleCreateLocaleIdentifierFromWindowsLocaleCode(kCFAllocatorDefault, lcid) autorelease];
}

// The language code and the script (when the identifier names one) of a language tag or locale identifier, after
// canonicalization; NULL when it has no language field. The caller releases the result.
static CFStringRef copyLanguageAndScript(CFStringRef identifier, CFStringRef *language)
{
    CFStringRef canonical = CFLocaleCreateCanonicalLocaleIdentifierFromString(kCFAllocatorDefault, identifier);
    CFDictionaryRef components = CFLocaleCreateComponentsFromLocaleIdentifier(kCFAllocatorDefault, canonical ? canonical : identifier);
    CFStringRef script = NULL;

    *language = NULL;
    if (canonical) {
        CFRelease(canonical);
    }
    if (components) {
        CFStringRef code = CFDictionaryGetValue(components, kCFLocaleLanguageCode);
        CFStringRef scriptCode = CFDictionaryGetValue(components, kCFLocaleScriptCode);

        if (code && CFStringGetLength(code) > 0) {
            *language = CFRetain(code);
            script = scriptCode ? CFRetain(scriptCode) : NULL;
        }
        CFRelease(components);
    }
    return script;
}

// QUIRK: +[NSLocale baseLanguageFromLanguage:] is a private selector (CoreUI sends it). Observed on macOS 26.7.3 (tier 2,
// black box through the Objective-C runtime after loading CoreUI; probe vd-upstream/mac-probes/cristim/r3b/p145.m): the
// language tag without its region, variants and extensions, but with its script: en-US gives en, pt_BR pt,
// zh-Hant-TW zh-Hant, sr-Latn sr-Latn, iw-IL he, no-NO nb; a bare "iw" or "no" is returned as it is; nil gives nil,
// and an identifier with no language field ("", "@@@") is returned unchanged. Not matched: a script that the region
// implies (zh_CN gives zh-Hans, zh-TW zh-Hant, pa-PK pa-Aran on macOS) is not added here, and locale keywords
// (en@calendar=buddhist) are dropped.
// Test: tests/nslocale-base-language.m
+ (NSString *)baseLanguageFromLanguage:(NSString *)language
{
    if (!language) {
        return nil;
    }

    CFStringRef code = NULL;
    CFStringRef script = copyLanguageAndScript((CFStringRef)language, &code);
    NSString *base = nil;

    if (code) {
        // a legacy code that stands alone keeps its spelling, as on macOS
        CFRange region = CFStringFind((CFStringRef)language, CFSTR("_"), 0);
        if (region.location == kCFNotFound) {
            region = CFStringFind((CFStringRef)language, CFSTR("-"), 0);
        }
        CFStringRef shown = code;
        if (region.location == kCFNotFound && CFStringCompare((CFStringRef)language, code, kCFCompareCaseInsensitive) != kCFCompareEqualTo) {
            shown = (CFStringRef)language;
        }
        CFStringRef joined = script ? CFStringCreateWithFormat(kCFAllocatorDefault, NULL, CFSTR("%@-%@"), shown, script) : CFStringCreateCopy(kCFAllocatorDefault, shown);
        base = [(NSString *)joined autorelease];
        CFRelease(code);
    } else {
        base = [(NSString *)CFStringCreateCopy(kCFAllocatorDefault, (CFStringRef)language) autorelease];
    }
    if (script) {
        CFRelease(script);
    }
    return base;
}

// QUIRK: +[NSLocale scriptCodeFromLanguage:] is a private selector (Font Book sends it from its search field). Observed on
// macOS 26.7.3 (black box, program linked with AppKit): en, en-US, ru, ar, he, iw, ja, ko, zh, zh-TW, zh_CN, zh-Hans,
// zh-Hant-CN, sr, sr-Latn, sr_Latn_RS, en@calendar=buddhist and uz-Cyrl give the script the identifier names, else the
// likely one of its language and region; und and @@@ give Latn; nil, "", English and qqq give nil. Behaviour for any
// other input is derived from these with ICU's likely subtags, not observed. Foundation alone does not have the method
// on macOS, so where it belongs there is unknown.
// Test: tests/nslocale-script-code.m
+ (NSString *)scriptCodeFromLanguage:(NSString *)language
{
    if (!language) {
        return nil;
    }

    char identifier[ULOC_FULLNAME_CAPACITY];
    if (!CFStringGetCString((CFStringRef)language, identifier, sizeof(identifier), kCFStringEncodingASCII)) {
        return nil;
    }

    // likely subtags would give "" the values of und
    if (identifier[0] == 0) {
        return nil;
    }

    UErrorCode status = U_ZERO_ERROR;
    char code[ULOC_SCRIPT_CAPACITY];
    char likely[ULOC_FULLNAME_CAPACITY];
    uloc_addLikelySubtags(identifier, likely, sizeof(likely), &status);
    if (U_FAILURE(status) || status == U_STRING_NOT_TERMINATED_WARNING) {
        return nil;
    }
    if (uloc_getScript(likely, code, sizeof(code), &status) <= 0 || U_FAILURE(status)) {
        return nil;
    }
    return [(NSString *)CFStringCreateWithCString(kCFAllocatorDefault, code, kCFStringEncodingASCII) autorelease];
}

+ (NSString *)canonicalLanguageIdentifierFromString:(NSString *)string
{
    return [(NSString *)CFLocaleCreateCanonicalLanguageIdentifierFromString(kCFAllocatorDefault, (CFStringRef)string) autorelease];
}

+ (NSString *)canonicalLocaleIdentifierFromString:(NSString *)string
{
    return [(NSString *)CFLocaleCreateCanonicalLocaleIdentifierFromString(kCFAllocatorDefault, (CFStringRef)string) autorelease];
}

+ (NSString *)localeIdentifierFromComponents:(NSDictionary *)dict
{
    return [(NSString *)CFLocaleCreateLocaleIdentifierFromComponents(kCFAllocatorDefault, (CFDictionaryRef)dict) autorelease];
}

+ (NSDictionary *)componentsFromLocaleIdentifier:(NSString *)string
{
    return [(NSDictionary *)CFLocaleCreateComponentsFromLocaleIdentifier(kCFAllocatorDefault, (CFStringRef)string) autorelease];
}

+ (NSArray *)preferredLanguages
{
    return [(NSArray *)CFLocaleCopyPreferredLanguages() autorelease];
}

// QUIRK: +[NSLocale mostPreferredLanguageOf:withPreferredLanguages:forUsage:options:] is a private selector (CoreUI
// sends it). Observed on macOS 26.7.3 (tier 2, black box through the Objective-C runtime after loading CoreUI; probes
// vd-upstream/mac-probes/cristim/r3b/p145.m and p145b.m): the entry of `available` that fits the first preferred
// language that has one, ranked like the localizations of a bundle (de-DE gives de, pt-AO pt-PT); nil when no
// preferred language has an entry of the same language (it does not fall back to the first available entry), when
// `available` or the preferred list is nil or empty (nil preferences do not mean the user's languages), and the usage
// and options arguments change nothing (usage 0-4 and options 0-3 tried).
// Test: tests/nslocale-most-preferred-language.m
+ (NSString *)mostPreferredLanguageOf:(NSArray *)available withPreferredLanguages:(NSArray *)preferred forUsage:(NSUInteger)usage options:(NSUInteger)options
{
    if ([available count] == 0 || [preferred count] == 0) {
        return nil;
    }

    for (NSString *wanted in preferred) {
        if (CFGetTypeID((CFTypeRef)wanted) != CFStringGetTypeID()) {
            continue;
        }
        CFStringRef wantedCode = NULL;
        CFStringRef wantedScript = copyLanguageAndScript((CFStringRef)wanted, &wantedCode);
        if (wantedScript) {
            CFRelease(wantedScript);
        }
        if (!wantedCode) {
            continue;
        }

        NSString *best = nil;
        const void *single[1] = { wanted };
        CFArrayRef one = CFArrayCreate(kCFAllocatorDefault, single, 1, &kCFTypeArrayCallBacks);
        if (one == NULL) {
            CFRelease(wantedCode);
            return nil;
        }
        CFArrayRef ranked = CFBundleCopyLocalizationsForPreferences((CFArrayRef)available, one);
        CFRelease(one);
        if (ranked && CFArrayGetCount(ranked) > 0) {
            // the ranking falls back to an entry of another language when none fits: that is no match
            NSString *entry = (NSString *)CFArrayGetValueAtIndex(ranked, 0);
            CFStringRef entryCode = NULL;
            CFStringRef entryScript = copyLanguageAndScript((CFStringRef)entry, &entryCode);

            if (entryScript) {
                CFRelease(entryScript);
            }
            if (entryCode && CFStringCompare(entryCode, wantedCode, kCFCompareCaseInsensitive) == kCFCompareEqualTo) {
                best = [[entry retain] autorelease];
            }
            if (entryCode) {
                CFRelease(entryCode);
            }
        }
        if (ranked) {
            CFRelease(ranked);
        }
        CFRelease(wantedCode);
        if (best) {
            return best;
        }
    }
    return nil;
}

+ (NSArray *)commonISOCurrencyCodes
{
    return [(NSArray *)CFLocaleCopyCommonISOCurrencyCodes() autorelease];
}

+ (NSArray *)ISOCurrencyCodes
{
    return [(NSArray *)CFLocaleCopyISOCurrencyCodes() autorelease];
}

+ (NSArray *)ISOCountryCodes
{
    return [(NSArray *)CFLocaleCopyISOCountryCodes() autorelease];
}

+ (NSArray *)ISOLanguageCodes
{
    return [(NSArray *)CFLocaleCopyISOLanguageCodes() autorelease];
}

+ (NSArray *)availableLocaleIdentifiers
{
    return [(NSArray *)CFLocaleCopyAvailableLocaleIdentifiers() autorelease];
}

+ (id)localeWithLocaleIdentifier:(NSString *)identifier
{
    if (identifier == nil)
    {
        return nil;
    }
    return [(NSLocale *)CFLocaleCreate(kCFAllocatorDefault, (CFStringRef)identifier) autorelease];
}

+ (id)currentLocale
{
    return [(NSLocale *)CFLocaleCopyCurrent() autorelease];
}

+ (id)systemLocale
{
    return (NSLocale *)CFLocaleGetSystem();
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

+ (id)allocWithZone:(NSZone *)zone
{
    if (self == [NSLocale class])
    {
        static id placeholderLocale = nil;
        static __CFOnceToken once = 0L;
        CF_ONCE_BEGIN(once)
            placeholderLocale = [_NSPlaceholderLocale allocWithZone:nil];
        CF_ONCE_END(once);
        return placeholderLocale;
    }
    else
    {
        return [super allocWithZone:zone];
    }
}

- (id)_prefs
{
    return nil;
}

- (id)_copyDisplayNameForKey:(id)key value:(id)value
{
    return [[self displayNameForKey:key value:value] retain];
}

- (id)initWithLocaleIdentifier:(NSString *)identifier
{
    NSRequestConcreteImplementation();
    [self release];
    return nil;
}

- (id)identifier
{
    return [self localeIdentifier];
}

- (id)localeIdentifier
{
    return [self objectForKey:NSLocaleIdentifier];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    if (![coder allowsKeyedCoding])
    {
        [NSException raise:NSInvalidArgumentException format:@"NSLocale does not support non keyed coders"];
        return;
    }
    [coder encodeObject:[self localeIdentifier] forKey:@"NS.identifier"];
}

// [self release] is a no-op for the shared placeholder and frees subclasses.
- (id)initWithCoder:(NSCoder *)aDecoder
{
    if (![aDecoder allowsKeyedCoding])
    {
        [self release];
        [NSException raise:NSInvalidArgumentException format:@"NSLocale does not support non keyed coders"];
        return nil;
    }
    Class stringClass = objc_lookUpClass("NSString");
    NSString *identifier = [aDecoder decodeObjectOfClass:stringClass forKey:@"NS.identifier"];
    // Archived property-list values are not checked against the classes passed to
    // -decodeObjectOfClass:forKey:, so the identifier's type is checked here.
    if (![identifier isKindOfClass:stringClass])
    {
        [self release];
        return nil;
    }
    return [self initWithLocaleIdentifier:identifier];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

- (BOOL)isEqual:(id)other
{
    if (other == self)
    {
        return YES;
    }
    if (![other isKindOfClass:[NSLocale class]])
    {
        return NO;
    }
    NSString *a = [self localeIdentifier];
    NSString *b = [other localeIdentifier];
    return a == b || [a isEqual:b];
}

- (NSUInteger)hash
{
    return [[self localeIdentifier] hash];
}

- (CFTypeID)_cfTypeID
{
    return CFLocaleGetTypeID();
}

- (id)objectForKey:(id)key
{
    NSRequestConcreteImplementation();
    return nil;
}

- (NSString *)displayNameForKey:(id)key value:(id)value
{
    NSRequestConcreteImplementation();
    return nil;
}

@end

@implementation __NSCFLocale

+ (BOOL)automaticallyNotifiesObserversForKey:(NSString *)key
{
    return NO;
}

- (id)_prefs
{
    // Must not dispatch: __CFLocaleGetPrefs would call -_prefs again.
    extern CFDictionaryRef __CFLocaleGetPrefsNoDispatch(CFLocaleRef locale);
    return (id)__CFLocaleGetPrefsNoDispatch((CFLocaleRef)self);
}

- (id)initWithLocaleIdentifier:(NSString *)identifier
{
    if (identifier == nil)
    {
        return nil;
    }
    return (id)CFLocaleCreate(kCFAllocatorDefault, (CFStringRef)identifier);
}

- (NSString *)displayNameForKey:(id)key value:(id)value
{
    return [(NSString *)CFLocaleCopyDisplayNameForPropertyValue((CFLocaleRef)self, (CFStringRef)key, (CFStringRef)value) autorelease];
}

- (id)objectForKey:(id)key
{
    return CFLocaleGetValue((CFLocaleRef)self, (CFStringRef)key);
}

- (NSUInteger)retainCount
{
    return CFGetRetainCount((CFTypeRef)self);
}

- (BOOL)_isDeallocating
{
    return _CFIsDeallocating((CFTypeRef)self);
}

- (BOOL)_tryRetain
{
    return _CFTryRetain((CFTypeRef)self) != NULL;
}

- (oneway void)release
{
    CFRelease((CFTypeRef)self);
}

- (id)retain
{
    return (id)CFRetain((CFTypeRef)self);
}

- (NSUInteger)hash
{
    return CFHash((CFTypeRef)self);
}

- (BOOL)isEqual:(id)other
{
    if (other == self)
    {
        return YES;
    }
    if (other == nil)
    {
        return NO;
    }
    return CFEqual((CFTypeRef)self, (CFTypeRef)other);
}

- (NSString *)localizedStringForLocaleIdentifier:(NSString *)identifier
{
    return [self displayNameForKey:NSLocaleIdentifier value:identifier];
}

@end
