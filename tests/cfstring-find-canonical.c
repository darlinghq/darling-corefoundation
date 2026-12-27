/* Copyright (C) 2026 Lubos Dolezel */
/* CFStringFind with kCFCompareNonliteral: canonically equivalent sequences match, other characters do not. With
   "-d" it prints the results of searches over generated strings, to compare two builds. */
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static CFRange find(const UniChar *s, CFIndex n, const UniChar *t, CFIndex m, CFOptionFlags options)
{
	CFStringRef string = CFStringCreateWithCharacters(NULL, s, n);
	CFStringRef target = CFStringCreateWithCharacters(NULL, t, m);
	CFRange found = CFRangeMake(kCFNotFound, 0);
	if (!CFStringFindWithOptions(string, target, CFRangeMake(0, n), options, &found))
		found = CFRangeMake(kCFNotFound, 0);
	CFRelease(string);
	CFRelease(target);
	return found;
}

static void expect(const char *what, const UniChar *s, CFIndex n, const UniChar *t, CFIndex m, long location, long length)
{
	CFRange found = find(s, n, t, m, kCFCompareNonliteral);
	if (found.location != location || found.length != length) {
		printf("FAIL %s: {%ld, %ld}\n", what, (long)found.location, (long)found.length);
		failures++;
	}
}

#define U(...) (const UniChar[]){__VA_ARGS__}, (CFIndex)(sizeof((UniChar[]){__VA_ARGS__}) / sizeof(UniChar))

/* Plain letters and letters of other scripts, combining marks, precomposed forms, singletons, Hangul, surrogates. */
static const UniChar pool[] = {'a', 'e', '/', 0x105, 0x301, 0x327, 0xE1, 0xE9, 0x410, 0x435, 0x451, 0x308, 0x212B, 0xC5,
	0x30A, 'A', 0x4E00, 0xF900, 0x1100, 0x1161, 0x11A8, 0xAC00, 0xAC01, 0xD834, 0xDD5E, 0x34F, 0x200D, 0x928, 0x93C,
	0x929, 0x9C7, 0x9BE, 0x9CB, 0x3B1, 0x3AC};

static void generated(void)
{
	static const CFOptionFlags options[] = {kCFCompareNonliteral, kCFCompareNonliteral | kCFCompareBackwards,
		kCFCompareNonliteral | kCFCompareAnchored, kCFCompareNonliteral | kCFCompareAnchored | kCFCompareBackwards};
	unsigned long long hash = 1469598103934665603ULL, hits = 0;
	UniChar s[12], t[5];
	srandom(1);
	for (int i = 0; i < 2000000; i++) {
		CFIndex count = sizeof pool / sizeof *pool, few = 2 + random() % 5, base = random() % count;
		CFIndex n = 1 + random() % 12, m = 1 + random() % 4;
		/* A few neighbouring characters of the pool, so that matches happen. */
		for (CFIndex j = 0; j < n; j++) s[j] = pool[(base + random() % few) % count];
		for (CFIndex j = 0; j < m; j++) t[j] = pool[(base + random() % few) % count];
		CFRange r = find(s, n, t, m, options[i % 4]);
		hits += r.location != kCFNotFound;
		hash = (hash ^ (unsigned long long)(r.location + 2)) * 1099511628211ULL;
		hash = (hash ^ (unsigned long long)r.length) * 1099511628211ULL;
	}
	printf("searches 2000000 found %llu hash %016llx\n", hits, hash);
}

int main(int argc, char **argv)
{
	expect("plain", U(0x105, 'b', 'c'), U('b', 'c'), 1, 2);
	expect("other letter", U(0x410, 0x435), U(0x451), kCFNotFound, 0);
	expect("composed target", U(0x105, 'e', 0x301), U(0xE9), 1, 2);
	expect("composed string", U(0x105, 0xE9), U('e', 0x301), 1, 1);
	expect("mark order", U(0x105, 'a', 0x301, 0x327), U('a', 0x327, 0x301), 1, 3);
	expect("singleton", U(0x105, 0x212B), U(0xC5), 1, 1);
	expect("hangul", U(0x105, 0xAC00), U(0x1100, 0x1161), 1, 1);
	expect("mark after match", U(0x105, 'e', 0x301), U('e'), kCFNotFound, 0);
	if (argc > 1 && !strcmp(argv[1], "-d"))
		generated();
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
