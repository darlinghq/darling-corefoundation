//
//  NSTaggedPointerString.m
//  CoreFoundation
//
//  Short immutable ASCII strings that are kept in the pointer itself.
//

#import "NSStringInternal.h"
#import "CFInternal.h"
#import "ForFoundationOnly.h"

#if OBJC_HAVE_TAGGED_POINTERS

// QUIRK: equal short immutable strings are the same object, however they were made. Not documented. Evidence: black-box
// observation on macOS 26.7.3, arm64 (tier 2): up to 7 characters of ASCII, up to 9 from a set of 64 characters and up to
// 11 from a set of 32. Compile-time constants, mutable strings and the empty string are not such objects.
// Test: tests/nsstring-tagged-pointer.m
//
// The payload is the length in the low 4 bits, below 7 characters of 8 bits, 9 of 6 bits or 11 of 5 bits. The class is
// NSString's only after Foundation has made it so and registered it; no such string is made before that.

#define MAX_LENGTH 11

// The smaller set comes first, so that both sets share the codes.
static const char characters[64] = " .0134CIMRSTacdefghijklmnoprstux" "-/256789ABDEFGHJKLNOPUVWXY_bvwyz";

// Code + 1 of each character of the larger set, 0 for the others
static const uint8_t codes[256] = {
    [' '] = 1, ['.'] = 2, ['0'] = 3, ['1'] = 4, ['3'] = 5, ['4'] = 6, ['C'] = 7, ['I'] = 8,
    ['M'] = 9, ['R'] = 10, ['S'] = 11, ['T'] = 12, ['a'] = 13, ['c'] = 14, ['d'] = 15, ['e'] = 16,
    ['f'] = 17, ['g'] = 18, ['h'] = 19, ['i'] = 20, ['j'] = 21, ['k'] = 22, ['l'] = 23, ['m'] = 24,
    ['n'] = 25, ['o'] = 26, ['p'] = 27, ['r'] = 28, ['s'] = 29, ['t'] = 30, ['u'] = 31, ['x'] = 32,
    ['-'] = 33, ['/'] = 34, ['2'] = 35, ['5'] = 36, ['6'] = 37, ['7'] = 38, ['8'] = 39, ['9'] = 40,
    ['A'] = 41, ['B'] = 42, ['D'] = 43, ['E'] = 44, ['F'] = 45, ['G'] = 46, ['H'] = 47, ['J'] = 48,
    ['K'] = 49, ['L'] = 50, ['N'] = 51, ['O'] = 52, ['P'] = 53, ['U'] = 54, ['V'] = 55, ['W'] = 56,
    ['X'] = 57, ['Y'] = 58, ['_'] = 59, ['b'] = 60, ['v'] = 61, ['w'] = 62, ['y'] = 63, ['z'] = 64,
};

CF_INLINE unsigned bitsPerCharacter(CFIndex length) {
    return length <= 7 ? 8 : length <= 9 ? 6 : 5;
}

CF_PRIVATE CFStringRef __CFStringCreateTagged(const uint8_t *bytes, CFIndex length) {
    static Boolean registered = false;
    if (length == 0 || length > MAX_LENGTH) return NULL;
    if (!registered) {
        if (!_objc_taggedPointersEnabled() || _objc_getClassForTag(OBJC_TAG_NSString) == Nil) return NULL;
        registered = true;
    }

    unsigned bits = bitsPerCharacter(length);
    uintptr_t payload = 0;
    for (CFIndex i = 0; i < length; i++) {
        unsigned code = bytes[i];
        if (bits == 8) {
            if (code > 127) return NULL;
        } else {
            code = codes[code];
            if (code == 0 || code > (1U << bits)) return NULL;
            code--;
        }
        payload = payload << bits | code;
    }
    return (CFStringRef)_objc_makeTaggedPointer(OBJC_TAG_NSString, payload << 4 | length);
}

CF_INLINE NSUInteger taggedLength(id string) {
    return _objc_getTaggedPointerValue(string) & 15;
}

static NSUInteger getTaggedCharacters(id string, uint8_t buffer[MAX_LENGTH]) {
    uintptr_t payload = _objc_getTaggedPointerValue(string);
    NSUInteger length = payload & 15;
    unsigned bits = bitsPerCharacter(length);
    payload >>= 4;
    for (NSUInteger i = length; i-- > 0; payload >>= bits) {
        unsigned code = payload & ((1U << bits) - 1);
        buffer[i] = bits == 8 ? code : characters[code];
    }
    return length;
}

// Room for the results of UTF8String. An object for each result would cost more than the string. The buffer is in the
// autorelease pool that was the innermost one when it was made. Inner pools are drained first, so it lives at least as
// long as the pool of each call that takes room from it.
#define BUFFER_STRINGS 32

