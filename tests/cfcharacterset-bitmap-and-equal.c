// Copyright (C) 2026 Darling Team
//
// Guest test: CFCharacterSet bitmap annex plane bounds, duplicate plane replacement,
// CFEqual range/string equality, and out-of-range long character lookup.
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void report(const char *name, Boolean ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok)
        failures++;
}

static CFCharacterSetRef make_bitmap_set(const uint8_t *buf, CFIndex len)
{
    CFDataRef data = CFDataCreate(kCFAllocatorDefault, buf, len);
    if (!data)
        return NULL;
    CFCharacterSetRef set = CFCharacterSetCreateWithBitmapRepresentation(kCFAllocatorDefault, data);
    CFRelease(data);
    return set;
}

int main(void)
{
    const CFIndex planeSize = 8192;
    uint8_t *buf = calloc(1, (size_t)(planeSize + 2 * (1 + planeSize)));
    if (!buf)
        return 1;

    const uint8_t bad[] = { 0, 17, 32, 255 };
    for (int i = 0; i < 4; i++) {
        buf[planeSize] = bad[i];
        CFCharacterSetRef s = make_bitmap_set(buf, planeSize + 1 + planeSize);
        report("invalid bitmap plane rejected", s == NULL);
        if (s) CFRelease(s);
    }

    buf[planeSize] = 1;
    buf[planeSize + 1] = 0x01; /* U+10000 */
    buf[planeSize + 1 + planeSize] = 16;
    buf[planeSize + 1 + planeSize + 1] = 0x02; /* U+100001 */
    CFCharacterSetRef valid = make_bitmap_set(buf, planeSize + 2 * (1 + planeSize));
    report("planes 1 and 16 accepted", valid != NULL);
    if (valid) {
        report("plane 1 and 16 membership", CFCharacterSetIsLongCharacterMember(valid, 0x10000) &&
               CFCharacterSetIsLongCharacterMember(valid, 0x100001));
        report("out-of-range 0x200000 and 0x210000 safe",
               !CFCharacterSetIsLongCharacterMember(valid, 0x200000) &&
               !CFCharacterSetIsLongCharacterMember(valid, 0x210000));
        CFRelease(valid);
    }

    buf[planeSize + 1 + planeSize] = 1;
    buf[planeSize + 1 + planeSize + 1] = 0x04; /* U+10002 replaces U+10000 */
    CFCharacterSetRef sdup = make_bitmap_set(buf, planeSize + 2 * (1 + planeSize));
    report("duplicate plane 1 replaces bits",
           sdup != NULL && !CFCharacterSetIsLongCharacterMember(sdup, 0x10000) &&
           CFCharacterSetIsLongCharacterMember(sdup, 0x10002));
    if (sdup) CFRelease(sdup);

    CFCharacterSetRef r1 = CFCharacterSetCreateWithCharactersInRange(kCFAllocatorDefault, CFRangeMake('a', 1));
    CFCharacterSetRef r100 = CFCharacterSetCreateWithCharactersInRange(kCFAllocatorDefault, CFRangeMake('a', 100));
    CFCharacterSetRef r1i = CFCharacterSetCreateInvertedSet(kCFAllocatorDefault, r1);
    report("range {a,1} != {a,100} and != inverted", !CFEqual(r1, r100) && !CFEqual(r1, r1i));
    CFRelease(r1); CFRelease(r100); CFRelease(r1i);

    CFCharacterSetRef sa = CFCharacterSetCreateWithCharactersInString(kCFAllocatorDefault, CFSTR("a"));
    CFCharacterSetRef sab = CFCharacterSetCreateWithCharactersInString(kCFAllocatorDefault, CFSTR("ab"));
    CFCharacterSetRef se = CFCharacterSetCreateWithCharactersInString(kCFAllocatorDefault, CFSTR(""));
    CFCharacterSetRef saab = CFCharacterSetCreateWithCharactersInString(kCFAllocatorDefault, CFSTR("aab"));
    CFCharacterSetRef sabb = CFCharacterSetCreateWithCharactersInString(kCFAllocatorDefault, CFSTR("abb"));
    report("string equality cases", !CFEqual(sa, sab) && !CFEqual(sab, sa) && !CFEqual(se, sa) && CFEqual(saab, sabb));
    CFRelease(sa); CFRelease(sab); CFRelease(se); CFRelease(saab); CFRelease(sabb);

    free(buf);
    printf("%s\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
