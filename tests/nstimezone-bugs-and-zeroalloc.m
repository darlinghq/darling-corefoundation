// SPDX-License-Identifier: GPL-3.0-or-later
// Guest test for NSTimeZone fixes: nil guards, subclass equality and factory
// dispatch, base -abbreviation/-hash/-isEqual:/-description, localizedName with
// nil locale, and __NSTimeZone description formatting.
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures = 0;

static void check(const char *name, BOOL ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok)
        failures++;
}

@interface TZSub : NSTimeZone {
    NSString *_name;
    NSData *_data;
}
- (id)initWithName:(NSString *)name data:(NSData *)data;
@end

@implementation TZSub
- (id)initWithName:(NSString *)name data:(NSData *)data
{
    if ((self = [super init]) != nil) {
        _name = [name copy];
        _data = [data copy];
    }
    return self;
}
- (void)dealloc
{
    [_name release];
    [_data release];
    [super dealloc];
}
- (NSString *)name { return _name; }
- (NSData *)data { return _data; }
- (NSInteger)secondsFromGMTForDate:(NSDate *)aDate { (void)aDate; return 3600; }
- (NSString *)abbreviationForDate:(NSDate *)aDate { (void)aDate; return @"TEST"; }
- (BOOL)isDaylightSavingTimeForDate:(NSDate *)aDate { (void)aDate; return NO; }
- (NSTimeInterval)daylightSavingTimeOffsetForDate:(NSDate *)aDate { (void)aDate; return 0.0; }
- (NSDate *)nextDaylightSavingTimeTransitionAfterDate:(NSDate *)aDate { (void)aDate; return nil; }
@end

@interface TZFactorySub : TZSub
@end
@implementation TZFactorySub
- (id)initWithName:(NSString *)tzName
{
    return [self initWithName:tzName data:[NSData data]];
}
@end

int main(void)
{
    @autoreleasepool {
        // 1. Nil and unknown factory guards.
        check("timeZoneWithAbbreviation:nil returns nil", [NSTimeZone timeZoneWithAbbreviation:nil] == nil);
        check("timeZoneWithAbbreviation:unknown returns nil", [NSTimeZone timeZoneWithAbbreviation:@"NO_SUCH_TZ"] == nil);
        check("timeZoneWithAbbreviation:UTC returns zone", [NSTimeZone timeZoneWithAbbreviation:@"UTC"] != nil);
        check("timeZoneWithName:nil returns nil", [NSTimeZone timeZoneWithName:nil] == nil);
        check("timeZoneWithName:nil data:nil returns nil", [NSTimeZone timeZoneWithName:nil data:nil] == nil);
        check("timeZoneWithName:GMT data:nil returns nil", [NSTimeZone timeZoneWithName:@"GMT" data:nil] == nil);

        // 2. +timeZoneWithName: respects subclasses.
        TZFactorySub *fsub = [TZFactorySub timeZoneWithName:@"SubZone"];
        check("timeZoneWithName: respects subclass", [fsub isKindOfClass:[TZFactorySub class]]);

        // 3. Base subclass methods and cross-class equality.
        NSTimeZone *gmt = [NSTimeZone timeZoneForSecondsFromGMT:0];
        TZSub *subSame = [[[TZSub alloc] initWithName:[gmt name] data:[gmt data]] autorelease];
        TZSub *subDiff = [[[TZSub alloc] initWithName:@"Other" data:[gmt data]] autorelease];
        TZSub *subEmptyData = [[[TZSub alloc] initWithName:@"Same" data:[NSData data]] autorelease];
        TZSub *subNilData = [[[TZSub alloc] initWithName:@"Same" data:nil] autorelease];
        TZSub *subNilName = [[[TZSub alloc] initWithName:nil data:[NSData data]] autorelease];
        check("base abbreviation works", [[subSame abbreviation] isEqualToString:@"TEST"]);
        check("base hash matches name hash", [subSame hash] == [[gmt name] hash]);
        check("cfTZ isEqual: custom subclass", [gmt isEqual:subSame] && ![gmt isEqual:subDiff]);
        check("custom subclass isEqual: cfTZ", [subSame isEqual:gmt] && ![subDiff isEqual:gmt]);
        check("empty data != nil data symmetrically", ![subEmptyData isEqualToTimeZone:subNilData] && ![subNilData isEqualToTimeZone:subEmptyData]);
        check("nil name != non-nil name symmetrically", ![subNilName isEqualToTimeZone:subEmptyData] && ![subEmptyData isEqualToTimeZone:subNilName]);
        check("isEqual:nil and non-TZ return NO", ![gmt isEqual:nil] && ![gmt isEqual:@"GMT"] && ![subSame isEqual:nil] && ![subSame isEqual:@"GMT"]);
        check("isEqualToTimeZone:nil returns NO", ![gmt isEqualToTimeZone:nil] && ![subSame isEqualToTimeZone:nil]);

        // 4. description and localizedName:locale:nil.
        NSString *subDesc = [subSame description];
        check("base description formats offset", [subDesc rangeOfString:@"TEST"].location != NSNotFound && [subDesc rangeOfString:@"3600"].location != NSNotFound);
        NSString *gmtDesc = [gmt description];
        check("__NSTimeZone description non-empty", gmtDesc != nil && [gmtDesc rangeOfString:@"GMT"].location != NSNotFound);
        NSString *loc = [gmt localizedName:NSTimeZoneNameStyleStandard locale:nil];
        check("localizedName:locale:nil does not crash", loc == nil || [loc isKindOfClass:[NSString class]]);

        // 5. No-arg queries on __NSTimeZone.
        check("__NSTimeZone GMT offset is 0", [gmt secondsFromGMT] == 0);
        check("__NSTimeZone GMT not DST", ![gmt isDaylightSavingTime] && [gmt daylightSavingTimeOffset] == 0.0);
        check("__NSTimeZone GMT abbrev non-nil", [gmt abbreviation] != nil);
        check("__NSTimeZone GMT nextDST is nil", [gmt nextDaylightSavingTimeTransition] == nil);

        printf("%s\n", failures ? "FAILED" : "ALL-PASS");
        return failures != 0;
    }
}