CF_PRIVATE
@interface NSTaggedPointerStringBuffer : NSObject
{
@public
    NSUInteger used;
    char strings[BUFFER_STRINGS][MAX_LENGTH + 1];
}
@end

static __thread NSTaggedPointerStringBuffer *currentBuffer;

@implementation NSTaggedPointerStringBuffer

- (void)dealloc
{
    if (currentBuffer == self)
    {
        currentBuffer = nil;
    }
    [super dealloc];
}

@end

CF_PRIVATE
@interface NSTaggedPointerString : __NSCFType
@end

@implementation NSTaggedPointerString

SINGLETON_RR()

- (id)copyWithZone:(NSZone *)zone
{
    return self;
}

- (NSUInteger)length
{
    return taggedLength(self);
}

- (unichar)characterAtIndex:(NSUInteger)index
{
    uint8_t buffer[MAX_LENGTH];
    NSUInteger length = getTaggedCharacters(self, buffer);
    if (index >= length)
    {
        [NSException raise:NSRangeException format:@"Index %lu out of bounds; string length %lu", (unsigned long)index, (unsigned long)length];
    }
    return buffer[index];
}

- (void)getCharacters:(unichar *)characters range:(NSRange)range
{
    uint8_t buffer[MAX_LENGTH];
    NSUInteger length = getTaggedCharacters(self, buffer);
    if (range.location > length || range.length > length - range.location)
    {
        [NSException raise:NSRangeException format:@"Range {%lu, %lu} out of bounds; string length %lu", (unsigned long)range.location, (unsigned long)range.length, (unsigned long)length];
    }
    for (NSUInteger i = 0; i < range.length; i++)
    {
        characters[i] = buffer[range.location + i];
    }
}

- (BOOL)getCString:(char *)bytes maxLength:(NSUInteger)maxLength encoding:(NSStringEncoding)encoding
{
    return CFStringGetCString((CFStringRef)self, bytes, maxLength, CFStringConvertNSStringEncodingToEncoding(encoding));
}

- (BOOL)_getCString:(char *)bytes maxLength:(NSUInteger)maxLength encoding:(CFStringEncoding)encoding
{
    uint8_t buffer[MAX_LENGTH];
    NSUInteger length = getTaggedCharacters(self, buffer);
    if (!__CFStringEncodingIsSupersetOfASCII(encoding))
    {
        return [super getCString:bytes maxLength:maxLength + 1 encoding:CFStringConvertEncodingToNSStringEncoding(encoding)];
    }
    if (length > maxLength)
    {
        return NO;
    }
    memcpy(bytes, buffer, length);
    bytes[length] = '\0';
    return YES;
}

- (const char *)UTF8String
{
    NSTaggedPointerStringBuffer *buffer = currentBuffer;
    if (buffer == nil || buffer->used == BUFFER_STRINGS)
    {
        buffer = currentBuffer = [[[NSTaggedPointerStringBuffer alloc] init] autorelease];
    }
    char *bytes = buffer->strings[buffer->used++];
    getTaggedCharacters(self, (uint8_t *)bytes);
    return bytes;
}

- (NSUInteger)hash
{
    uint8_t buffer[MAX_LENGTH];
    NSUInteger length = getTaggedCharacters(self, buffer);
    return CFStringHashCString(buffer, length);
}

- (BOOL)isEqualToString:(NSString *)other
{
    if (self == (id)other)
    {
        return YES;
    }
    // Two different tagged pointers are never equal strings.
    if (other == nil || _objc_isTaggedPointer(other) || CFStringGetLength((CFStringRef)other) != taggedLength(self))
    {
        return NO;
    }
    uint8_t buffer[MAX_LENGTH];
    unichar characters[MAX_LENGTH];
    NSUInteger length = getTaggedCharacters(self, buffer);
    CFStringGetCharacters((CFStringRef)other, CFRangeMake(0, length), characters);
    for (NSUInteger i = 0; i < length; i++)
    {
        if (characters[i] != buffer[i])
        {
            return NO;
        }
    }
    return YES;
}

- (NSStringEncoding)fastestEncoding
{
    return NSASCIIStringEncoding;
}

- (NSStringEncoding)smallestEncoding
{
    return NSASCIIStringEncoding;
}

- (CFStringEncoding)_fastestEncodingInCFStringEncoding
{
    return kCFStringEncodingASCII;
}

- (CFStringEncoding)_smallestEncodingInCFStringEncoding
{
    return kCFStringEncodingASCII;
}

- (BOOL)_encodingCantBeStoredInEightBitCFString
{
    return NO;
}

@end

#endif
