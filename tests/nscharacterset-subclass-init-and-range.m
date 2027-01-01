#import <Foundation/Foundation.h>
#import <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>

static int gFailures = 0;

#define CHECK(cond, msg, ...) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL: " msg "\n", ##__VA_ARGS__); \
        gFailures++; \
    } \
} while (0)

static int gSubDeallocs = 0;
static int gMutSubDeallocs = 0;

@interface TrackedCharSet : NSCharacterSet {
@public
    unichar _ch;
    int _magic;
    int _copyCalls;
    int _mutCopyCalls;
}
- (id)initWithChar:(unichar)ch;
@end

@implementation TrackedCharSet
- (id)initWithChar:(unichar)ch
{
    self = [super init];
    if (self != nil)
    {
        _ch = ch;
        _magic = 0x5A5A5A5A;
    }
    return self;
}
- (void)dealloc
{
    gSubDeallocs++;
    [super dealloc];
}
- (BOOL)characterIsMember:(unichar)aCharacter { return aCharacter == _ch; }
- (BOOL)longCharacterIsMember:(UTF32Char)aCharacter { return aCharacter == (UTF32Char)_ch; }
- (NSData *)bitmapRepresentation
{
    NSMutableData *d = [NSMutableData dataWithLength:8192];
    uint8_t *b = (uint8_t *)[d mutableBytes];
    b[_ch >> 3] |= (uint8_t)(1u << (_ch & 7));
    return d;
}
- (NSCharacterSet *)invertedSet
{
    return [[[TrackedCharSet alloc] initWithChar:(unichar)(_ch + 1)] autorelease];
}
- (id)copyWithZone:(NSZone *)zone
{
    (void)zone;
    _copyCalls++;
    return [[TrackedCharSet alloc] initWithChar:_ch];
}
- (id)mutableCopyWithZone:(NSZone *)zone
{
    (void)zone;
    _mutCopyCalls++;
    NSMutableCharacterSet *m = [[NSMutableCharacterSet alloc] init];
    [m addCharactersInRange:NSMakeRange(_ch, 1)];
    return m;
}
@end

@interface TrackedMutCharSet : NSMutableCharacterSet {
@public
    int _tag;
}
- (id)initWithTag:(int)tag;
@end

@implementation TrackedMutCharSet
- (id)initWithTag:(int)tag
{
    self = [super init];
    if (self != nil) _tag = tag;
    return self;
}
- (void)dealloc
{
    gMutSubDeallocs++;
    [super dealloc];
}
- (BOOL)characterIsMember:(unichar)aCharacter { return aCharacter == 'z'; }
@end

typedef struct {
    int count;
    int failOn;
} FailAllocState;

static void *failAllocate(CFIndex allocSize, CFOptionFlags hint, void *info)
{
    (void)hint;
    FailAllocState *st = (FailAllocState *)info;
    st->count++;
    if (st->count == st->failOn)
    {
        return NULL;
    }
    return malloc((size_t)(allocSize > 0 ? allocSize : 1));
}

static void failDeallocate(void *ptr, void *info)
{
    (void)info;
    free(ptr);
}

