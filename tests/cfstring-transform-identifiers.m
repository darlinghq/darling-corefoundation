// Copyright (C) 2026 Lubos Dolezel
//
// CFStringTransform takes any ICU transform ID besides its constants (CFMutableString documentation), and NSMutableArray
// refuses nil. Expected values: macOS 26.7.3.
#import <Foundation/Foundation.h>

static int failures;

static void transform(NSString *text, NSString *identifier, BOOL reverse, NSString *expected)
{
	NSString *result = [text stringByApplyingTransform:identifier reverse:reverse];
	BOOL ok = result == expected || [result isEqualToString:expected];
	printf("%s: %s%s\n", ok ? "ok" : "FAIL", [identifier UTF8String], reverse ? " reversed" : "");
	failures += !ok;
}

static void check(const char *what, BOOL ok)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	failures += !ok;
}

static BOOL raises(void (*action)(NSMutableArray *), NSMutableArray *array)
{
	@try { action(array); }
	@catch (NSException *e) { return [[e name] isEqualToString:NSInvalidArgumentException]; }
	return NO;
}

static void add(NSMutableArray *a) { id none = nil; [a addObject:none]; }
static void insert(NSMutableArray *a) { id none = nil; [a insertObject:none atIndex:0]; }
static void replace(NSMutableArray *a) { id none = nil; [a replaceObjectAtIndex:0 withObject:none]; }

int main(void)
{
	@autoreleasepool {
		NSString *mixed = @"Ab \u00e9\u03b1";
		transform(@"U+1F600", @"Any-Hex", YES, @"\U0001F600");
		transform(@"U+0023U+FE0FU+20E3", @"Any-Hex", YES, @"#\ufe0f\u20e3");
		transform(@"&#65;\\u0042", @"Any-Hex", YES, @"AB");
		transform(@"U+41", @"Any-Hex", YES, @"U+41");
		transform(@"A\u00e9", @"Any-Hex", NO, @"\\u0041\\u00E9");
		transform(@"A\U0001F600", @"Any-Hex/Unicode", NO, @"U+0041U+1F600");
		transform(@"", @"Any-Hex", YES, @"");
		transform(mixed, @"Any-Upper", NO, @"AB \u00c9\u0391");
		transform(mixed, @"Any-Upper", YES, @"ab \u00e9\u03b1");
		transform(mixed, @"upper", NO, @"AB \u00c9\u0391");
		transform(mixed, @" Any-Upper ", NO, @"AB \u00c9\u0391");
		transform(mixed, @"Any-Upper;", NO, @"AB \u00c9\u0391");
		transform(mixed, @"[a-z] Upper", NO, @"AB \u00e9\u03b1");
		transform(mixed, @"Any-Latin; Latin-ASCII; Lower", NO, @"ab ea");
		transform(mixed, @"NFD; [:Nonspacing Mark:] Remove; NFC", NO, @"Ab e\u03b1");
		transform(@"\uff21\u30ab", (NSString *)kCFStringTransformFullwidthHalfwidth, NO, @"A\uff76");
		transform(mixed, @"", NO, nil);
		transform(mixed, @";", NO, nil);
		transform(mixed, @"a > b;", NO, nil);
		transform(mixed, @"Bogus-Latin", NO, nil);

		CFMutableStringRef text = CFStringCreateMutableCopy(NULL, 0, CFSTR("abcdef"));
		CFRange range = CFRangeMake(1, 3);
		check("a range", CFStringTransform(text, &range, CFSTR("Any-Hex/Unicode"), false) && range.location == 1 && range.length == 18
			&& [(NSString *)text isEqualToString:@"aU+0062U+0063U+0064ef"]);
		range = CFRangeMake(1, 3);
		check("an unknown transform leaves the range alone", !CFStringTransform(text, &range, CFSTR("nonsense"), false)
			&& range.location == 1 && range.length == 3);
		CFRelease(text);

		NSMutableArray *array = [NSMutableArray arrayWithObject:@"x"];
		check("addObject: nil raises", raises(add, array));
		check("insertObject: nil raises", raises(insert, array));
		check("replaceObjectAtIndex: nil raises", raises(replace, array));
		check("the array is unchanged", [array isEqual:[NSArray arrayWithObject:@"x"]]);
	}
	printf("%s\n", failures ? "FAILED" : "ALL PASSED");
	return failures != 0;
}
