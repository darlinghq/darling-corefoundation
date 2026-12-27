/* Copyright (C) 2026 Lubos Dolezel */
/* CFStringFind with kCFCompareNonliteral around U+200D ZERO WIDTH JOINER. The cases under "older" are answers of macOS
   10.14.4 that 26.7.3 changed; run with -n to leave them out on a newer macOS. */
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <string.h>

static int failures;
static CFStringCompareFlags options = kCFCompareNonliteral;

static void expect(const char *what, const UniChar *s, CFIndex n, const UniChar *t, CFIndex m, long location, long length)
{
	CFStringRef string = CFStringCreateWithCharacters(NULL, s, n);
	CFStringRef target = CFStringCreateWithCharacters(NULL, t, m);
	CFRange found = CFRangeMake(kCFNotFound, 0);
	if (!CFStringFindWithOptions(string, target, CFRangeMake(0, n), options, &found))
		found = CFRangeMake(kCFNotFound, 0);
	if (found.location != location || found.length != length) {
		printf("FAIL %s: {%ld, %ld}\n", what, (long)found.location, (long)found.length);
		failures++;
	}
	CFRelease(string);
	CFRelease(target);
}

#define U(...) (const UniChar[]){__VA_ARGS__}, (CFIndex)(sizeof((UniChar[]){__VA_ARGS__}) / sizeof(UniChar))
#define ZWJ 0x200D

int main(int argc, char **argv)
{
	expect("letter before joiner", U('a', ZWJ), U('a'), 0, 1);
	expect("first of two", U('a', ZWJ, 'a'), U('a'), 0, 1);
	expect("accented letter", U(0xE9, ZWJ), U(0xE9), 0, 1);
	expect("composed target", U('e', 0x301, ZWJ), U(0xE9), 0, 2);
	expect("ideograph", U(0x4E00, ZWJ), U(0x4E00), 0, 1);
	expect("first of an emoji sequence", U(0xD83D, 0xDC68, ZWJ, 0xD83D, 0xDC69), U(0xD83D, 0xDC68), 0, 2);
	expect("joiner not reordered", U(ZWJ, 0x93C), U(0x93C, ZWJ), kCFNotFound, 0);
	expect("joiner keeps marks apart", U('a', 0x301, ZWJ, 0x327), U('a', 0x327, ZWJ, 0x301), kCFNotFound, 0);
	expect("mark around joiner", U(0x301, ZWJ, 0x301), U(0x301, ZWJ), kCFNotFound, 0);

	expect("a joiner before a joiner", U(ZWJ, ZWJ), U(ZWJ), 1, 1);
	expect("after the grapheme joiner the sequence holds", U(0x928, 0x34F, ZWJ, 0x928), U(ZWJ), kCFNotFound, 0);

	options = kCFCompareDiacriticInsensitive;
	expect("diacritics ignored: letter before joiner", U('a', ZWJ), U('a'), 0, 1);
	expect("diacritics ignored: joiner is not ignored", U(0x628), U(0x628, ZWJ), kCFNotFound, 0);
	expect("diacritics ignored: skin tone", U('a', 0xD83C, 0xDFFD), U('a'), 0, 1);
	expect("diacritics ignored: skin tone in the target", U(' '), U(' ', 0xD83C, 0xDFFD), 0, 1);
	options = kCFCompareNonliteral;
	expect("skin tone extends", U(' ', 0xD83C, 0xDFFD), U(' '), kCFNotFound, 0);

	if (!(argc > 1 && !strcmp(argv[1], "-n"))) {
		/* older */
		expect("Devanagari before joiner", U(0x928, ZWJ), U(0x928), 0, 1);
		expect("digit before joiner", U('1', ZWJ), U('1'), 0, 1);
		expect("ending in the joiner", U('a', ZWJ, 'a'), U('a', ZWJ), 0, 2);
		expect("the joiner itself", U('a', ZWJ, 'a'), U(ZWJ), 1, 1);
		expect("after a virama the sequence holds", U(0x915, 0x94D, ZWJ, 0x937), U(0x915, 0x94D, ZWJ), kCFNotFound, 0);
	}
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
