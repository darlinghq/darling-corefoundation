//
//  NSTimeZone.m
//  CoreFoundation
//
//  Copyright (c) 2014 Apportable. All rights reserved.
//

#import "NSTimeZoneInternal.h"
#import "NSObjectInternal.h"
#import "CFInternal.h"

NSNotificationName const NSSystemTimeZoneDidChangeNotification = @"kCFTimeZoneSystemTimeZoneDidChangeNotification";

@implementation NSTimeZone

+ (id)allocWithZone:(NSZone *)zone
{
    if (self == [NSTimeZone class])
    {
        return [__NSPlaceholderTimeZone immutablePlaceholder];
    }
    else
    {
        return [super allocWithZone:zone];
    }
}

- (NSString *)name
{
    NSRequestConcreteImplementation();
    return nil;
}

- (NSData *)data
{
    NSRequestConcreteImplementation();
    return nil;
}

- (NSInteger)secondsFromGMTForDate:(NSDate *)aDate
{
    NSRequestConcreteImplementation();
    return 0;
}

- (NSString *)abbreviationForDate:(NSDate *)aDate
{
    NSRequestConcreteImplementation();
    return nil;
}

- (BOOL)isDaylightSavingTimeForDate:(NSDate *)aDate
{
    NSRequestConcreteImplementation();
    return NO;
}

- (NSTimeInterval)daylightSavingTimeOffsetForDate:(NSDate *)aDate
{
    NSRequestConcreteImplementation();
    return 0.0;
}

- (NSDate *)nextDaylightSavingTimeTransitionAfterDate:(NSDate *)aDate
{
    NSRequestConcreteImplementation();
    return nil;
}

