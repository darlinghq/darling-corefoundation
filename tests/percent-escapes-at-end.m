// Replacing percent escapes does not ask for a character past the end of the string.
//
// characterAtIndex: raises an exception if the index lies beyond the end of the string:
// https://developer.apple.com/documentation/foundation/nsstring/characteratindex:
// A subclass that does so must give the same result as any other string, also with an escape at the end.
//
// clang percent-escapes-at-end.m -framework Foundation -o percent-escapes-at-end && ./percent-escapes-at-end
#import <Foundation/Foundation.h>

@interface StrictString : NSString
{
    NSString *_contents;
}
@end

@implementation StrictString

- (id)initWithContents:(NSString *)contents
{
    if ((self = [super init]))
    {
        _contents = [contents copy];
    }
    return self;
}

- (void)dealloc
{
    [_contents release];
    [super dealloc];
}

- (NSUInteger)length
{
    return [_contents length];
}

- (unichar)characterAtIndex:(NSUInteger)index
{
    if (index >= [_contents length])
    {
        [NSException raise:NSRangeException format:@"character %lu of %lu", (unsigned long)index, (unsigned long)[_contents length]];
    }
    return [_contents characterAtIndex:index];
}

@end

int main(void)
{
    static const struct
    {
        NSString *string, *expected;
    } cases[] = {
        {@"a%20", @"a "},
        {@"%41%42", @"AB"},
        {@"%E9", @"\u00e9"},
        {@"a%20b", @"a b"},
        {@"plain", @"plain"},
        {@"a%2", nil},
        {@"a%", nil},
    };
    int failures = 0;

    @autoreleasepool
    {
        for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); i++)
        {
            NSString *string = [[[StrictString alloc] initWithContents:cases[i].string] autorelease];
            NSString *result = nil;
            const char *reason = NULL;
            @try
            {
                result = [(id)CFURLCreateStringByReplacingPercentEscapesUsingEncoding(NULL, (CFStringRef)string, CFSTR(""), kCFStringEncodingISOLatin1) autorelease];
            }
            @catch (NSException *exception)
            {
                reason = [[exception reason] UTF8String];
            }
            if (reason != NULL || (result != cases[i].expected && ![result isEqualToString:cases[i].expected]))
            {
                printf("FAIL '%s': %s\n", [cases[i].string UTF8String], reason ? reason : result ? [result UTF8String] : "nil");
                failures++;
            }
        }
    }
    printf("%d of %zu strings failed\n", failures, sizeof(cases) / sizeof(*cases));
    return failures != 0;
}
