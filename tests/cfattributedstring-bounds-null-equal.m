// Regression tests for CFAttributedString / __NSCFAttributedString bounds,
// NULL attribute dictionaries, run equality, and longestEffectiveRange clamping.
// Build: clang cfattributedstring-bounds-null-equal.m -framework Foundation
#import <Foundation/Foundation.h>
#include <limits.h>
#include <stdio.h>

@interface AttrSub : NSMutableAttributedString
{
    NSMutableAttributedString *_backing;
    int _addCalls;
    int _setCalls;
}
- (id)initWithString:(NSString *)str;
- (int)addCalls;
- (int)setCalls;
@end

@implementation AttrSub
- (id)initWithString:(NSString *)str
{
    self = [super init];
    if (self != nil)
    {
        _backing = [[NSMutableAttributedString alloc] initWithString:str];
    }
    return self;
}
- (void)dealloc
{
    [_backing release];
    [super dealloc];
}
- (int)addCalls { return _addCalls; }
- (int)setCalls { return _setCalls; }
- (NSString *)string { return [_backing string]; }
- (NSDictionary *)attributesAtIndex:(NSUInteger)loc effectiveRange:(NSRangePointer)range
{
    return [_backing attributesAtIndex:loc effectiveRange:range];
}
- (void)replaceCharactersInRange:(NSRange)range withString:(NSString *)str
{
    [_backing replaceCharactersInRange:range withString:str];
}
- (void)setAttributes:(NSDictionary *)attrs range:(NSRange)range
{
    _setCalls++;
    [_backing setAttributes:attrs range:range];
}
- (void)addAttributes:(NSDictionary *)attrs range:(NSRange)range
{
    _addCalls++;
    [_backing addAttributes:attrs range:range];
}
@end

static int failures = 0;

static void expect(int cond, const char *name, int line)
{
    if (!cond)
    {
        printf("FAIL line %d: %s\n", line, name);
        failures++;
    }
}

#define EXPECT(cond, name) expect((cond), (name), __LINE__)

static int expectExceptionNamed(NSString *expectedName, void (*fn)(NSMutableAttributedString *), NSMutableAttributedString *s)
{
    volatile int caught = 0;
    @try
    {
        fn(s);
    }
    @catch (NSException *ex)
    {
        if ([[ex name] isEqualToString:expectedName])
        {
            caught = 1;
        }
    }
    return caught;
}

static void opSubstringOverflow(NSMutableAttributedString *s)
{
    (void)[s attributedSubstringFromRange:NSMakeRange(NSUIntegerMax, 1)];
}

static void opSubstringOverflow2(NSMutableAttributedString *s)
{
    (void)[s attributedSubstringFromRange:NSMakeRange(1, NSUIntegerMax)];
}

static void opSetAttrsOverflow(NSMutableAttributedString *s)
{
    [s setAttributes:nil range:NSMakeRange(NSUIntegerMax, 1)];
}

static void opAddAttrsNil(NSMutableAttributedString *s)
{
    [s addAttributes:nil range:NSMakeRange(0, 1)];
}

static void opRemoveAttrOverflow(NSMutableAttributedString *s)
{
    [s removeAttribute:@"K" range:NSMakeRange(NSUIntegerMax, 1)];
}

static void opDeleteOverflow(NSMutableAttributedString *s)
{
    [s deleteCharactersInRange:NSMakeRange(NSUIntegerMax, 1)];
}

static void opInsertOOB(NSMutableAttributedString *s)
{
    NSAttributedString *ins = [[[NSAttributedString alloc] initWithString:@"x"] autorelease];
    [s insertAttributedString:ins atIndex:[s length] + 1];
}

static void opInsertMax(NSMutableAttributedString *s)
{
    NSAttributedString *ins = [[[NSAttributedString alloc] initWithString:@"x"] autorelease];
    [s insertAttributedString:ins atIndex:NSUIntegerMax];
}

static void opLongestAttrsOOB(NSMutableAttributedString *s)
{
    NSRange r = NSMakeRange(0, 0);
    (void)[s attributesAtIndex:0 longestEffectiveRange:&r inRange:NSMakeRange(0, [s length] + 1)];
}

static void opLongestAttrsOverflow(NSMutableAttributedString *s)
{
    NSRange r = NSMakeRange(0, 0);
    (void)[s attributesAtIndex:0 longestEffectiveRange:&r inRange:NSMakeRange(1, NSUIntegerMax)];
}