static void testSubclassInitAndBridging(void)
{
    /* 1. Placeholder [[NSCharacterSet alloc] init] and [[NSMutableCharacterSet alloc] init] still work */
    NSCharacterSet *emptyImm = [[NSCharacterSet alloc] init];
    CHECK(emptyImm != nil && ![emptyImm characterIsMember:'a'], "placeholder NSCharacterSet init failed");
    [emptyImm release];

    NSMutableCharacterSet *emptyMut = [[NSMutableCharacterSet alloc] init];
    CHECK(emptyMut != nil && ![emptyMut characterIsMember:'a'], "placeholder NSMutableCharacterSet init failed");
    [emptyMut addCharactersInString:@"a"];
    CHECK([emptyMut characterIsMember:'a'], "placeholder NSMutableCharacterSet not mutable");
    [emptyMut release];

    /* 2. Custom NSCharacterSet and NSMutableCharacterSet subclasses preserve self & ivars */
    gSubDeallocs = 0;
    gMutSubDeallocs = 0;
    @autoreleasepool {
        TrackedCharSet *cs = [[TrackedCharSet alloc] initWithChar:'#'];
        CHECK([cs isMemberOfClass:[TrackedCharSet class]] && cs->_ch == '#' && cs->_magic == 0x5A5A5A5A,
              "TrackedCharSet init replaced self or corrupted ivars");
        CHECK([cs characterIsMember:'#'] && ![cs characterIsMember:'a'], "TrackedCharSet membership wrong");

        /* CFCharacterSetCreateCopy dispatches -copy (not -mutableCopy) */
        CFCharacterSetRef cp = CFCharacterSetCreateCopy(kCFAllocatorDefault, (CFCharacterSetRef)cs);
        CHECK(cp != NULL && cs->_copyCalls == 1 && cs->_mutCopyCalls == 0 &&
              [(id)cp isMemberOfClass:[TrackedCharSet class]],
              "CFCharacterSetCreateCopy called mutableCopy or wrong class (copy=%d mutCopy=%d)",
              cs->_copyCalls, cs->_mutCopyCalls);
        CFRelease(cp);

        /* CFCharacterSetCreateMutableCopy dispatches -mutableCopy */
        CFMutableCharacterSetRef mcp = CFCharacterSetCreateMutableCopy(kCFAllocatorDefault, (CFCharacterSetRef)cs);
        CHECK(mcp != NULL && cs->_mutCopyCalls == 1 && CFCharacterSetIsCharacterMember(mcp, '#'),
              "CFCharacterSetCreateMutableCopy failed");
        CFRelease(mcp);

        /* CFCharacterSetCreateInvertedSet & CreateBitmapRepresentation follow +1 Create Rule across pool drain */
        CFCharacterSetRef inv = NULL;
        CFDataRef bmp = NULL;
        @autoreleasepool {
            inv = CFCharacterSetCreateInvertedSet(kCFAllocatorDefault, (CFCharacterSetRef)cs);
            bmp = CFCharacterSetCreateBitmapRepresentation(kCFAllocatorDefault, (CFCharacterSetRef)cs);
        }
        CHECK(inv != NULL && [(id)inv isMemberOfClass:[TrackedCharSet class]] &&
              [(NSCharacterSet *)inv characterIsMember:(unichar)('#' + 1)],
              "CFCharacterSetCreateInvertedSet ObjC bridging failed");
        CHECK(bmp != NULL && CFDataGetLength(bmp) == 8192 &&
              ((CFDataGetBytePtr(bmp)['#' >> 3] & (1u << ('#' & 7))) != 0),
              "CFCharacterSetCreateBitmapRepresentation ObjC bridging failed");
        if (inv) CFRelease(inv);
        if (bmp) CFRelease(bmp);
        [cs release];

        TrackedMutCharSet *mcs = [[TrackedMutCharSet alloc] initWithTag:777];
        CHECK([mcs isMemberOfClass:[TrackedMutCharSet class]] && mcs->_tag == 777 && [mcs characterIsMember:'z'],
              "TrackedMutCharSet init replaced self");
        [mcs release];
    }
    CHECK(gSubDeallocs == 3 && gMutSubDeallocs == 1,
          "subclass dealloc counts wrong (sub=%d mutSub=%d)", gSubDeallocs, gMutSubDeallocs);

    /* 3. [mutableSet copy] / CFCharacterSetCreateCopy(mutableSet) returns an IMMUTABLE set (BMP + non-BMP + intersect) */
    NSMutableCharacterSet *m = [NSMutableCharacterSet characterSetWithCharactersInString:@"abc"];
    [m addCharactersInRange:NSMakeRange(0x1F600, 2)];
    NSCharacterSet *imm = [m copy];
    CHECK([imm classForKeyedArchiver] == [NSCharacterSet class],
          "[mutable copy] remained mutable (classForKeyedArchiver=%s)",
          [NSStringFromClass([imm classForKeyedArchiver]) UTF8String]);
    [(NSMutableCharacterSet *)imm addCharactersInString:@"z"];
    CHECK(![imm characterIsMember:'z'] && [imm longCharacterIsMember:0x1F600], "[mutable copy] allowed mutation or lost non-BMP");
    CFCharacterSetRef imm2 = CFCharacterSetCreateCopy(kCFAllocatorDefault, (CFCharacterSetRef)imm);
    CHECK(imm2 == (CFCharacterSetRef)imm, "CFCharacterSetCreateCopy on immutable copy did not retain in-place");
    CFRelease(imm2);
    [m invert];
    NSCharacterSet *immInvCopy = [m copy];
    NSMutableCharacterSet *lhs = [NSMutableCharacterSet characterSetWithRange:NSMakeRange(0x1F600, 4)];
    [lhs formIntersectionWithCharacterSet:immInvCopy];
    CHECK(![lhs longCharacterIsMember:0x1F600] && ![lhs longCharacterIsMember:0x1F601] &&
          [lhs longCharacterIsMember:0x1F602] && ![immInvCopy longCharacterIsMember:0x1F600],
          "intersect with immutable inverted non-BMP copy failed");
    [immInvCopy release];
    [imm release];
}

