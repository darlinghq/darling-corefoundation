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
#import "NSObjectInternal.h"
#import "ForFoundationOnly.h"

CF_PRIVATE
@interface __NSCFLocale : NSLocale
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

// QUIRK (private selector, inference tier): behaviour inferred from the name and public CFLocale semantics (no Apple binary inspection).
// The canonical language code of a BCP 47 tag or locale identifier (canonicalization maps e.g. iw to he, no to nb); nil for nil.
+ (NSString *)baseLanguageFromLanguage:(NSString *)language
{
    if (!language) {
        return nil;
    }
    CFStringRef canonical = CFLocaleCreateCanonicalLocaleIdentifierFromString(kCFAllocatorDefault, (CFStringRef)language);
    CFDictionaryRef components = CFLocaleCreateComponentsFromLocaleIdentifier(kCFAllocatorDefault, canonical ? canonical : (CFStringRef)language);
    if (canonical) {
        CFRelease(canonical);
    }
    NSString *base = [[(NSDictionary *)components objectForKey:(NSString *)kCFLocaleLanguageCode] retain];
    if (components) {
        CFRelease(components);
    }
    return [base autorelease];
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

// QUIRK (private selector, inference tier): the name is observed at run time, the behaviour is inferred from the public API.
// The most preferred entry of `available` for the preferred-language list, as CFBundleCopyLocalizationsForPreferences ranks them
// (the same ranking +[NSBundle preferredLocalizationsFromArray:forPreferences:] returns); nil preferences are passed through
// (CFBundle then uses the user's languages); nil when `available` is empty. forUsage: and options: have no public meaning and are ignored.
+ (NSString *)mostPreferredLanguageOf:(NSArray *)available withPreferredLanguages:(NSArray *)preferred forUsage:(NSUInteger)usage options:(NSUInteger)options
{
    if ([available count] == 0) {
        return nil;
    }
    CFArrayRef ranked = CFBundleCopyLocalizationsForPreferences((CFArrayRef)available, (CFArrayRef)preferred);
    NSString *best = [(NSArray *)ranked count] > 0 ? [[(NSArray *)ranked objectAtIndex:0] retain] : nil;
    if (ranked) {
        CFRelease(ranked);
    }
    return [best autorelease];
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
        static __NSCFLocale *placeholderLocale = nil;
        static __CFOnceToken once = 0L;
        CF_ONCE_BEGIN(once)
            placeholderLocale = ___CFAllocateObject([__NSCFLocale class]);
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

// self is the shared placeholder from +allocWithZone:, which must not be released.
- (id)initWithCoder:(NSCoder *)aDecoder
{
    if (![aDecoder allowsKeyedCoding])
    {
        [NSException raise:NSInvalidArgumentException format:@"NSLocale does not support non keyed coders"];
        return nil;
    }
    NSString *identifier = [aDecoder decodeObjectOfClass:objc_lookUpClass("NSString") forKey:@"NS.identifier"];
    // Archived property-list values are not checked against the classes passed to
    // -decodeObjectOfClass:forKey:, so the identifier's type is checked here.
    if (![identifier isKindOfClass:objc_lookUpClass("NSString")])
    {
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
    return [other isKindOfClass:[NSLocale class]] && [[self localeIdentifier] isEqual:[other localeIdentifier]];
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
