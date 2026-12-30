//
//  CFStringTransform.c
//  CoreFoundation
//
//  Copyright (c) 2014 Apportable. All rights reserved.
//

#include "CFString.h"
#include "CFOnce.h"
#include <unicode/utrans.h>
#if !DARLING_NO_LIBDISPATCH
#include <dispatch/dispatch.h>
#endif
#include <stdio.h>

#define BUFFER_SIZE 256

// the ) is not a typo, these are the expected values...
const CFStringRef kCFStringTransformStripCombiningMarks = CFSTR(")kCFStringTransformStripCombiningMarks");
const CFStringRef kCFStringTransformToLatin = CFSTR(")kCFStringTransformToLatin");
const CFStringRef kCFStringTransformFullwidthHalfwidth = CFSTR(")kCFStringTransformFullwidthHalfwidth");
const CFStringRef kCFStringTransformLatinKatakana = CFSTR(")kCFStringTransformLatinKatakana");
const CFStringRef kCFStringTransformLatinHiragana = CFSTR(")kCFStringTransformLatinHiragana");
const CFStringRef kCFStringTransformHiraganaKatakana = CFSTR(")kCFStringTransformHiraganaKatakana");
const CFStringRef kCFStringTransformMandarinLatin = CFSTR(")kCFStringTransformMandarinLatin");
const CFStringRef kCFStringTransformLatinHangul = CFSTR(")kCFStringTransformLatinHangul");
const CFStringRef kCFStringTransformLatinArabic = CFSTR(")kCFStringTransformLatinArabic");
const CFStringRef kCFStringTransformLatinHebrew = CFSTR(")kCFStringTransformLatinHebrew");
const CFStringRef kCFStringTransformLatinThai = CFSTR(")kCFStringTransformLatinThai");
const CFStringRef kCFStringTransformLatinCyrillic = CFSTR(")kCFStringTransformLatinCyrillic");
const CFStringRef kCFStringTransformLatinGreek = CFSTR(")kCFStringTransformLatinGreek");
const CFStringRef kCFStringTransformToXMLHex = CFSTR(")kCFStringTransformToXMLHex");
const CFStringRef kCFStringTransformToUnicodeName = CFSTR(")kCFStringTransformToUnicodeName");
const CFStringRef kCFStringTransformStripDiacritics = CFSTR(")kCFStringTransformStripDiacritics");

static int32_t _CFStringTransformLength(const UReplaceable *rep) {
    CFMutableStringRef string = (CFMutableStringRef)rep;
    return CFStringGetLength(string);
}

static UChar _CFStringTransformCharAt(const UReplaceable *rep, int32_t offset) {
    CFMutableStringRef string = (CFMutableStringRef)rep;
    return CFStringGetCharacterAtIndex(string, offset);
}

static UChar32 _CFStringTransformChar32At(const UReplaceable *rep, int32_t offset) {
    CFMutableStringRef string = (CFMutableStringRef)rep;
    UniChar ch = CFStringGetCharacterAtIndex(string, offset);
    if (CFStringIsSurrogateHighCharacter(ch)) {
        UniChar low = CFStringGetCharacterAtIndex(string, offset + 1);
        return CFStringGetLongCharacterForSurrogatePair(ch, low);
    } else {
        return (UChar32)ch;
    }
}

static void _CFStringTransformReplace(UReplaceable *rep, int32_t start, int32_t limit, const UChar* text, int32_t textLength) {
    CFMutableStringRef string = (CFMutableStringRef)rep;
    CFStringRef replacement = CFStringCreateWithCharactersNoCopy(kCFAllocatorDefault, text, textLength, kCFAllocatorNull);
    CFStringReplace(string, CFRangeMake(start, limit - start), replacement);
    CFRelease(replacement);
}

static void _CFStringTransformExtract(UReplaceable *rep, int32_t start, int32_t limit, UChar* dst) {
    CFMutableStringRef string = (CFMutableStringRef)rep;
    CFStringGetCharacters(string, CFRangeMake(start, limit - start), dst);
}

static void _CFStringTransformCopy(UReplaceable *rep, int32_t start, int32_t limit, int32_t dest) {
    CFMutableStringRef string = (CFMutableStringRef)rep;
    UniChar stack_text[BUFFER_SIZE];
    UniChar *text = &stack_text[0];
    if (limit - start > BUFFER_SIZE) {
        text = malloc((limit - start) * sizeof(UniChar));
        if (text == NULL) {
            // we cant throw a NSException here, but return before anything blows up...
            fprintf(stderr, "ICU Internal failure occurred, we are out of memory: time to go cry in a corner now...\n");
            return;
        }
    }

    CFStringGetCharacters(string, CFRangeMake(start, limit - start), text);
    CFStringRef insert = CFStringCreateWithCharactersNoCopy(kCFAllocatorDefault, text, limit - start, kCFAllocatorNull);
    CFStringInsert(string, dest, insert);
    CFRelease(insert);

    if (text != &stack_text[0]) {
        free(text);
    }
}

