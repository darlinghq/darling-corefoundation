//
//  NSAttributedString.m
//  CoreFoundation
//
//  Copyright (c) 2014 Apportable. All rights reserved.
//

#import "NSAttributedStringInternal.h"
#import "NSObjectInternal.h"
#import <objc/runtime.h>

extern Boolean _CFAttributedStringIsMutable(CFAttributedStringRef aStr);

// These are in Foundation
/*
@implementation NSAttributedString

@end

@implementation NSMutableAttributedString

@end
*/

@implementation __NSCFAttributedString

+ (BOOL)automaticallyNotifiesObserversForKey:(NSString *)key
{
    return NO;
}

static BOOL _rangeCheckRange(__NSCFAttributedString *self, NSRange range)
{
    NSUInteger length = [self length];
    if (range.location > length || range.length > length - range.location)
    {
        [NSException raise:NSRangeException format:@"range (%lu,%lu) beyond NSAttributedString bounds (%lu)",
            (unsigned long)range.location, (unsigned long)range.length, (unsigned long)length];
        return NO;
    }
    return YES;
}

#define RANGE_CHECK_RANGE(val) if (!_rangeCheckRange(self, range)) return val;

static BOOL _rangeCheckIndex(__NSCFAttributedString *self, NSUInteger index)
{
    // The attribute lookup of the underlying CFAttributedString crashes for an index equal to the length, which
    // macOS rejects as well (black-box observation on macOS 26.7.3 and 10.14.4: NSRangeException).
    if (index >= [self length])
    {
        [NSException raise:NSRangeException format:@"index (%lu) beyond NSAttributedString bounds (%lu)", (unsigned long)index, (unsigned long)[self length]];
        return NO;
    }
    return YES;
}

#define RANGE_CHECK_INDEX() if (!_rangeCheckIndex(self, index)) return 0;

- (void)removeAttribute:(NSString *)name range:(NSRange)range
{
    RANGE_CHECK_RANGE();
    CFAttributedStringRemoveAttribute((CFMutableAttributedStringRef)self, CFRangeMake(range.location, range.length), (CFStringRef) name);
}

- (void)addAttribute:(NSString *)name value:(id)value range:(NSRange)range
{
    NSDictionary *d = [NSDictionary dictionaryWithObject:value forKey:name];
    [self addAttributes:d range:range];
}

- (void)addAttributes:(NSDictionary *)attrs range:(NSRange)range
{
    if (attrs == nil)
    {
        [NSException raise:NSInvalidArgumentException format:@"nil attributes dictionary"];
        return;
    }
    RANGE_CHECK_RANGE();
    CFAttributedStringSetAttributes((CFMutableAttributedStringRef)self, CFRangeMake(range.location, range.length), (CFDictionaryRef)attrs, false);
}

- (void)setAttributedString:(NSAttributedString *)attrString
{
    CFAttributedStringReplaceAttributedString((CFMutableAttributedStringRef)self, CFRangeMake(0, [self length]), (CFAttributedStringRef)attrString);
}
- (void)deleteCharactersInRange:(NSRange)range
{
    RANGE_CHECK_RANGE();
    CFAttributedStringReplaceString((CFMutableAttributedStringRef)self, CFRangeMake(range.location, range.length), CFSTR("")); 
}

- (void)appendAttributedString:(NSAttributedString *)attrString
{
    CFAttributedStringReplaceAttributedString((CFMutableAttributedStringRef)self, CFRangeMake([self length], 0), (CFAttributedStringRef)attrString);
}

- (void)insertAttributedString:(NSAttributedString *)attrString atIndex:(NSUInteger)loc
{
    if (!_rangeCheckRange(self, NSMakeRange(loc, 0)))
    {
        return;
    }
    CFAttributedStringReplaceAttributedString((CFMutableAttributedStringRef)self, CFRangeMake(loc, 0), (CFAttributedStringRef)attrString);
}
- (void)replaceCharactersInRange:(NSRange)range withAttributedString:(NSAttributedString *)attrString
{
    RANGE_CHECK_RANGE();
    CFAttributedStringReplaceAttributedString((CFMutableAttributedStringRef)self, CFRangeMake(range.location, range.length), (CFAttributedStringRef)attrString);
}

