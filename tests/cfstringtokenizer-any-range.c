// Copyright (C) 2026 Lubos Dolezel
//
// CFStringTokenizer without a string and with ranges that are not within the string.
// All expected values were seen on macOS 26.7.3.
#include <CoreFoundation/CoreFoundation.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void check(const char *label, CFStringTokenizerRef tokenizer, const char *expected)
{
	char found[200] = "none";
	size_t used = 0;
	int count = 0;
	while (tokenizer != NULL && count++ < 12 && CFStringTokenizerAdvanceToNextToken(tokenizer) != kCFStringTokenizerTokenNone) {
		CFRange token = CFStringTokenizerGetCurrentTokenRange(tokenizer);
		used += snprintf(found + used, sizeof(found) - used, "%s%ld+%ld", used ? " " : "", (long)token.location,
		                 (long)token.length);
	}
	int ok = tokenizer != NULL && strcmp(found, expected) == 0;
	printf("%s %s: %s\n", ok ? "PASS" : "FAIL", label, tokenizer != NULL ? found : "no tokenizer");
	failures += !ok;
}

static void range(const char *label, CFStringRef string, CFIndex location, CFIndex length, CFOptionFlags unit,
                  const char *expected)
{
	CFRange asked = CFRangeMake(location, length);
	CFStringTokenizerRef made = CFStringTokenizerCreate(NULL, string, asked, unit, NULL);
	check(label, made, expected);
	if (made != NULL) {
		CFStringTokenizerSetString(made, CFSTR("one two"), CFRangeMake(0, 7));
		check("  another string", made, unit == kCFStringTokenizerUnitWord ? "0+3 4+3"
		      : unit == kCFStringTokenizerUnitLineBreak ? "0+4 4+3"
		      : unit == kCFStringTokenizerUnitWordBoundary ? "0+3 3+1 4+3" : "0+7");
		CFStringTokenizerSetString(made, string, asked);
		check("  set again", made, expected);
		CFRelease(made);
	}
}

int main(void)
{
	// The characters of a constant string are read in place on macOS, so what follows it would be seen there.
	CFMutableStringRef text = CFStringCreateMutable(NULL, 0);
	CFStringAppend(text, CFSTR("ab cd"));

	range("no string, words", NULL, 0, 0, kCFStringTokenizerUnitWord, "none");
	range("no string, sentences", NULL, 0, 0, kCFStringTokenizerUnitSentence, "none");
	range("no string, paragraphs", NULL, 0, 0, kCFStringTokenizerUnitParagraph, "none");
	range("no string, lines", NULL, 0, 0, kCFStringTokenizerUnitLineBreak, "none");
	range("no string, word boundaries", NULL, 0, 0, kCFStringTokenizerUnitWordBoundary, "none");
	range("no string but a length", NULL, 0, 5, kCFStringTokenizerUnitWord, "none");
	range("words past the end", text, 0, 9, kCFStringTokenizerUnitWord, "0+2 3+2");
	range("words from inside past the end", text, 3, 9, kCFStringTokenizerUnitWord, "3+2");
	range("words after the end", text, 7, 2, kCFStringTokenizerUnitWord, "none");
	range("nothing after the end", text, 7, 0, kCFStringTokenizerUnitSentence, "none");
	range("sentences past the end", text, 0, 9, kCFStringTokenizerUnitSentence, "0+9");
	range("sentences after the end", text, 7, 2, kCFStringTokenizerUnitSentence, "7+2");
	range("paragraphs past the end", text, 0, 9, kCFStringTokenizerUnitParagraph, "0+9");
	range("lines past the end", text, 0, 9, kCFStringTokenizerUnitLineBreak, "0+3 3+6");
	range("word boundaries past the end", text, 0, 9, kCFStringTokenizerUnitWordBoundary,
	      "0+2 2+1 3+2 5+1 6+1 7+1 8+1");
	range("negative length", text, 0, -1, kCFStringTokenizerUnitWord, "none");
	range("negative location", text, -1, 3, kCFStringTokenizerUnitWord, "none");
	if (sizeof(CFIndex) > 4)
		range("longest length", text, 0, LONG_MAX, kCFStringTokenizerUnitWord, "none");

	CFRelease(text);
	printf(failures ? "FAILED\n" : "all passed\n");
	return failures != 0;
}