static inline UTransliterator *utrans_find(CFStringRef transform, UTransDirection dir, UErrorCode *error) {
    UTransliterator *trans = NULL;
    // Transforms that have no ICU transliterator of their own. ICU's "Any-Remove" deletes every character and its
    // "Accents-Any" is a notation for typing accents. ICU's "Any-Name" names every character; the CoreFoundation
    // transform only names the non-ASCII ones. The reverse of stripping puts nothing back but still composes.
    // QUIRK: which marks count as diacritics isn't documented. They are the nonspacing marks with the property Diacritic,
    // without those of combining class 0, the kana voicing marks, the viramas and U+0338. Evidence: black-box observation of all marks of the Basic
    // Multilingual Plane on macOS 26.7.3 (tier 2). Test: tests/cfstring-strip-marks.m
    static const UChar marksRules[] = u"NFD; [:Nonspacing Mark:] Remove; NFC";
    static const UChar diacriticsRules[] = u"NFD; [[:Nonspacing Mark:]&[:Diacritic:]-[:ccc=0:]-[:ccc=8:]-[:ccc=9:]-[\\u0338]] Remove; NFC";
    static const UChar nameRules[] = u"[:^ASCII:] Any-Name";
    static const UChar composeRules[] = u"NFC";
    const UChar *rules = NULL;
    if (CFEqual(transform, kCFStringTransformStripCombiningMarks)) {
        rules = dir == UTRANS_FORWARD ? marksRules : composeRules;
    } else if (CFEqual(transform, kCFStringTransformStripDiacritics)) {
        rules = dir == UTRANS_FORWARD ? diacriticsRules : composeRules;
    } else if (dir == UTRANS_FORWARD && CFEqual(transform, kCFStringTransformToUnicodeName)) {
        rules = nameRules;
    }
    if (rules != NULL) {
        trans = utrans_openU(rules, -1, UTRANS_FORWARD, NULL, 0, NULL, error);
        if (U_SUCCESS(*error)) {
            return trans;
        }
        *error = U_ZERO_ERROR;
        trans = NULL;
    }
    // The other constants stand for transforms of ICU. Everything else is an ICU transform ID already: a name, or several
    // with filters, separated by semicolons.
    static const struct {
        const CFStringRef *constant;
        CFStringRef identifier;
    } identifiers[] = {
        { &kCFStringTransformToLatin, CFSTR("Any-Latin") },
        { &kCFStringTransformFullwidthHalfwidth, CFSTR("Fullwidth-Halfwidth") },
        { &kCFStringTransformLatinKatakana, CFSTR("Latin-Katakana") },
        { &kCFStringTransformLatinHiragana, CFSTR("Latin-Hiragana") },
        { &kCFStringTransformHiraganaKatakana, CFSTR("Hiragana-Katakana") },
        { &kCFStringTransformMandarinLatin, CFSTR("Han-Latin") },
        { &kCFStringTransformLatinHangul, CFSTR("Latin-Hangul") },
        { &kCFStringTransformLatinArabic, CFSTR("Latin-Arabic") },
        { &kCFStringTransformLatinHebrew, CFSTR("Latin-Hebrew") },
        { &kCFStringTransformLatinThai, CFSTR("Latin-Thai") },
        { &kCFStringTransformLatinCyrillic, CFSTR("Latin-Cyrillic") },
        { &kCFStringTransformLatinGreek, CFSTR("Latin-Greek") },
        { &kCFStringTransformToXMLHex, CFSTR("Any-Hex/XML") },
        { &kCFStringTransformToUnicodeName, CFSTR("Any-Name") },
    };
    CFStringRef identifier = transform;
    for (size_t i = 0; i < sizeof(identifiers) / sizeof(identifiers[0]); i++) {
        if (CFEqual(transform, *identifiers[i].constant)) {
            identifier = identifiers[i].identifier;
            break;
        }
    }
    CFIndex length = CFStringGetLength(identifier);
    if (length > 0 && length <= INT32_MAX) {
        UChar *text = malloc(length * sizeof(UChar));
        if (text != NULL) {
            CFStringGetCharacters(identifier, CFRangeMake(0, length), (UniChar *)text);
            trans = utrans_openU(text, (int32_t)length, dir, NULL, 0, NULL, error);
            if (U_FAILURE(*error)) {
                trans = NULL;
            }
            free(text);
        }
    }

    return trans;
}

Boolean CFStringTransform(CFMutableStringRef string, CFRange *range, CFStringRef transform, Boolean reverse) {
    UErrorCode err = 0;
    static UReplaceableCallbacks callbacks = {
        .length = &_CFStringTransformLength,
        .charAt = &_CFStringTransformCharAt,
        .char32At = &_CFStringTransformChar32At,
        .replace = &_CFStringTransformReplace,
        .extract = &_CFStringTransformExtract,
        .copy = &_CFStringTransformCopy,
    };
    UTransliterator *trans = NULL;
    Boolean success = false;
    int32_t start = 0;
    int32_t limit = CFStringGetLength(string);
    if (range != NULL) {
        // the range is optional: when given it selects the part of the string to transform
        if (range->location < 0 || range->length < 0 || range->location > limit || range->length > limit - range->location) {
            return false;
        }
        start = (int32_t)range->location;
        limit = (int32_t)(range->location + range->length);
    }
    do {
        // technically this data could potentially be cached, if it is used often, we should consider doing so, until then this should work
        trans = utrans_find(transform, reverse ? UTRANS_REVERSE : UTRANS_FORWARD, &err);
        if (trans == NULL) {
            break;
        }
        utrans_trans(trans, (UReplaceable *)string, &callbacks, start, &limit, &err);
        if (U_FAILURE(err)) {
            break;
        }
        success = true;
    } while (0);

    if (trans != NULL) {
        utrans_close(trans);
    }

    if (range != NULL && success) {
        range->location = start;
        range->length = limit - start;
    }

    return success;
}

