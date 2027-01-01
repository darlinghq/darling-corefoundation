/*
 * Regression tests for CFNumberFormatter: negative fractional multipliers,
 * INT64_MIN / negative fractional parsing, 0% integer parsing, subrange
 * parsing & zero symbol, lenient compression subrange, UsesCharacterDirection
 * getter, currency code length validation, and >BUFFER_SIZE formatting.
 */

#include <CoreFoundation/CoreFoundation.h>
#include <math.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern const CFStringRef kCFNumberFormatterUsesCharacterDirection;

static int failures = 0;

#define CHECK(cond, ...) do { \
    int _ok = !!(cond); \
    printf("%s: ", _ok ? "PASS" : "FAIL"); \
    if (!_ok) failures++; \
    printf(__VA_ARGS__); \
    printf("\n"); \
} while (0)

/* Run fn() in a child with a timeout so Before-fix SIGFPE or infinite loops fail fast. */
static int runGuarded(int (*fn)(void), int timeoutMs)
{
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) _exit(fn() ? 0 : 1);
    int status = 0, waited = 0;
    while (waited < timeoutMs) {
        pid_t r = waitpid(pid, &status, WNOHANG);
        if (r == pid) {
            if (WIFEXITED(status)) return WEXITSTATUS(status) == 0 ? 1 : 0;
            return -2;
        }
        usleep(10000);
        waited += 10;
    }
    kill(pid, SIGKILL);
    waitpid(pid, &status, 0);
    return -3;
}

static int testInt64MinNegOne(void)
{
    CFLocaleRef loc = CFLocaleCreate(kCFAllocatorDefault, CFSTR("en_US_POSIX"));
    CFNumberFormatterRef fmt = CFNumberFormatterCreate(kCFAllocatorDefault, loc, kCFNumberFormatterDecimalStyle);
    double m = -1.0;
    CFNumberRef mult = CFNumberCreate(kCFAllocatorDefault, kCFNumberFloat64Type, &m);
    CFNumberFormatterSetProperty(fmt, kCFNumberFormatterMultiplier, mult);
    CFNumberRef n = CFNumberFormatterCreateNumberFromString(kCFAllocatorDefault, fmt, CFSTR("-9223372036854775808"), NULL, 0);
    double d = 0.0;
    int ok = (n != NULL && CFNumberGetValue(n, kCFNumberFloat64Type, &d) && fabs(d - 9223372036854775808.0) < 1e6);
    if (n) CFRelease(n);
    CFRelease(mult);
    CFRelease(fmt);
    CFRelease(loc);
    return ok;
}

static int testLargeNegFracMult(void)
{
    CFLocaleRef loc = CFLocaleCreate(kCFAllocatorDefault, CFSTR("en_US_POSIX"));
    CFNumberFormatterRef fmt = CFNumberFormatterCreate(kCFAllocatorDefault, loc, kCFNumberFormatterDecimalStyle);
    double m = 1.5;
    CFNumberRef mult = CFNumberCreate(kCFAllocatorDefault, kCFNumberFloat64Type, &m);
    CFNumberFormatterSetProperty(fmt, kCFNumberFormatterMultiplier, mult);
    /* -(3 * 2^54) / 1.5 = -(2^55) = -36028797018963968 */
    CFNumberRef n = CFNumberFormatterCreateNumberFromString(kCFAllocatorDefault, fmt, CFSTR("-54043195528445952"), NULL, kCFNumberFormatterParseIntegersOnly);
    int64_t val = 0;
    int ok = (n != NULL && !CFNumberIsFloatType(n) && CFNumberGetValue(n, kCFNumberSInt64Type, &val) && val == -36028797018963968LL);
    if (n) CFRelease(n);
    CFRelease(mult);
    CFRelease(fmt);
    CFRelease(loc);
    return ok;
}

