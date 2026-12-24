// SPDX-License-Identifier: GPL-3.0-or-later
#include "mock_objc.inc"
#include "nscharacterset_body.inc"

static int g_pass = 0, g_fail = 0;
static void check(int cond, const char *name) {
    if (cond) g_pass++;
    else { g_fail++; fprintf(stderr, "FAIL: %s\n", name); }
}

int main(void) {
    g_nscf_cset_class = [__NSCFCharacterSet class];
    g_predef.isa = g_nscf_cset_class;

    /* 1. characterSetWithCharactersInString:nil and characterSetWithContentsOfFile: */
    check([NSCharacterSet characterSetWithCharactersInString:nil] == nil,
          "characterSetWithCharactersInString:nil returns nil");
    g_mapped_file_nil = 1;
    check([NSCharacterSet characterSetWithContentsOfFile:@"/missing"] == nil,
          "characterSetWithContentsOfFile: missing file returns nil");
    g_mapped_file_nil = 0;
    check([NSCharacterSet characterSetWithContentsOfFile:@"/present"] != nil,
          "characterSetWithContentsOfFile: valid data returns set");

    /* 2. CreateCharacterSetFromArchive guards (and MC26.13 empty-string quirk) */
    NSCoder *coder = [[[NSCoder alloc] init] autorelease];
    g_coder_inverted = 0;
    g_coder_error = nil;

    g_coder_key = "NSBitmap";
    g_fail_cfdata_create = 1;
    check([(id)[NSCharacterSet alloc] initWithCoder:coder] == nil,
          "archive NSBitmap handles CFDataCreate == NULL");
    g_fail_cfdata_create = 0;
    id bmSet = [(id)[NSCharacterSet alloc] initWithCoder:coder];
    check(bmSet != nil, "archive NSBitmap succeeds when CFDataCreate succeeds");
    [bmSet release];

    g_coder_key = "NSBuiltinID";
    g_fail_predefined = 1;
    check([(id)[NSCharacterSet alloc] initWithCoder:coder] == nil,
          "archive NSBuiltinID handles CFCharacterSetGetPredefined == NULL");
    g_fail_predefined = 0;
    id biSet = [(id)[NSCharacterSet alloc] initWithCoder:coder];
    check(biSet != nil && !_CFCharacterSetIsInverted((CFCharacterSetRef)biSet),
          "archive NSBuiltinID succeeds");
    [biSet release];
    g_coder_inverted = 1;
    id biInv = [(id)[NSCharacterSet alloc] initWithCoder:coder];
    check(biInv != nil && _CFCharacterSetIsInverted((CFCharacterSetRef)biInv),
          "archive NSBuiltinID with NSIsInverted succeeds");
    [biInv release];
    g_coder_inverted = 0;

    g_coder_key = "NSRange";
    g_coder_range = ((int64_t)0x110000 << 32) | 1;
    check([(id)[NSCharacterSet alloc] initWithCoder:coder] == nil,
          "archive NSRange rejects location+length > 0x110000");
    g_coder_range = ((int64_t)'a' << 32) | 3;
    id rngSet = [(id)[NSCharacterSet alloc] initWithCoder:coder];
    check(rngSet != nil, "archive NSRange valid range succeeds");
    [rngSet release];
    g_fail_range_create = 1;
    g_coder_inverted = 1;
    check([(id)[NSCharacterSet alloc] initWithCoder:coder] == nil,
          "archive NSRange with NSIsInverted handles NULL set");
    g_fail_range_create = 0;
    g_coder_inverted = 0;

    g_coder_key = "NSString";
    g_coder_obj = [[[NSData alloc] init] autorelease];
    check([(id)[NSCharacterSet alloc] initWithCoder:coder] == nil,
          "archive NSString rejects non-NSString object");
    g_coder_inverted = 1;
    check([(id)[NSCharacterSet alloc] initWithCoder:coder] == nil,
          "archive NSString rejects non-NSString object when NSIsInverted is set");
    g_coder_inverted = 0;
    g_coder_obj = nil;
    g_last_str_len = -1;
    id emptySet = [(id)[NSCharacterSet alloc] initWithCoder:coder];
    check(emptySet != nil && g_last_str_len == 0,
          "archive NSString nil with no error decodes empty set (MC26.13 quirk)");
    [emptySet release];
    g_coder_error = @"decode failed";
    check([(id)[NSCharacterSet alloc] initWithCoder:coder] == nil,
          "archive NSString nil with coder error returns nil");
    g_coder_error = nil;
    g_coder_obj = @"xyz";
    g_last_str_len = -1;
    id constSet = [(id)[NSCharacterSet alloc] initWithCoder:coder];
    check(constSet != nil && g_last_str_len == 3,
          "archive NSString accepts constant NSString");
    [constSet release];
    g_coder_obj = [[[NSString alloc] initWithUTF8String:"abc"] autorelease];
    g_last_str_len = -1;
    id strSet = [(id)[NSCharacterSet alloc] initWithCoder:coder];
    check(strSet != nil && g_last_str_len == 3 && !_CFCharacterSetIsInverted((CFCharacterSetRef)strSet),
          "archive NSString accepts heap NSString");
    [strSet release];
    g_coder_inverted = 1;
    id invSet = [(id)[NSCharacterSet alloc] initWithCoder:coder];
    check(invSet != nil && _CFCharacterSetIsInverted((CFCharacterSetRef)invSet),
          "archive NSString with NSIsInverted returns inverted set");
    [invSet release];
    g_coder_inverted = 0;

    /* 3. __NSCFCharacterSet mutable nil guards and non-nil forwarding */
    id m = (id)CFCharacterSetCreateMutableCopy(kCFAllocatorDefault, (CFCharacterSetRef)[NSCharacterSet characterSetWithCharactersInString:@"a"]);
    id other = [NSCharacterSet characterSetWithCharactersInString:@"b"];
    g_union_calls = g_intersect_calls = g_add_str_calls = g_rem_str_calls = g_superset_calls = 0;
    [m formUnionWithCharacterSet:nil];
    [m formIntersectionWithCharacterSet:nil];
    [m addCharactersInString:nil];
    [m removeCharactersInString:nil];
    check([m isSupersetOfSet:nil] == NO && g_union_calls == 0 && g_intersect_calls == 0 &&
          g_add_str_calls == 0 && g_rem_str_calls == 0 && g_superset_calls == 0,
          "__NSCFCharacterSet nil guards prevent CF calls");
    [m formUnionWithCharacterSet:other];
    [m formIntersectionWithCharacterSet:other];
    [m addCharactersInString:@"c"];
    [m removeCharactersInString:@"c"];
    g_superset_ret = true;
    check([m isSupersetOfSet:other] == YES && g_union_calls == 1 && g_intersect_calls == 1 &&
          g_add_str_calls == 1 && g_rem_str_calls == 1 && g_superset_calls == 1,
          "__NSCFCharacterSet non-nil calls forward to CF (superset YES)");
    g_superset_ret = false;
    check([m isSupersetOfSet:other] == NO && g_superset_calls == 2,
          "__NSCFCharacterSet isSupersetOfSet: propagates NO");
    g_superset_ret = true;

    /* 4. __NSCFCharacterSet isEqual: self/nil/distinct */
    g_cfequal_calls = 0;
    check([m isEqual:m] == YES && [m isEqual:nil] == NO && g_cfequal_calls == 0,
          "__NSCFCharacterSet isEqual: short-circuits self and nil");
    check([m isEqual:other] == NO && g_cfequal_calls == 1,
          "__NSCFCharacterSet isEqual: dispatches distinct sets to CFEqual");
    [m release];

    mock_drain_pool();
    check(g_cf_live == 0, "no leaked CF objects");
    printf("PASS=%d FAIL=%d cf_live=%d\n", g_pass, g_fail, g_cf_live);
    return g_fail ? 1 : 0;
}