- (void)setAttributes:(NSDictionary *)attributes range:(NSRange)range
{
    RANGE_CHECK_RANGE();
    CFAttributedStringSetAttributes((CFMutableAttributedStringRef)self, CFRangeMake(range.location, range.length), (CFDictionaryRef)attributes, true);
}

- (void)replaceCharactersInRange:(NSRange)range withString:(NSString *)string
{
    RANGE_CHECK_RANGE();
    CFAttributedStringReplaceString((CFMutableAttributedStringRef)self, CFRangeMake(range.location, range.length), (CFStringRef)string);
}

- (Class)classForCoder
{
    // Mutable strings archive as NSMutableAttributedString so that they
    // decode as mutable.
    if (_CFAttributedStringIsMutable((CFAttributedStringRef)self))
    {
        return [objc_getClass("NSMutableAttributedString") self];
    }
    return [objc_getClass("NSAttributedString") self];
}

- (id)mutableCopyWithZone:(NSZone *)zone
{
    return (id)CFAttributedStringCreateMutableCopy(kCFAllocatorSystemDefault, 0, (CFAttributedStringRef)self);
}

- (id)copyWithZone:(NSZone *)zone
{
    return (id)CFAttributedStringCreateCopy(kCFAllocatorSystemDefault, (CFAttributedStringRef)self);
}

- (NSAttributedString *)attributedSubstringFromRange:(NSRange)range
{
    RANGE_CHECK_RANGE(nil);

    NSAttributedString *res = (NSAttributedString *) CFAttributedStringCreateWithSubstring(
        kCFAllocatorSystemDefault, (CFAttributedStringRef) self,
        CFRangeMake(range.location, range.length));

    if (range.length == 0 && res == nil)
    {
        // Core Foundation returns NULL/nil here, but Foundation returns an empty attributed string
        res = [[objc_getClass("NSAttributedString") alloc] initWithString: @""];
    }
    return [res autorelease];
}

- (NSDictionary *)attributesAtIndex:(NSUInteger)index longestEffectiveRange:(NSRangePointer)range inRange:(NSRange)rangeLimit
{
    RANGE_CHECK_INDEX();
    if (!_rangeCheckRange(self, rangeLimit))
    {
        return nil;
    }
    return (NSDictionary *)CFAttributedStringGetAttributesAndLongestEffectiveRange((CFAttributedStringRef)self, index,
        CFRangeMake(rangeLimit.location, rangeLimit.length), (CFRange *)range);
}

- (id)attribute:(NSString *)attrName atIndex:(NSUInteger)index longestEffectiveRange:(NSRangePointer)range inRange:(NSRange)rangeLimit
{
    RANGE_CHECK_INDEX();
    if (!_rangeCheckRange(self, rangeLimit))
    {
        return nil;
    }
    return (id)CFAttributedStringGetAttributeAndLongestEffectiveRange((CFAttributedStringRef)self, index,
        (CFStringRef)attrName, CFRangeMake(rangeLimit.location, rangeLimit.length), (CFRange *)range);
}

 - (id)attribute:(NSString *)attrName atIndex:(NSUInteger)index effectiveRange:(NSRangePointer)rangePtr
{
    RANGE_CHECK_INDEX();
    return CFAttributedStringGetAttribute((CFAttributedStringRef)self, index, (CFStringRef)attrName, (CFRange *)rangePtr);
}

- (NSUInteger)length
{
    return CFAttributedStringGetLength((CFAttributedStringRef)self);
}

- (NSDictionary *)attributesAtIndex:(NSUInteger)index effectiveRange:(NSRangePointer)aRange
{
    RANGE_CHECK_INDEX();
    return (NSDictionary *)CFAttributedStringGetAttributes((CFAttributedStringRef)self, index, (CFRange *)aRange);
}

- (NSString *)string
{
    return (NSString *)CFAttributedStringGetString((CFAttributedStringRef)self);
}

- (BOOL)isEqual:(id)other
{
    if (other == nil)
    {
        return NO;
    }
    return CFEqual((CFAttributedStringRef)self, (CFAttributedStringRef)other);
}

- (BOOL)isEqualToAttributedString:(NSAttributedString *)other
{
    if (other == nil)
    {
        return NO;
    }
    return CFEqual((CFAttributedStringRef)self, (CFAttributedStringRef)other);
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
    CFRelease(self);
}

- (id)retain
{
    return CFRetain(self);
}

@end