static void opLongestAttrOOB(NSMutableAttributedString *s)
{
    NSRange r = NSMakeRange(0, 0);
    (void)[s attribute:@"K" atIndex:0 longestEffectiveRange:&r inRange:NSMakeRange(2, [s length])];
}

static void opLongestAttrOverflow(NSMutableAttributedString *s)
{
    NSRange r = NSMakeRange(0, 0);
    (void)[s attribute:@"K" atIndex:0 longestEffectiveRange:&r inRange:NSMakeRange(NSUIntegerMax, 1)];
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

    // 1. Out-of-bounds CF attribute queries return NULL and zero *effectiveRange.
    CFAttributedStringRef emptyCF = CFAttributedStringCreate(kCFAllocatorDefault, CFSTR(""), NULL);
    CFRange r = CFRangeMake(99, 99);
    EXPECT(CFAttributedStringGetAttributes(emptyCF, 0, &r) == NULL && r.location == 0 && r.length == 0,
        "empty CFGetAttributes(0) returns NULL and zeros range");
    r = CFRangeMake(99, 99);
    EXPECT(CFAttributedStringGetAttributes(emptyCF, -1, &r) == NULL && r.location == 0 && r.length == 0,
        "empty CFGetAttributes(-1) returns NULL and zeros range");
    r = CFRangeMake(99, 99);
    EXPECT(CFAttributedStringGetAttribute(emptyCF, 0, CFSTR("K"), &r) == NULL && r.location == 0 && r.length == 0,
        "empty CFGetAttribute(0) returns NULL and zeros range");
    r = CFRangeMake(99, 99);
    EXPECT(CFAttributedStringGetAttributesAndLongestEffectiveRange(emptyCF, 0, CFRangeMake(0, 0), &r) == NULL && r.location == 0 && r.length == 0,
        "empty longest attrs returns NULL and {0,0}");
    r = CFRangeMake(99, 99);
    EXPECT(CFAttributedStringGetAttributeAndLongestEffectiveRange(emptyCF, 0, CFSTR("K"), CFRangeMake(0, 0), &r) == NULL && r.location == 0 && r.length == 0,
        "empty longest attr returns NULL and {0,0}");

    CFMutableAttributedStringRef sCF = CFAttributedStringCreateMutable(kCFAllocatorDefault, 0);
    CFAttributedStringReplaceString(sCF, CFRangeMake(0, 0), CFSTR("abcd"));
    CFAttributedStringSetAttribute(sCF, CFRangeMake(0, 4), CFSTR("K"), CFSTR("v1"));
    r = CFRangeMake(99, 99);
    EXPECT(CFAttributedStringGetAttributes(sCF, 4, &r) == NULL && r.location == 0 && r.length == 0,
        "CFGetAttributes(len) returns NULL and zeros range");
    EXPECT(CFAttributedStringGetAttributes(sCF, -1, NULL) == NULL, "CFGetAttributes(-1) is NULL");
    r = CFRangeMake(99, 99);
    EXPECT(CFAttributedStringGetAttribute(sCF, 4, CFSTR("K"), &r) == NULL && r.location == 0 && r.length == 0,
        "CFGetAttribute(len) returns NULL and zeros range");

    // 2. NULL dictionary in CFAttributedStringSetAttributes, NULL attrName in RemoveAttribute,
    //    ObjC subclass dispatch, and NS setAttributes:nil / addAttributes:nil.
    CFAttributedStringSetAttributes(sCF, CFRangeMake(1, 2), NULL, false);
    EXPECT(CFEqual(CFAttributedStringGetAttribute(sCF, 1, CFSTR("K"), NULL), CFSTR("v1")),
        "CFSetAttributes(NULL, false) preserves existing attribute");
    CFAttributedStringRemoveAttribute(sCF, CFRangeMake(0, 4), NULL);
    EXPECT(CFEqual(CFAttributedStringGetAttribute(sCF, 1, CFSTR("K"), NULL), CFSTR("v1")),
        "CFRemoveAttribute(NULL) is a safe no-op");
    CFAttributedStringSetAttributes(sCF, CFRangeMake(1, 2), NULL, true);
    EXPECT(CFAttributedStringGetAttribute(sCF, 1, CFSTR("K"), NULL) == NULL,
        "CFSetAttributes(NULL, true) clears attribute at index 1");
    EXPECT(CFAttributedStringGetAttribute(sCF, 2, CFSTR("K"), NULL) == NULL,
        "CFSetAttributes(NULL, true) clears attribute at index 2");
    EXPECT(CFEqual(CFAttributedStringGetAttribute(sCF, 0, CFSTR("K"), NULL), CFSTR("v1")),
        "CFSetAttributes(NULL, true) keeps index 0");
    EXPECT(CFEqual(CFAttributedStringGetAttribute(sCF, 3, CFSTR("K"), NULL), CFSTR("v1")),
        "CFSetAttributes(NULL, true) keeps index 3");

    NSDictionary *d1 = [NSDictionary dictionaryWithObject:@"v1" forKey:@"K"];
    AttrSub *sub = [[AttrSub alloc] initWithString:@"abcd"];
    [sub setAttributes:d1 range:NSMakeRange(0, 4)];
    int addBefore = [sub addCalls];
    int setBefore = [sub setCalls];
    CFAttributedStringSetAttributes((CFMutableAttributedStringRef)sub, CFRangeMake(1, 2), NULL, false);
    EXPECT([sub addCalls] == addBefore && [@"v1" isEqualToString:[sub attribute:@"K" atIndex:1 effectiveRange:NULL]],
        "CFSetAttributes(subclass, NULL, false) returns early without dispatching addAttributes:nil");
    CFAttributedStringSetAttributes((CFMutableAttributedStringRef)sub, CFRangeMake(1, 2), NULL, true);
    EXPECT([sub setCalls] == setBefore + 1 && [sub attribute:@"K" atIndex:1 effectiveRange:NULL] == nil,
        "CFSetAttributes(subclass, NULL, true) dispatches setAttributes:nil and clears range");

    NSMutableAttributedString *m = [[NSMutableAttributedString alloc] initWithString:@"abcd" attributes:d1];
    EXPECT(expectExceptionNamed(NSInvalidArgumentException, opAddAttrsNil, m),
        "addAttributes:nil raises NSInvalidArgumentException");
    [m setAttributes:nil range:NSMakeRange(1, 2)];
    EXPECT([m attribute:@"K" atIndex:1 effectiveRange:NULL] == nil,
        "setAttributes:nil clears attribute at index 1");
    EXPECT([@"v1" isEqualToString:[m attribute:@"K" atIndex:0 effectiveRange:NULL]],
        "setAttributes:nil keeps index 0");
    EXPECT([@"v1" isEqualToString:[m attribute:@"K" atIndex:3 effectiveRange:NULL]],
        "setAttributes:nil keeps index 3");

    // 3. CFAttributedStringCreateWithSubstring guards negative/OOB/overflow ranges.
    EXPECT(CFAttributedStringCreateWithSubstring(kCFAllocatorDefault, sCF, CFRangeMake(-1, 2)) == NULL,
        "CreateWithSubstring negative location returns NULL");
    EXPECT(CFAttributedStringCreateWithSubstring(kCFAllocatorDefault, sCF, CFRangeMake(1, -1)) == NULL,
        "CreateWithSubstring negative length returns NULL");
    EXPECT(CFAttributedStringCreateWithSubstring(kCFAllocatorDefault, sCF, CFRangeMake(2, 3)) == NULL,
        "CreateWithSubstring OOB returns NULL");
    EXPECT(CFAttributedStringCreateWithSubstring(kCFAllocatorDefault, sCF, CFRangeMake(LONG_MAX, 1)) == NULL,
        "CreateWithSubstring overflow loc returns NULL");
    EXPECT(CFAttributedStringCreateWithSubstring(kCFAllocatorDefault, sCF, CFRangeMake(1, LONG_MAX)) == NULL,
        "CreateWithSubstring overflow len returns NULL");

    // 4. Empty equality after full deletion, re-insertion, no-op end replace, and split adjacent runs.
    CFMutableAttributedStringRef deletedEmpty = CFAttributedStringCreateMutable(kCFAllocatorDefault, 0);
    CFAttributedStringReplaceString(deletedEmpty, CFRangeMake(0, 0), CFSTR("xyz"));
    CFAttributedStringReplaceString(deletedEmpty, CFRangeMake(3, 0), CFSTR(""));
    EXPECT(CFAttributedStringGetLength(deletedEmpty) == 3, "replace empty at end is a safe no-op");
    CFAttributedStringReplaceString(deletedEmpty, CFRangeMake(0, 3), CFSTR(""));
    EXPECT(CFEqual(emptyCF, deletedEmpty), "fresh empty equals deleted-to-empty");
    EXPECT([(NSAttributedString *)emptyCF isEqualToAttributedString:(NSAttributedString *)deletedEmpty],
        "NS isEqualToAttributedString: fresh empty vs deleted-to-empty");
    CFAttributedStringReplaceString(deletedEmpty, CFRangeMake(0, 0), CFSTR("ok"));
    CFAttributedStringSetAttribute(deletedEmpty, CFRangeMake(0, 2), CFSTR("K"), CFSTR("v1"));
    EXPECT(CFAttributedStringGetLength(deletedEmpty) == 2 &&
           CFEqual(CFAttributedStringGetAttribute(deletedEmpty, 1, CFSTR("K"), NULL), CFSTR("v1")),
        "re-insertion after full deletion works cleanly");

    NSDictionary *d2 = [NSDictionary dictionaryWithObject:@"v2" forKey:@"K"];
    NSMutableAttributedString *aba = [[NSMutableAttributedString alloc] initWithString:@"aba" attributes:d1];
    [aba setAttributes:d2 range:NSMakeRange(1, 1)];
    [aba deleteCharactersInRange:NSMakeRange(1, 1)];
    NSAttributedString *aa = [[NSAttributedString alloc] initWithString:@"aa" attributes:d1];
    EXPECT([aba isEqualToAttributedString:aa], "split adjacent identical runs after delete equal single-run");
    EXPECT(CFEqual((CFAttributedStringRef)aba, (CFAttributedStringRef)aa), "CFEqual split runs after delete");

    NSMutableAttributedString *aba2 = [[NSMutableAttributedString alloc] initWithString:@"aba" attributes:d1];
    [aba2 setAttributes:d2 range:NSMakeRange(1, 1)];
    [aba2 setAttributes:d1 range:NSMakeRange(1, 1)];
    NSAttributedString *abaSingle = [[NSAttributedString alloc] initWithString:@"aba" attributes:d1];
    EXPECT([aba2 isEqualToAttributedString:abaSingle], "3-way merge produces equal attributed string");

    NSMutableAttributedString *abaDiff = [[NSMutableAttributedString alloc] initWithString:@"aba" attributes:d1];
    [abaDiff setAttributes:d2 range:NSMakeRange(2, 1)];
    EXPECT(![abaDiff isEqualToAttributedString:abaSingle], "different attributes compare unequal");

    // 5. Longest effective range clamping (disjoint, negative, overflow, past-end, NULL out-param).
    EXPECT(CFAttributedStringGetAttributesAndLongestEffectiveRange(sCF, 0, CFRangeMake(0, 4), NULL) != NULL,
        "CF longest attrs with NULL range ptr succeeds");
    EXPECT(CFEqual(CFAttributedStringGetAttributeAndLongestEffectiveRange(sCF, 0, CFSTR("K"), CFRangeMake(0, 4), NULL), CFSTR("v1")),
        "CF longest attr with NULL range ptr succeeds");
    r = CFRangeMake(99, 99);
    CFTypeRef absentVal = CFAttributedStringGetAttributeAndLongestEffectiveRange(sCF, 2, CFSTR("Missing"), CFRangeMake(0, 0), &r);
    EXPECT(absentVal == NULL && r.location == 0 && r.length == 0,
        "CF longest absent attr with empty disjoint inRange clamps to {0,0}");
    r = CFRangeMake(99, 99);
    (void)CFAttributedStringGetAttributeAndLongestEffectiveRange(sCF, 2, CFSTR("K"), CFRangeMake(0, 1), &r);
    EXPECT(r.location == 0 && r.length == 0,
        "CF longest attr with non-overlapping inRange clamps to {0,0}");
    r = CFRangeMake(99, 99);
    CFDictionaryRef dOut = CFAttributedStringGetAttributesAndLongestEffectiveRange(sCF, 2, CFRangeMake(0, 0), &r);
    EXPECT(dOut != NULL && r.location == 0 && r.length == 0,
        "CF longest attrs with empty disjoint inRange clamps to {0,0}");
    r = CFRangeMake(99, 99);
    (void)CFAttributedStringGetAttributesAndLongestEffectiveRange(sCF, 1, CFRangeMake(-2, 5), &r);
    EXPECT(r.location == 1 && r.length == 2,
        "CF longest attrs with negative inRange.location clamps to [0,3) -> {1,2}");
    r = CFRangeMake(99, 99);
    (void)CFAttributedStringGetAttributesAndLongestEffectiveRange(sCF, 1, CFRangeMake(-10, 5), &r);
    EXPECT(r.location == 0 && r.length == 0,
        "CF longest attrs with fully-negative inRange {-10,5} clamps to {0,0}");
    r = CFRangeMake(99, 99);
    (void)CFAttributedStringGetAttributesAndLongestEffectiveRange(sCF, 1, CFRangeMake(LONG_MIN, LONG_MAX), &r);
    EXPECT(r.location == 0 && r.length == 0,
        "CF longest attrs with {LONG_MIN, LONG_MAX} clamps safely without overflow");
    r = CFRangeMake(99, 99);
    (void)CFAttributedStringGetAttributesAndLongestEffectiveRange(sCF, 1, CFRangeMake(10, 5), &r);
    EXPECT(r.location == 0 && r.length == 0,
        "CF longest attrs with past-end inRange {10,5} clamps to {0,0}");
    r = CFRangeMake(99, 99);
    (void)CFAttributedStringGetAttributesAndLongestEffectiveRange(sCF, 1, CFRangeMake(1, LONG_MAX), &r);
    EXPECT(r.location == 1 && r.length == 2,
        "CF longest attrs with overflowing inRange clamps without overflow");

    NSRange nsR = NSMakeRange(99, 99);
    id nsAbsent = [m attribute:@"Missing" atIndex:2 longestEffectiveRange:&nsR inRange:NSMakeRange(0, 0)];
    EXPECT(nsAbsent == nil && nsR.location == 0 && nsR.length == 0,
        "NS longest absent attr with empty disjoint rangeLimit returns {0,0}");
    nsR = NSMakeRange(99, 99);
    NSDictionary *nsAttrs = [m attributesAtIndex:2 longestEffectiveRange:&nsR inRange:NSMakeRange(0, 0)];
    EXPECT(nsAttrs != nil && nsR.location == 0 && nsR.length == 0,
        "NS longest attrs with empty disjoint rangeLimit returns {0,0}");

    // 6. NSAttributedString range overflow and OOB bounds checks.
    EXPECT(expectExceptionNamed(NSRangeException, opSubstringOverflow, m), "attributedSubstringFromRange: overflow loc raises NSRangeException");
    EXPECT(expectExceptionNamed(NSRangeException, opSubstringOverflow2, m), "attributedSubstringFromRange: overflow len raises NSRangeException");
    EXPECT(expectExceptionNamed(NSRangeException, opSetAttrsOverflow, m), "setAttributes:range: overflow raises NSRangeException");
    EXPECT(expectExceptionNamed(NSRangeException, opRemoveAttrOverflow, m), "removeAttribute:range: overflow raises NSRangeException");
    EXPECT(expectExceptionNamed(NSRangeException, opDeleteOverflow, m), "deleteCharactersInRange: overflow raises NSRangeException");
    EXPECT(expectExceptionNamed(NSRangeException, opInsertOOB, m), "insertAttributedString:atIndex: len+1 raises NSRangeException");
    EXPECT(expectExceptionNamed(NSRangeException, opInsertMax, m), "insertAttributedString:atIndex: NSUIntegerMax raises NSRangeException");
    EXPECT(expectExceptionNamed(NSRangeException, opLongestAttrsOOB, m), "attributesAtIndex:longestEffectiveRange:inRange: OOB raises NSRangeException");
    EXPECT(expectExceptionNamed(NSRangeException, opLongestAttrsOverflow, m), "attributesAtIndex:longestEffectiveRange:inRange: overflow raises NSRangeException");
    EXPECT(expectExceptionNamed(NSRangeException, opLongestAttrOOB, m), "attribute:atIndex:longestEffectiveRange:inRange: OOB raises NSRangeException");
    EXPECT(expectExceptionNamed(NSRangeException, opLongestAttrOverflow, m), "attribute:atIndex:longestEffectiveRange:inRange: overflow raises NSRangeException");

    // Valid insert at end (loc == [self length]) still succeeds.
    NSAttributedString *tail = [[NSAttributedString alloc] initWithString:@"!" attributes:d2];
    [m insertAttributedString:tail atIndex:[m length]];
    EXPECT([[m string] isEqualToString:@"abcd!"], "insertAttributedString:atIndex:len appends cleanly");
    EXPECT([@"v2" isEqualToString:[m attribute:@"K" atIndex:4 effectiveRange:NULL]],
        "insertAttributedString:atIndex:len preserves attributes");

    [tail release];
    [abaDiff release];
    [abaSingle release];
    [aba2 release];
    [aa release];
    [aba release];
    [m release];
    [sub release];
    CFRelease(deletedEmpty);
    CFRelease(sCF);
    CFRelease(emptyCF);
    [pool drain];

    if (failures == 0)
    {
        puts("ALL PASSED");
        return 0;
    }
    printf("FAILED (%d)\n", failures);
    return 1;
}