static void testRangeMergeAndEqualityAndOOM(void)
{
    /* 1. Inverted range removeCharactersInRange: at firstChar (must use __CFMax, not __CFMin) */
    CFMutableCharacterSetRef invR = CFCharacterSetCreateMutableCopy(
        kCFAllocatorDefault,
        (CFCharacterSetRef)[NSCharacterSet characterSetWithRange:NSMakeRange('a', 10)]);
    CFCharacterSetInvert(invR);
    CFCharacterSetRemoveCharactersInRange(invR, CFRangeMake('a', 3));
    CHECK(!CFCharacterSetIsCharacterMember(invR, 'a') && !CFCharacterSetIsCharacterMember(invR, 'd') &&
          !CFCharacterSetIsCharacterMember(invR, 'j') && CFCharacterSetIsCharacterMember(invR, 'k'),
          "inverted range remove prefix shrank excluded range (__CFMin bug)");
    CFCharacterSetRemoveCharactersInRange(invR, CFRangeMake('a', 20));
    CHECK(!CFCharacterSetIsCharacterMember(invR, 'k') && !CFCharacterSetIsCharacterMember(invR, 't') &&
          CFCharacterSetIsCharacterMember(invR, 'u'),
          "inverted range remove longer prefix failed to extend excluded range");
    CFRelease(invR);

    /* 2. Superset range starting before firstChar (both Add and inverted Remove) */
    CFMutableCharacterSetRef addR = CFCharacterSetCreateMutable(kCFAllocatorDefault);
    CFCharacterSetAddCharactersInRange(addR, CFRangeMake('a' + 10, 5));
    CFCharacterSetAddCharactersInRange(addR, CFRangeMake('a' + 5, 20));
    CHECK(CFCharacterSetIsCharacterMember(addR, 'a' + 5) &&
          CFCharacterSetIsCharacterMember(addR, 'a' + 14) &&
          CFCharacterSetIsCharacterMember(addR, 'a' + 15) &&
          CFCharacterSetIsCharacterMember(addR, 'a' + 24) &&
          !CFCharacterSetIsCharacterMember(addR, 'a' + 25),
          "CFCharacterSetAddCharactersInRange dropped tail of superset range");
    CFRelease(addR);

    CFMutableCharacterSetRef remSup = CFCharacterSetCreateMutable(kCFAllocatorDefault);
    CFCharacterSetAddCharactersInRange(remSup, CFRangeMake('a' + 10, 5));
    CFCharacterSetInvert(remSup);
    CFCharacterSetRemoveCharactersInRange(remSup, CFRangeMake('a' + 5, 20));
    CHECK(!CFCharacterSetIsCharacterMember(remSup, 'a' + 5) &&
          !CFCharacterSetIsCharacterMember(remSup, 'a' + 15) &&
          !CFCharacterSetIsCharacterMember(remSup, 'a' + 24) &&
          CFCharacterSetIsCharacterMember(remSup, 'a' + 25),
          "CFCharacterSetRemoveCharactersInRange dropped tail of superset range");
    CFRelease(remSup);

    /* 3. __CFCharacterSetEqual plane 16 (0x100000..0x10FFFF) checks */
    CFCharacterSetRef r16 = CFCharacterSetCreateWithCharactersInRange(kCFAllocatorDefault, CFRangeMake(0x100000, 1));
    CFMutableCharacterSetRef emptyBmp = CFCharacterSetCreateMutable(kCFAllocatorDefault);
    CFCharacterSetAddCharactersInRange(emptyBmp, CFRangeMake('a', 1));
    CFCharacterSetRemoveCharactersInRange(emptyBmp, CFRangeMake('a', 1));
    CHECK(!CFEqual(r16, emptyBmp), "CFEqual ignored plane 16 difference vs empty bitmap");
    CFCharacterSetAddCharactersInRange(emptyBmp, CFRangeMake(0x100000, 1));
    CHECK(CFEqual(r16, emptyBmp), "CFEqual failed on equal plane 16 sets");

    CFMutableCharacterSetRef letterPlus16 = CFCharacterSetCreateMutableCopy(
        kCFAllocatorDefault, CFCharacterSetGetPredefined(kCFCharacterSetLetter));
    CFCharacterSetAddCharactersInRange(letterPlus16, CFRangeMake(0x100000, 1));
    CHECK(!CFEqual(CFCharacterSetGetPredefined(kCFCharacterSetLetter), letterPlus16),
          "CFEqual ignored plane 16 difference vs builtin set");
    CFRelease(letterPlus16);
    CFRelease(r16);
    CFRelease(emptyBmp);

    /* 4. __CFCharacterSetEqual empty string set vs inverted-annex & allocated-empty annex bitmaps */
    CFCharacterSetRef pureEmpty = CFCharacterSetCreateWithCharactersInString(kCFAllocatorDefault, CFSTR(""));
    CFMutableCharacterSetRef invThenCleared = CFCharacterSetCreateMutable(kCFAllocatorDefault);
    CFCharacterSetInvert(invThenCleared);
    CFCharacterSetRemoveCharactersInRange(invThenCleared, CFRangeMake(0, 0x110000));
    CHECK(CFEqual(pureEmpty, invThenCleared),
          "CFEqual(empty string, inverted-then-cleared) returned false");
    CFCharacterSetAddCharactersInRange(invThenCleared, CFRangeMake(0x100000, 1));
    CHECK(!CFEqual(pureEmpty, invThenCleared),
          "CFEqual(empty string, inverted-then-cleared + plane 16 char) returned true");
    CFRelease(invThenCleared);

    CFMutableCharacterSetRef clearedAnnex = CFCharacterSetCreateMutable(kCFAllocatorDefault);
    CFCharacterSetAddCharactersInRange(clearedAnnex, CFRangeMake(0x10000, 2));
    CFCharacterSetRemoveCharactersInRange(clearedAnnex, CFRangeMake(0x10000, 2));
    CHECK(CFEqual(pureEmpty, clearedAnnex), "CFEqual(empty string, allocated zero annex plane) returned false");
    CFRelease(clearedAnnex);
    CFRelease(pureEmpty);

    /* Non-BMP range add/remove on ClassString sets */
    CFMutableCharacterSetRef strNonBmp = CFCharacterSetCreateMutableCopy(
        kCFAllocatorDefault, (CFCharacterSetRef)[NSCharacterSet characterSetWithCharactersInString:@"ab"]);
    CFCharacterSetAddCharactersInRange(strNonBmp, CFRangeMake(0x1F600, 2));
    CHECK(CFCharacterSetIsLongCharacterMember(strNonBmp, 0x1F600) &&
          CFCharacterSetIsLongCharacterMember(strNonBmp, 0x1F601) &&
          CFCharacterSetIsCharacterMember(strNonBmp, 'a'),
          "non-BMP AddCharactersInRange on ClassString set failed");
    CFRelease(strNonBmp);

    CFMutableCharacterSetRef invStrNonBmp = CFCharacterSetCreateMutableCopy(
        kCFAllocatorDefault, (CFCharacterSetRef)[NSCharacterSet characterSetWithCharactersInString:@"ab"]);
    CFCharacterSetInvert(invStrNonBmp);
    CFCharacterSetRemoveCharactersInRange(invStrNonBmp, CFRangeMake(0x1F600, 2));
    CHECK(!CFCharacterSetIsLongCharacterMember(invStrNonBmp, 0x1F600) &&
          !CFCharacterSetIsLongCharacterMember(invStrNonBmp, 0x1F601) &&
          CFCharacterSetIsLongCharacterMember(invStrNonBmp, 0x1F602),
          "non-BMP RemoveCharactersInRange on inverted ClassString set failed");
    CFRelease(invStrNonBmp);

    /* 5. CFCharacterSetCreateWithCharactersInString OOM returns NULL cleanly */
    FailAllocState st = { 0, 2 };
    CFAllocatorContext ctx = { 0, &st, NULL, NULL, NULL, failAllocate, NULL, failDeallocate, NULL };
    CFAllocatorRef failAlloc = CFAllocatorCreate(kCFAllocatorDefault, &ctx);
    CFCharacterSetRef oomSet = CFCharacterSetCreateWithCharactersInString(failAlloc, CFSTR("abc"));
    CHECK(oomSet == NULL, "CFCharacterSetCreateWithCharactersInString did not return NULL on OOM");
    CFRelease(failAlloc);
}

int main(void)
{
    @autoreleasepool {
        testSubclassInitAndBridging();
        testRangeMergeAndEqualityAndOOM();
    }
    if (gFailures != 0)
    {
        fprintf(stderr, "TOTAL FAILURES: %d\n", gFailures);
        return 1;
    }
    puts("ALL PASSED");
    return 0;
}