- (id)copyWithZone:(NSZone *)zone
{
    // Time zones are immutable, so a copy is the same object.
    return [self retain];
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (CFTypeID)_cfTypeID
{
    return CFTimeZoneGetTypeID();
}

- (BOOL)isNSTimeZone__
{
    return YES;
}

- (NSUInteger)hash
{
    return [[self name] hash];
}

- (BOOL)isEqual:(id)object
{
    if (self == object)
        return YES;
    if (object == nil || ![object isNSTimeZone__])
        return NO;
    return [self isEqualToTimeZone:(NSTimeZone *)object];
}

@end

@implementation NSTimeZone (NSExtendedTimeZone)

+ (NSTimeZone *)systemTimeZone
{
    return [(NSTimeZone *)CFTimeZoneCopySystem() autorelease];
}

+ (void)resetSystemTimeZone
{
    CFTimeZoneResetSystem();
}

+ (NSTimeZone *)defaultTimeZone
{
    return [(NSTimeZone *)CFTimeZoneCopyDefault() autorelease];
}

+ (void)setDefaultTimeZone:(NSTimeZone *)aTimeZone
{
    CFTimeZoneSetDefault((CFTimeZoneRef)aTimeZone);
}

+ (NSTimeZone *)localTimeZone
{
    // The local time zone is the system zone as first seen by the process and,
    // unlike +systemTimeZone, does not follow later changes. It must not read
    // TZ directly: the variable is normally unset.
    static NSTimeZone *localTZ = nil;
    static __CFOnceToken once = 0L;
    CF_ONCE_BEGIN(once)
        localTZ = (NSTimeZone *)CFTimeZoneCopySystem();
    CF_ONCE_END(once);
    return localTZ;
}

+ (NSArray *)knownTimeZoneNames
{
    return [(NSArray *)CFTimeZoneCopyKnownNames() autorelease];
}

+ (NSDictionary *)abbreviationDictionary
{
    return [(NSDictionary *)CFTimeZoneCopyAbbreviationDictionary() autorelease];
}

+ (void)setAbbreviationDictionary:(NSDictionary *)dict
{
    CFTimeZoneSetAbbreviationDictionary((CFDictionaryRef)dict);
}

- (NSInteger)secondsFromGMT
{
    return [self secondsFromGMTForDate:[NSDate date]];
}

- (NSString *)abbreviation
{
    return [self abbreviationForDate:[NSDate date]];
}

- (BOOL)isDaylightSavingTime
{
    return [self isDaylightSavingTimeForDate:[NSDate date]];
}

- (NSTimeInterval)daylightSavingTimeOffset
{
    return [self daylightSavingTimeOffsetForDate:[NSDate date]];
}

- (NSDate *)nextDaylightSavingTimeTransition
{
    return [self nextDaylightSavingTimeTransitionAfterDate:[NSDate date]];
}

- (NSString *)description
{
    NSDate *now = [[NSDate alloc] init];
    NSString *abbrev = nil;
    NSInteger offset = 0;
    @try {
        abbrev = [self abbreviationForDate:now];
        offset = [self secondsFromGMTForDate:now];
    } @finally {
        [now release];
    }
    CFStringRef description = CFStringCreateWithFormat(kCFAllocatorDefault, NULL, CFSTR("%@ (%@) %ld"), [self name], abbrev, (long)offset);
    return [(NSString *)description autorelease];
}

- (BOOL)isEqualToTimeZone:(NSTimeZone *)aTimeZone
{
    if (self == aTimeZone)
        return YES;
    if (aTimeZone == nil)
        return NO;

    NSString *n1 = [self name];
    NSString *n2 = [aTimeZone name];
    if (!(n1 == n2 || (n1 != nil && n2 != nil && [n1 isEqualToString:n2])))
        return NO;

    NSData *d1 = [self data];
    NSData *d2 = [aTimeZone data];
    return (d1 == d2 || (d1 != nil && d2 != nil && [d1 isEqualToData:d2]));
}

- (NSString *)localizedName:(NSTimeZoneNameStyle)style locale:(NSLocale *)locale
{
    NSRequestConcreteImplementation();
    return nil;
}


@end

@implementation NSTimeZone (NSTimeZoneCreation)

+ (id)timeZoneWithName:(NSString *)tzName
{
    return [[[self alloc] initWithName:tzName] autorelease];
}

+ (id)timeZoneWithName:(NSString *)tzName data:(NSData *)aData
{
    return [[[self alloc] initWithName:tzName data:aData] autorelease];
}

+ (id)timeZoneForSecondsFromGMT:(NSInteger)seconds
{
    return [(NSTimeZone *)CFTimeZoneCreateWithTimeIntervalFromGMT(kCFAllocatorDefault, seconds) autorelease];
}

+ (id)timeZoneWithAbbreviation:(NSString *)abbreviation
{
    if (abbreviation == nil)
        return nil;

    CFDictionaryRef dict = CFTimeZoneCopyAbbreviationDictionary();
    if (dict == NULL)
        return nil;

    id result = nil;
    @try {
        CFStringRef name = CFDictionaryGetValue(dict, (CFStringRef)abbreviation);
        if (name != NULL)
        {
            result = [[[self alloc] initWithName:(NSString *)name] autorelease];
        }
    } @finally {
        CFRelease(dict);
    }
    return result;
}


- (id)initWithName:(NSString *)tzName
{
    NSRequestConcreteImplementation();
    [self release];
    return nil;
}

- (id)initWithName:(NSString *)tzName data:(NSData *)aData
{
    NSRequestConcreteImplementation();
    [self release];
    return nil;
}

@end

@implementation __NSPlaceholderTimeZone

+ (id)immutablePlaceholder
{
    static __CFOnceToken once = 0L;
    static __NSPlaceholderTimeZone *placeholder = nil;
    CF_ONCE_BEGIN(once)
        placeholder = [__NSPlaceholderTimeZone alloc];
    CF_ONCE_END(once);
    return placeholder;
}

- (NSDate *)nextDaylightSavingTimeTransitionAfterDate:(NSDate *)aDate
{
    NSRequestConcreteImplementation();
    return nil;
}

- (NSTimeInterval)daylightSavingTimeOffsetForDate:(NSDate *)aDate
{
    NSRequestConcreteImplementation();
    return 0.0;
}

- (BOOL)isDaylightSavingTimeForDate:(NSDate *)aDate
{
    NSRequestConcreteImplementation();
    return NO;
}

- (NSString *)abbreviationForDate:(NSDate *)aDate
{
    NSRequestConcreteImplementation();
    return nil;
}

- (NSInteger)secondsFromGMTForDate:(NSDate *)aDate
{
    NSRequestConcreteImplementation();
    return 0;
}

- (NSData *)data
{
    NSRequestConcreteImplementation();
    return nil;
}

- (NSString *)name
{
    NSRequestConcreteImplementation();
    return nil;
}

SINGLETON_RR()

- (id)init
{
    return nil;
}

- (id)initWithName:(NSString *)name
{
    if (name == nil)
        return nil;
    return (id)CFTimeZoneCreateWithName(kCFAllocatorDefault, (CFStringRef)name, YES);
}

- (id)initWithName:(NSString *)name data:(NSData *)data
{
    return [self __initWithName:name data:data cache:NO];
}

- (id)__initWithName:(NSString *)name data:(NSData *)data cache:(BOOL)shouldCache
{
    if (name == nil || data == nil)
        return nil;
    (void)shouldCache;
    return (id)CFTimeZoneCreate(kCFAllocatorDefault, (CFStringRef)name, (CFDataRef)data);
}

@end

@implementation __NSTimeZone

- (NSString *)localizedName:(NSTimeZoneNameStyle)style locale:(NSLocale *)locale
{
    CFLocaleRef cfLocale = (CFLocaleRef)locale;
    BOOL releaseLocale = NO;
    if (cfLocale == NULL)
    {
        cfLocale = CFLocaleCopyCurrent();
        if (cfLocale == NULL)
            return nil;
        releaseLocale = YES;
    }
    CFStringRef res = NULL;
    @try {
        res = CFTimeZoneCopyLocalizedName((CFTimeZoneRef)self, (CFTimeZoneNameStyle)style, cfLocale);
    } @finally {
        if (releaseLocale)
            CFRelease(cfLocale);
    }
    return [(NSString *)res autorelease];
}

- (NSDate *)nextDaylightSavingTimeTransitionAfterDate:(NSDate *)aDate
{
    CFAbsoluteTime time = CFTimeZoneGetNextDaylightSavingTimeTransition((CFTimeZoneRef)self, [aDate timeIntervalSinceReferenceDate]);
    return (time == 0) ? nil : [NSDate dateWithTimeIntervalSinceReferenceDate:time];
}

- (NSDate *)nextDaylightSavingTimeTransition
{
    CFAbsoluteTime time = CFTimeZoneGetNextDaylightSavingTimeTransition((CFTimeZoneRef)self, CFAbsoluteTimeGetCurrent());
    return (time == 0.0) ? nil : [NSDate dateWithTimeIntervalSinceReferenceDate:time];
}

- (NSTimeInterval)daylightSavingTimeOffsetForDate:(NSDate *)aDate
{
    return CFTimeZoneGetDaylightSavingTimeOffset((CFTimeZoneRef)self, [aDate timeIntervalSinceReferenceDate]);
}

- (NSTimeInterval)daylightSavingTimeOffset
{
    return CFTimeZoneGetDaylightSavingTimeOffset((CFTimeZoneRef)self, CFAbsoluteTimeGetCurrent());
}

- (BOOL)isDaylightSavingTimeForDate:(NSDate *)aDate
{
    return CFTimeZoneIsDaylightSavingTime((CFTimeZoneRef)self, [aDate timeIntervalSinceReferenceDate]);
}

- (BOOL)isDaylightSavingTime
{
    return CFTimeZoneIsDaylightSavingTime((CFTimeZoneRef)self, CFAbsoluteTimeGetCurrent()) ? YES : NO;
}

- (NSString *)abbreviationForDate:(NSDate *)aDate
{
    if (aDate == nil)
    {
        return nil;
    }

    CFStringRef abbreviation = CFTimeZoneCopyAbbreviation((CFTimeZoneRef)self, [aDate timeIntervalSinceReferenceDate]);
    return [(NSString *)abbreviation autorelease];
}

- (NSString *)description
{
    CFAbsoluteTime now = CFAbsoluteTimeGetCurrent();
    CFStringRef abbrev = CFTimeZoneCopyAbbreviation((CFTimeZoneRef)self, now);
    CFStringRef description = NULL;
    @try {
        long offset = (long)CFTimeZoneGetSecondsFromGMT((CFTimeZoneRef)self, now);
        description = CFStringCreateWithFormat(kCFAllocatorDefault, NULL, CFSTR("%@ (%@) %ld"), [self name], abbrev, offset);
    } @finally {
        if (abbrev != NULL)
            CFRelease(abbrev);
    }
    return [(NSString *)description autorelease];
}

- (NSString *)abbreviation
{
    CFStringRef abbreviation = CFTimeZoneCopyAbbreviation((CFTimeZoneRef)self, CFAbsoluteTimeGetCurrent());
    return [(NSString *)abbreviation autorelease];
}

- (NSInteger)secondsFromGMTForDate:(NSDate *)aDate
{
    return CFTimeZoneGetSecondsFromGMT((CFTimeZoneRef)self, [aDate timeIntervalSinceReferenceDate]);
}

- (NSInteger)secondsFromGMT
{
    return (NSInteger)CFTimeZoneGetSecondsFromGMT((CFTimeZoneRef)self, CFAbsoluteTimeGetCurrent());
}

- (NSData *)data
{
    return (NSData *)CFTimeZoneGetData((CFTimeZoneRef)self);
}

- (NSString *)name
{
    return (NSString *)CFTimeZoneGetName((CFTimeZoneRef)self);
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

- (BOOL)isEqual:(id)obj
{
    if (self == obj)
    {
        return YES;
    }
    if (obj == nil)
    {
        return NO;
    }
    if ([obj class] == [self class])
    {
        return CFEqual((CFTypeRef)self, (CFTypeRef)obj) ? YES : NO;
    }
    if ([obj isNSTimeZone__])
    {
        return [self isEqualToTimeZone:(NSTimeZone *)obj];
    }
    return NO;
}

@end
