/* SPDX-License-Identifier: GPL-3.0-or-later */
/* CFNumber mock helpers included by mock.h for testing real NSNumber.m. */
#ifndef NSNUMBER_BOOL_HOST_MOCK_CFNUMBER_H
#define NSNUMBER_BOOL_HOST_MOCK_CFNUMBER_H

static inline int8_t mock_is_neg128(const _CFSInt128Struct *in) { return in->high < 0; }
static inline CFComparisonResult mock_cmp128(const _CFSInt128Struct *a, const _CFSInt128Struct *b) {
    if (a->high < b->high) return kCFCompareLessThan;
    if (a->high > b->high) return kCFCompareGreaterThan;
    if (a->low < b->low) return kCFCompareLessThan;
    if (a->low > b->low) return kCFCompareGreaterThan;
    return kCFCompareEqualTo;
}

static inline int64_t mock_d_to_i64(double d) {
    if (isnan(d) || d >= (double)INT64_MAX) return INT64_MAX;
    if (d <= (double)INT64_MIN) return INT64_MIN;
    return (int64_t)d;
}

static inline _CFSInt128Struct mock_d_to_i128(double d) {
    _CFSInt128Struct r = {0, 0};
    if (isnan(d)) return r;
    const double p127 = 0x1.0p+127;
    const double p64 = 0x1.0p+64;
    if (d <= -p127) { r.high = INT64_MIN; r.low = 0; return r; }
    if (d >= p127) { r.high = INT64_MAX; r.low = UINT64_MAX; return r; }
    double a = fabs(d);
    double t = floor(a / p64);
    r.high = (int64_t)t;
    r.low = (uint64_t)(a - t * p64);
    if (d < 0.0) {
        uint64_t tl = ~r.low;
        r.low = tl + 1;
        r.high = ~r.high + (tl == UINT64_MAX ? 1 : 0);
    }
    return r;
}

static inline double mock_i128_to_d(const _CFSInt128Struct *in) {
    _CFSInt128Struct tmp = *in;
    bool neg = tmp.high < 0;
    if (neg) {
        uint64_t tl = ~tmp.low;
        tmp.low = tl + 1;
        tmp.high = ~tmp.high + (tl == UINT64_MAX ? 1 : 0);
    }
    double d = (double)tmp.high * 0x1.0p+64 + (double)tmp.low;
    return neg ? -d : d;
}

static inline Boolean CFNumberGetValue(CFNumberRef n, CFNumberType type, void *val) {
    if (g_fail_next_get_value > 0) {
        g_fail_next_get_value--;
        return 0;
    }
    if (!n || !val) return 0;
    if (n->_cfTypeID != kMockNumberTypeID && n->_cfTypeID != kMockBooleanTypeID) {
        return [(NSNumber *)n _getValue:val forType:type];
    }
    _CFSInt128Struct i128 = {0, 0};
    double d = 0.0;
    int64_t i64 = 0;
    if (n->_isFloat) {
        d = n->_dval;
        i64 = mock_d_to_i64(d);
        i128 = mock_d_to_i128(d);
    } else if (n->_numType == _kCFNumberSInt128Type) {
        i128 = n->_i128;
        i64 = (int64_t)i128.low;
        d = mock_i128_to_d(&i128);
    } else {
        i64 = n->_ival;
        d = (double)i64;
        i128.low = (uint64_t)i64;
        i128.high = i64 < 0 ? -1 : 0;
    }
    switch (type) {
        case kCFNumberSInt8Type:
        case kCFNumberCharType: *(int8_t *)val = (int8_t)i64; return 1;
        case kCFNumberSInt16Type:
        case kCFNumberShortType: *(int16_t *)val = (int16_t)i64; return 1;
        case kCFNumberSInt32Type:
        case kCFNumberIntType: *(int32_t *)val = (int32_t)i64; return 1;
        case kCFNumberSInt64Type:
        case kCFNumberLongLongType: *(int64_t *)val = i64; return 1;
        case kCFNumberLongType:
        case kCFNumberCFIndexType:
        case kCFNumberNSIntegerType: *(long *)val = (long)i64; return 1;
        case kCFNumberFloat32Type:
        case kCFNumberFloatType: *(float *)val = (float)d; return 1;
        case kCFNumberFloat64Type:
        case kCFNumberDoubleType: *(double *)val = d; return 1;
        case kCFNumberCGFloatType:
#if __LP64__
            *(double *)val = d;
#else
            *(float *)val = (float)d;
#endif
            return 1;
        case _kCFNumberSInt128Type: *(_CFSInt128Struct *)val = i128; return 1;
        default: return 0;
    }
}

static inline Boolean _CFNumberGetValue(CFNumberRef n, CFNumberType t, void *v) {
    return CFNumberGetValue(n, t, v);
}