static int testLargePosNegFracMult(void)
{
    CFLocaleRef loc = CFLocaleCreate(kCFAllocatorDefault, CFSTR("en_US_POSIX"));
    CFNumberFormatterRef fmt = CFNumberFormatterCreate(kCFAllocatorDefault, loc, kCFNumberFormatterDecimalStyle);
    double m = -1.5;
    CFNumberRef mult = CFNumberCreate(kCFAllocatorDefault, kCFNumberFloat64Type, &m);
    CFNumberFormatterSetProperty(fmt, kCFNumberFormatterMultiplier, mult);
    CFNumberRef n = CFNumberFormatterCreateNumberFromString(kCFAllocatorDefault, fmt, CFSTR("54043195528445952"), NULL, kCFNumberFormatterParseIntegersOnly);
    int64_t val = 0;
    int ok = (n != NULL && !CFNumberIsFloatType(n) && CFNumberGetValue(n, kCFNumberSInt64Type, &val) && val == -36028797018963968LL);
    if (n) CFRelease(n);
    CFRelease(mult);
    CFRelease(fmt);
    CFRelease(loc);
    return ok;
}

static int testShortCurrencyCode(void)
{
    int32_t digits = 99;
    double inc = 99.0;
    Boolean b1 = CFNumberFormatterGetDecimalInfoForCurrencyCode(CFSTR(""), &digits, &inc);
    Boolean b2 = CFNumberFormatterGetDecimalInfoForCurrencyCode(CFSTR("US"), &digits, &inc);
    Boolean b3 = CFNumberFormatterGetDecimalInfoForCurrencyCode(CFSTR("USDD"), &digits, &inc);
    Boolean b4 = CFNumberFormatterGetDecimalInfoForCurrencyCode(NULL, &digits, &inc);
    return !b1 && !b2 && !b3 && !b4 && digits == 99 && inc == 99.0;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    CFLocaleRef loc = CFLocaleCreate(kCFAllocatorDefault, CFSTR("en_US_POSIX"));

    /* 1. Negative fractional multiplier formatting */
    {
        CFNumberFormatterRef fmt = CFNumberFormatterCreate(kCFAllocatorDefault, loc, kCFNumberFormatterDecimalStyle);
        double m = -1.5;
        CFNumberRef mult = CFNumberCreate(kCFAllocatorDefault, kCFNumberFloat64Type, &m);
        CFNumberFormatterSetProperty(fmt, kCFNumberFormatterMultiplier, mult);

        double d = 2.0;
        CFStringRef s1 = CFNumberFormatterCreateStringWithValue(kCFAllocatorDefault, fmt, kCFNumberFloat64Type, &d);
        char buf[64] = "";
        if (s1) CFStringGetCString(s1, buf, sizeof(buf), kCFStringEncodingUTF8);
        CHECK(s1 != NULL && strcmp(buf, "-3") == 0, "format 2.0 * -1.5 -> \"-3\" (got \"%s\")", buf);
        if (s1) CFRelease(s1);

        int64_t iv = 4;
        CFStringRef s2 = CFNumberFormatterCreateStringWithValue(kCFAllocatorDefault, fmt, kCFNumberSInt64Type, &iv);
        buf[0] = '\0';
        if (s2) CFStringGetCString(s2, buf, sizeof(buf), kCFStringEncodingUTF8);
        CHECK(s2 != NULL && strcmp(buf, "-6") == 0, "format 4 * -1.5 -> \"-6\" (got \"%s\")", buf);
        if (s2) CFRelease(s2);

        double m2 = -100.0000000001;
        CFNumberRef mult2 = CFNumberCreate(kCFAllocatorDefault, kCFNumberFloat64Type, &m2);
        CFNumberFormatterSetProperty(fmt, kCFNumberFormatterMultiplier, mult2);
        double d2 = 1.0;
        CFStringRef s3 = CFNumberFormatterCreateStringWithValue(kCFAllocatorDefault, fmt, kCFNumberFloat64Type, &d2);
        buf[0] = '\0';
        if (s3) CFStringGetCString(s3, buf, sizeof(buf), kCFStringEncodingUTF8);
        CHECK(s3 != NULL && strcmp(buf, "-100") == 0, "format 1.0 * -100.0000000001 -> \"-100\" (got \"%s\")", buf);
        if (s3) CFRelease(s3);

        CFRelease(mult2);
        CFRelease(mult);
        CFRelease(fmt);
    }

    /* 2. 0% with ParseIntegersOnly returns SInt64 0 */
    {
        CFNumberFormatterRef pct = CFNumberFormatterCreate(kCFAllocatorDefault, loc, kCFNumberFormatterPercentStyle);
        CFNumberRef n = CFNumberFormatterCreateNumberFromString(kCFAllocatorDefault, pct, CFSTR("0%"), NULL, kCFNumberFormatterParseIntegersOnly);
        int64_t v = -1;
        CHECK(n != NULL && !CFNumberIsFloatType(n) && CFNumberGetValue(n, kCFNumberSInt64Type, &v) && v == 0,
              "0%% with ParseIntegersOnly parses as SInt64 0 (n=%p v=%lld)", (void *)n, (long long)v);
        if (n) CFRelease(n);
        CFRelease(pct);
    }

    /* 3. INT64_MIN / -1, INT64_MIN / 2, and large negative/fractional multipliers */
    {
        int r1 = runGuarded(testInt64MinNegOne, 500);
        CHECK(r1 == 1, "INT64_MIN with multiplier -1 falls back cleanly without SIGFPE (rc=%d)", r1);

        CFNumberFormatterRef fmt = CFNumberFormatterCreate(kCFAllocatorDefault, loc, kCFNumberFormatterDecimalStyle);
        double m = 2.0;
        CFNumberRef mult = CFNumberCreate(kCFAllocatorDefault, kCFNumberFloat64Type, &m);
        CFNumberFormatterSetProperty(fmt, kCFNumberFormatterMultiplier, mult);
        CFNumberRef n = CFNumberFormatterCreateNumberFromString(kCFAllocatorDefault, fmt, CFSTR("-9223372036854775808"), NULL, kCFNumberFormatterParseIntegersOnly);
        int64_t val = 0;
        CHECK(n != NULL && !CFNumberIsFloatType(n) && CFNumberGetValue(n, kCFNumberSInt64Type, &val) && val == -4611686018427387904LL,
              "INT64_MIN / 2 parses cleanly as SInt64");
        if (n) CFRelease(n);
        CFRelease(mult);
        CFRelease(fmt);

        /* INT64_MIN / +-2^63 and INT64_MAX / +2^63 */
        {
            CFNumberFormatterRef f2 = CFNumberFormatterCreate(kCFAllocatorDefault, loc, kCFNumberFormatterDecimalStyle);
            double mp = 9223372036854775808.0;
            double mn = -9223372036854775808.0;
            CFNumberRef multP = CFNumberCreate(kCFAllocatorDefault, kCFNumberFloat64Type, &mp);
            CFNumberRef multN = CFNumberCreate(kCFAllocatorDefault, kCFNumberFloat64Type, &mn);

            CFNumberFormatterSetProperty(f2, kCFNumberFormatterMultiplier, multP);
            CFNumberRef n1 = CFNumberFormatterCreateNumberFromString(kCFAllocatorDefault, f2, CFSTR("-9223372036854775808"), NULL, kCFNumberFormatterParseIntegersOnly);
            int64_t v1 = 0;
            CHECK(n1 != NULL && !CFNumberIsFloatType(n1) && CFNumberGetValue(n1, kCFNumberSInt64Type, &v1) && v1 == -1,
                  "INT64_MIN / +2^63 parses as SInt64 -1 (v=%lld)", (long long)v1);
            if (n1) CFRelease(n1);

            CFNumberRef n2 = CFNumberFormatterCreateNumberFromString(kCFAllocatorDefault, f2, CFSTR("9223372036854775807"), NULL, kCFNumberFormatterParseIntegersOnly);
            CHECK(n2 == NULL, "INT64_MAX / +2^63 is not an exact integer (n=%p)", (void *)n2);
            if (n2) CFRelease(n2);

            CFNumberFormatterSetProperty(f2, kCFNumberFormatterMultiplier, multN);
            CFNumberRef n3 = CFNumberFormatterCreateNumberFromString(kCFAllocatorDefault, f2, CFSTR("-9223372036854775808"), NULL, kCFNumberFormatterParseIntegersOnly);
            int64_t v3 = 0;
            CHECK(n3 != NULL && !CFNumberIsFloatType(n3) && CFNumberGetValue(n3, kCFNumberSInt64Type, &v3) && v3 == 1,
                  "INT64_MIN / -2^63 parses as SInt64 +1 (v=%lld)", (long long)v3);
            if (n3) CFRelease(n3);

            /* Non-dyadic multiplier 1.1 and NaN/Inf multipliers */
            double m11 = 1.1, mInf = INFINITY, mNan = NAN;
            CFNumberRef num11 = CFNumberCreate(kCFAllocatorDefault, kCFNumberFloat64Type, &m11);
            CFNumberRef numInf = CFNumberCreate(kCFAllocatorDefault, kCFNumberFloat64Type, &mInf);
            CFNumberRef numNan = CFNumberCreate(kCFAllocatorDefault, kCFNumberFloat64Type, &mNan);
            CFNumberFormatterSetProperty(f2, kCFNumberFormatterMultiplier, num11);
            CFNumberRef n11 = CFNumberFormatterCreateNumberFromString(kCFAllocatorDefault, f2, CFSTR("11"), NULL, 0);
            double d11 = 0.0;
            CHECK(n11 != NULL && CFNumberGetValue(n11, kCFNumberFloat64Type, &d11) && fabs(d11 - 10.0) < 1e-9,
                  "11 / 1.1 parses as ~10.0 (got %g)", d11);
            if (n11) CFRelease(n11);
            CFNumberFormatterSetProperty(f2, kCFNumberFormatterMultiplier, numInf);
            int64_t dummyV = 0;
            CHECK(!CFNumberFormatterGetValueFromString(f2, CFSTR("10"), NULL, kCFNumberSInt64Type, &dummyV),
                  "Inf multiplier returns false for SInt64");
            CFNumberFormatterSetProperty(f2, kCFNumberFormatterMultiplier, numNan);
            CHECK(!CFNumberFormatterGetValueFromString(f2, CFSTR("10"), NULL, kCFNumberSInt64Type, &dummyV),
                  "NaN multiplier returns false for SInt64");
            CFRelease(num11);
            CFRelease(numInf);
            CFRelease(numNan);
            CFRelease(multP);
            CFRelease(multN);
            CFRelease(f2);
        }

        int r2 = runGuarded(testLargeNegFracMult, 500);
        CHECK(r2 == 1, "large negative / +1.5 parses without hanging (rc=%d)", r2);

        int r3 = runGuarded(testLargePosNegFracMult, 500);
        CHECK(r3 == 1, "large positive / -1.5 parses without hanging (rc=%d)", r3);
    }

    /* 4. Subrange parsing returns SInt64, respects zeroSym, rejects OOB range */
    {
        CFNumberFormatterRef fmt = CFNumberFormatterCreate(kCFAllocatorDefault, loc, kCFNumberFormatterDecimalStyle);
        CFRange r = CFRangeMake(4, 2);
        CFNumberRef n = CFNumberFormatterCreateNumberFromString(kCFAllocatorDefault, fmt, CFSTR("val=42"), &r, 0);
        int64_t val = 0;
        CHECK(n != NULL && !CFNumberIsFloatType(n) && CFNumberGetValue(n, kCFNumberSInt64Type, &val) && val == 42 && r.length == 2,
              "subrange \"42\" in \"val=42\" returns SInt64 42");
        if (n) CFRelease(n);

        CFNumberFormatterSetProperty(fmt, kCFNumberFormatterZeroSymbol, CFSTR("ZERO"));
        CFRange zr = CFRangeMake(3, 4);
        int64_t zv = 99;
        Boolean zok = CFNumberFormatterGetValueFromString(fmt, CFSTR("xxxZEROyyy"), &zr, kCFNumberSInt64Type, &zv);
        CHECK(zok && zv == 0 && zr.length == 4, "zeroSym matches within subrange (len=%ld)", (long)zr.length);

        CFRange zrWs = CFRangeMake(0, 6);
        zv = 99;
        Boolean zokWs = CFNumberFormatterGetValueFromString(fmt, CFSTR("  ZERO"), &zrWs, kCFNumberSInt64Type, &zv);
        CHECK(zokWs && zv == 0 && zrWs.length == 6,
              "zeroSym with leading whitespace sets exact range length 6 (got %ld)", (long)zrWs.length);

        CFNumberRef znWs = CFNumberFormatterCreateNumberFromString(kCFAllocatorDefault, fmt, CFSTR("  ZERO"), NULL, 0);
        int64_t znv = 99;
        CHECK(znWs != NULL && !CFNumberIsFloatType(znWs) && CFNumberGetValue(znWs, kCFNumberSInt64Type, &znv) && znv == 0,
              "CreateNumberFromString(\"  ZERO\") returns SInt64 0");
        if (znWs) CFRelease(znWs);

        CFNumberFormatterSetProperty(fmt, kCFNumberFormatterIsLenient, kCFBooleanTrue);
        CFRange zrLen = CFRangeMake(0, 8);
        zv = 99;
        Boolean zokLen = CFNumberFormatterGetValueFromString(fmt, CFSTR("  ZERO  "), &zrLen, kCFNumberSInt64Type, &zv);
        CHECK(zokLen && zv == 0 && zrLen.length <= 8,
              "lenient zeroSym with surrounding spaces stays in bounds (len=%ld)", (long)zrLen.length);
        CFNumberFormatterSetProperty(fmt, kCFNumberFormatterIsLenient, kCFBooleanFalse);

        CFRange emptyR = CFRangeMake(0, 0);
        CHECK(!CFNumberFormatterGetValueFromString(fmt, CFSTR(""), &emptyR, kCFNumberSInt64Type, &zv),
              "empty string with {0,0} range returns false cleanly");

        CFRange oob = CFRangeMake(100, 5);
        int64_t ov = 77;
        CHECK(!CFNumberFormatterGetValueFromString(fmt, CFSTR("123"), &oob, kCFNumberSInt64Type, &ov),
              "out-of-bounds range returns false");
        CFRelease(fmt);
    }

    /* 5. Lenient compressed string preserves digit-to-digit space at non-zero range.location */
    {
        CFNumberFormatterRef fmt = CFNumberFormatterCreate(kCFAllocatorDefault, loc, kCFNumberFormatterDecimalStyle);
        CFNumberFormatterSetProperty(fmt, kCFNumberFormatterIsLenient, kCFBooleanTrue);
        CFRange lr = CFRangeMake(10, 3);
        int64_t lv = 0;
        Boolean lok = CFNumberFormatterGetValueFromString(fmt, CFSTR("prefix    1 2"), &lr, kCFNumberSInt64Type, &lv);
        CHECK(lok && lv == 1 && lr.length == 1,
              "lenient subrange preserves space between digits (lv=%lld len=%ld)", (long long)lv, (long)lr.length);
        CFRelease(fmt);
    }

    /* 6. Zero multiplier in GetValueFromString returns false cleanly */
    {
        CFNumberFormatterRef fmt = CFNumberFormatterCreate(kCFAllocatorDefault, loc, kCFNumberFormatterDecimalStyle);
        double zm = 0.0;
        CFNumberRef mult = CFNumberCreate(kCFAllocatorDefault, kCFNumberFloat64Type, &zm);
        CFNumberFormatterSetProperty(fmt, kCFNumberFormatterMultiplier, mult);
        int64_t iv = 55;
        CHECK(!CFNumberFormatterGetValueFromString(fmt, CFSTR("10"), NULL, kCFNumberSInt64Type, &iv),
              "zero multiplier returns false for SInt64");
        CFRelease(mult);
        CFRelease(fmt);
    }

    /* 7. UsesCharacterDirectionKey getter & FormattingContextKey set/copy */
    {
        CFNumberFormatterRef fmt = CFNumberFormatterCreate(kCFAllocatorDefault, loc, kCFNumberFormatterDecimalStyle);
        CFTypeRef d0 = CFNumberFormatterCopyProperty(fmt, kCFNumberFormatterUsesCharacterDirection);
        CHECK(d0 == kCFBooleanFalse, "UsesCharacterDirectionKey defaults to kCFBooleanFalse (got %p)", d0);
        if (d0) CFRelease(d0);

        CFNumberFormatterSetProperty(fmt, kCFNumberFormatterUsesCharacterDirection, kCFBooleanTrue);
        CFTypeRef d1 = CFNumberFormatterCopyProperty(fmt, kCFNumberFormatterUsesCharacterDirection);
        CHECK(d1 == kCFBooleanTrue, "UsesCharacterDirectionKey round-trips kCFBooleanTrue (got %p)", d1);
        if (d1) CFRelease(d1);

        int32_t ctx = 257; /* UDISPCTX_CAPITALIZATION_FOR_MIDDLE_OF_SENTENCE */
        CFNumberRef ctxNum = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &ctx);
        CFNumberFormatterSetProperty(fmt, CFSTR("kCFNumberFormatterFormattingContextKey"), ctxNum);
        CFNumberRef gotCtx = (CFNumberRef)CFNumberFormatterCopyProperty(fmt, CFSTR("kCFNumberFormatterFormattingContextKey"));
        int32_t gotVal = 0;
        CHECK(gotCtx != NULL && CFNumberGetValue(gotCtx, kCFNumberSInt32Type, &gotVal) && gotVal == ctx,
              "FormattingContextKey round-trips %d (got %d)", ctx, gotVal);
        if (gotCtx) CFRelease(gotCtx);
        CFRelease(ctxNum);
        CFRelease(fmt);
    }

    /* 8. Currency code length validation */
    {
        int32_t digits = -1;
        double inc = -1.0;
        Boolean okUSD = CFNumberFormatterGetDecimalInfoForCurrencyCode(CFSTR("USD"), &digits, &inc);
        CHECK(okUSD && digits == 2 && inc == 0.0, "USD decimal info returns 2, 0.0");

        int rCur = runGuarded(testShortCurrencyCode, 500);
        CHECK(rCur == 1, "short/long/NULL currency codes return false without crashing (rc=%d)", rCur);
    }

    /* 9. >BUFFER_SIZE (768) formatted output via dynamic heap buffer (no overflow) */
    {
        CFNumberFormatterRef fmt = CFNumberFormatterCreate(kCFAllocatorDefault, loc, kCFNumberFormatterDecimalStyle);
        CFNumberFormatterSetProperty(fmt, kCFNumberFormatterUseGroupingSeparator, kCFBooleanFalse);
        int32_t minDigits = 900;
        CFNumberRef minNum = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &minDigits);
        CFNumberFormatterSetProperty(fmt, kCFNumberFormatterMinIntegerDigits, minNum);

        int64_t iv = 42;
        CFStringRef si = CFNumberFormatterCreateStringWithValue(kCFAllocatorDefault, fmt, kCFNumberSInt64Type, &iv);
        CHECK(si != NULL && CFStringGetLength(si) == 900 &&
              CFStringGetCharacterAtIndex(si, 898) == '4' && CFStringGetCharacterAtIndex(si, 899) == '2',
              "900-digit SInt64 format succeeds cleanly (len=%ld)", si ? (long)CFStringGetLength(si) : -1L);
        if (si) CFRelease(si);

        double dv = 42.0;
        CFStringRef sd = CFNumberFormatterCreateStringWithValue(kCFAllocatorDefault, fmt, kCFNumberFloat64Type, &dv);
        CHECK(sd != NULL && CFStringGetLength(sd) == 900 &&
              CFStringGetCharacterAtIndex(sd, 898) == '4' && CFStringGetCharacterAtIndex(sd, 899) == '2',
              "900-digit Float64 format succeeds cleanly (len=%ld)", sd ? (long)CFStringGetLength(sd) : -1L);
        if (sd) CFRelease(sd);

        CFRelease(minNum);
        CFRelease(fmt);

        /* >BUFFER_SIZE pattern in CFNumberFormatterSetFormat exercises __CFNumberFormatterApplyPattern heap path */
        CFNumberFormatterRef fPat = CFNumberFormatterCreate(kCFAllocatorDefault, loc, kCFNumberFormatterDecimalStyle);
        CFMutableStringRef longPat = CFStringCreateMutable(kCFAllocatorDefault, 910);
        CFStringAppend(longPat, CFSTR("'"));
        for (int i = 0; i < 800; i++) CFStringAppend(longPat, CFSTR("x"));
        CFStringAppend(longPat, CFSTR("'#"));
        CFNumberFormatterSetFormat(fPat, longPat);
        int64_t pv = 7;
        CFStringRef sp = CFNumberFormatterCreateStringWithValue(kCFAllocatorDefault, fPat, kCFNumberSInt64Type, &pv);
        CHECK(sp != NULL && CFStringGetLength(sp) == 801 && CFStringGetCharacterAtIndex(sp, 800) == '7',
              "800-char quoted prefix pattern formats cleanly (len=%ld)", sp ? (long)CFStringGetLength(sp) : -1L);
        if (sp) CFRelease(sp);
        CFRelease(longPat);
        CFRelease(fPat);
    }

    CFRelease(loc);
    printf("%s (%d failures)\n", failures ? "FAILED" : "ALL PASSED", failures);
    return failures ? 1 : 0;
}