static inline CFNumberRef CFNumberCreate(CFAllocatorRef alloc, CFNumberType type, const void *ptr) {
    if (alloc == kCFAllocatorDefault) {
        g_default_alloc_calls++;
        if (g_null_default_alloc) return NULL;
    }
    Class cls = objc_getClass("__NSCFNumber");
    __NSCFType *o = (__NSCFType *)class_createInstance(cls, 0);
    o->_rc = 1;
    o->_cfTypeID = kMockNumberTypeID;
    o->_numType = type;
    if (type == kCFNumberFloat32Type || type == kCFNumberFloatType) {
        o->_isFloat = 1; o->_dval = *(const float *)ptr;
    } else if (type == kCFNumberFloat64Type || type == kCFNumberDoubleType) {
        o->_isFloat = 1; o->_dval = *(const double *)ptr;
    } else if (type == kCFNumberCGFloatType) {
        o->_isFloat = 1;
#if __LP64__
        o->_dval = *(const double *)ptr;
#else
        o->_dval = *(const float *)ptr;
#endif
    } else if (type == _kCFNumberSInt128Type) {
        o->_i128 = *(const _CFSInt128Struct *)ptr;
    } else if (type == kCFNumberSInt8Type || type == kCFNumberCharType) {
        o->_ival = *(const int8_t *)ptr;
    } else if (type == kCFNumberSInt16Type || type == kCFNumberShortType) {
        o->_ival = *(const int16_t *)ptr;
    } else if (type == kCFNumberSInt32Type || type == kCFNumberIntType) {
        o->_ival = *(const int32_t *)ptr;
    } else if (type == kCFNumberLongType || type == kCFNumberCFIndexType || type == kCFNumberNSIntegerType) {
        o->_ival = *(const long *)ptr;
    } else {
        o->_ival = *(const int64_t *)ptr;
    }
    g_cfnumber_creates++;
    g_cfnumber_live++;
    return o;
}

static inline CFComparisonResult CFNumberCompare(CFNumberRef n1, CFNumberRef n2, void *ctx) {
    (void)ctx;
    if ((n1 && n1->_cfTypeID == kMockBooleanTypeID) || (n2 && n2->_cfTypeID == kMockBooleanTypeID)) {
        g_bool_passed_to_cfnumber_compare++;
    }
    Class nscfNum = objc_getClass("__NSCFNumber");
    if (n1 && object_getClass(n1) != nscfNum) {
        return [(NSNumber *)n1 compare:(id)n2];
    }
    if (n2 && object_getClass(n2) != nscfNum) {
        g_reverse_compare_calls++;
        return [(NSNumber *)n2 _reverseCompare:(id)n1];
    }
    if (!n1->_isFloat && !n2->_isFloat) {
        _CFSInt128Struct i1, i2;
        CFNumberGetValue(n1, _kCFNumberSInt128Type, &i1);
        CFNumberGetValue(n2, _kCFNumberSInt128Type, &i2);
        return mock_cmp128(&i1, &i2);
    }
    if (n1->_isFloat && n2->_isFloat) {
        double d1 = n1->_dval, d2 = n2->_dval;
        double s1 = copysign(1.0, d1), s2 = copysign(1.0, d2);
        if (isnan(d1) && isnan(d2)) return kCFCompareEqualTo;
        if (isnan(d1)) return (s2 < 0.0) ? kCFCompareGreaterThan : kCFCompareLessThan;
        if (isnan(d2)) return (s1 < 0.0) ? kCFCompareLessThan : kCFCompareGreaterThan;
        if (s1 < s2) return kCFCompareLessThan;
        if (s2 < s1) return kCFCompareGreaterThan;
        if (d1 < d2) return kCFCompareLessThan;
        if (d2 < d1) return kCFCompareGreaterThan;
        return kCFCompareEqualTo;
    }
    bool swapped = false;
    if (n2->_isFloat) { CFNumberRef t = n1; n1 = n2; n2 = t; swapped = true; }
    double d1 = n1->_dval;
    _CFSInt128Struct i2;
    CFNumberGetValue(n2, _kCFNumberSInt128Type, &i2);
    if (isnan(d1)) {
        if (mock_is_neg128(&i2)) return !swapped ? kCFCompareGreaterThan : kCFCompareLessThan;
        return !swapped ? kCFCompareLessThan : kCFCompareGreaterThan;
    }
    if (d1 < -0x1.0p+127) return !swapped ? kCFCompareLessThan : kCFCompareGreaterThan;
    if (d1 >= 0x1.0p+127) return !swapped ? kCFCompareGreaterThan : kCFCompareLessThan;
    _CFSInt128Struct i1 = mock_d_to_i128(d1);
    CFComparisonResult r = mock_cmp128(&i1, &i2);
    if (r != kCFCompareEqualTo) return !swapped ? r : -r;
    double s1 = copysign(1.0, d1);
    double s2 = mock_is_neg128(&i2) ? -1.0 : 1.0;
    if (s1 < s2) return !swapped ? kCFCompareLessThan : kCFCompareGreaterThan;
    if (s2 < s1) return !swapped ? kCFCompareGreaterThan : kCFCompareLessThan;
    double d2 = mock_i128_to_d(&i2);
    if (d1 < d2) return !swapped ? kCFCompareLessThan : kCFCompareGreaterThan;
    if (d2 < d1) return !swapped ? kCFCompareGreaterThan : kCFCompareLessThan;
    return kCFCompareEqualTo;
}

static inline CFStringRef __CFNumberCreateFormattingDescription(CFAllocatorRef a, CFTypeRef cf, CFDictionaryRef o) {
    (void)a; (void)cf; (void)o;
    return (CFStringRef)@"0";
}

#endif
