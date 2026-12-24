/*
 * Copyright (C) 2026 Cristian Magherusan-Stanciu
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Host unit tests for __NSCFDictionary KVO-bit fast path, aligned-pointer KVO bit,
// setDictionary:self, presized bulk ops, and removeObjectsForKeys:.
#include "mock.h"

@interface HugeCountDict : NSDictionary @end
@implementation HugeCountDict
- (NSUInteger)count { return (1UL << 28); }
@end

@interface MutatingCountDict : NSDictionary {
@public
    NSDictionary *_target;
    id _extra_k, _extra_v;
}
@end
@implementation MutatingCountDict
- (NSUInteger)count
{
    if (_target != nil && _extra_k != nil) {
        CFDictionarySetValue((CFMutableDictionaryRef)_target, _extra_k, _extra_v);
        _extra_k = nil;
    }
    return [super count];
}
@end

// Return original key from copy so pointer-equality lookup matches in mock.
@interface RawKey : NSString @end
@implementation RawKey
- (id)copy { g_copy_retains++; return self; }
- (oneway void)release { g_copy_releases++; }
@end

int main(void)
{
    NSInvalidArgumentException = [[NSString alloc] init];
    enum { N = 120 };
    id keys[N], vals[N];
    for (int i = 0; i < N; i++) {
        keys[i] = [[RawKey alloc] init];
        vals[i] = [[NSString alloc] init];
    }

    // 1. Unobserved __NSCFDictionary: zero KVO calls, balanced keyCopy
    __NSCFDictionary *d = (__NSCFDictionary *)[__NSCFDictionary dictWithKeys:NULL vals:NULL count:0 mutable:YES];
    g_will_calls = g_did_calls = g_set_calls = g_copy_retains = g_copy_releases = 0;
    [d setObject:vals[0] forKey:keys[0]];
    check("unobserved setObject skips KVO", g_will_calls == 0 && g_did_calls == 0 && g_set_calls == 1 && [d objectForKey:keys[0]] == vals[0]);
    check("keyCopy retained and released", g_copy_retains == 1 && g_copy_releases == 1);

    // Exception safety on CFDictionarySetValue
    g_throw_on_set = 1; g_copy_retains = g_copy_releases = 0;
    int caught = 0;
    @try { [d setObject:vals[1] forKey:keys[1]]; } @catch (NSException *e) { caught = (e->_name == NSInvalidArgumentException); }
    g_throw_on_set = 0;
    check("keyCopy released on throw", caught && g_copy_retains == 1 && g_copy_releases == 1);

    // 2. Direct _CFDictionarySetKVOBit with aligned pointer 0x1000
    _CFDictionarySetKVOBit((CFDictionaryRef)d, (CFIndex)(uintptr_t)0x1000);
    check("direct aligned pointer sets KVO bit", _CFDictionaryGetKVOBit((CFDictionaryRef)d) == 1);
    _CFDictionarySetKVOBit((CFDictionaryRef)d, 0);
    check("direct clear resets KVO bit", _CFDictionaryGetKVOBit((CFDictionaryRef)d) == 0);

    // 3. setObservationInfo: with aligned pointer 0x1000 sets bit before super and notifies in order
    g_kvo_bit_during_super_set = -1; g_kvo_bit_during_super_clear = -1;
    [d setObservationInfo:(void *)0x1000];
    check("setObservationInfo aligned ptr sets bit before super",
        _CFDictionaryGetKVOBit((CFDictionaryRef)d) == 1 && g_kvo_bit_during_super_set == 1);
    g_will_calls = g_did_calls = g_set_calls = g_event_seq = 0;
    g_last_will_key = g_last_did_key = nil;
    [d setObject:vals[1] forKey:keys[1]];
    check("observed setObject fires will->set->did with original key",
        g_will_calls == 1 && g_did_calls == 1 && g_set_calls == 1 &&
        g_will_seq < g_set_seq && g_set_seq < g_did_seq &&
        g_last_will_key == keys[1] && g_last_did_key == keys[1]);

    // Transition between two non-NULL aligned pointers keeps bit set
    [d setObservationInfo:(void *)0x2000];
    check("setObservationInfo non-NULL to non-NULL keeps bit 1", _CFDictionaryGetKVOBit((CFDictionaryRef)d) == 1);

    NSDictionary *src5 = [NSDictionary dictWithKeys:keys vals:vals count:5 mutable:NO];
    g_will_calls = g_did_calls = 0;
    [d addEntriesFromDictionary:src5];
    check("observed addEntries fires KVO per entry", g_will_calls == 5 && g_did_calls == 5);
    g_will_calls = g_did_calls = 0;
    [d setDictionary:src5];
    check("observed setDictionary fires KVO per entry", g_will_calls == 5 && g_did_calls == 5);

    [d setObservationInfo:NULL];
    check("setObservationInfo NULL clears bit after super",
        _CFDictionaryGetKVOBit((CFDictionaryRef)d) == 0 && g_kvo_bit_during_super_clear == 1);
    g_will_calls = g_did_calls = 0;
    [d setObject:vals[2] forKey:keys[2]];
    check("post-unobserve setObject skips KVO", g_will_calls == 0 && g_did_calls == 0);

    // 4. setDictionary:self preserves entries on both NSMutableDictionary category and __NSCFDictionary
    NSMutableDictionary *base = (NSMutableDictionary *)[NSMutableDictionary dictWithKeys:keys vals:vals count:3 mutable:YES];
    [base setDictionary:base];
    check("category setDictionary:self preserves", [base count] == 3 && [base objectForKey:keys[0]] == vals[0]);
    [base addEntriesFromDictionary:base];
    check("category addEntries:self safe", [base count] == 3);
    [base addEntriesFromDictionary:nil];
    check("category addEntries:nil safe", [base count] == 3);
    [d setDictionary:d];
    check("cf setDictionary:self preserves", [d count] == 5 && [d objectForKey:keys[0]] == vals[0]);

    // 5. Presize on empty, skip when non-empty or huge count
    NSDictionary *srcN = [NSDictionary dictWithKeys:keys vals:vals count:N mutable:NO];
    __NSCFDictionary *empty = (__NSCFDictionary *)[__NSCFDictionary dictWithKeys:NULL vals:NULL count:0 mutable:YES];
    g_capacity_calls = g_last_capacity = g_will_calls = g_did_calls = 0;
    [empty addEntriesFromDictionary:srcN];
    check("cf addEntries empty presizes to N", [empty count] == N && g_capacity_calls == 1 && g_last_capacity == N && g_will_calls == 0 && g_did_calls == 0);
    g_capacity_calls = 0;
    [empty addEntriesFromDictionary:src5];
    check("cf addEntries non-empty skips presize", [empty count] == N && g_capacity_calls == 0);
    g_capacity_calls = g_last_capacity = 0;
    [empty setDictionary:src5];
    check("cf setDictionary replaces stale keys and presizes",
        [empty count] == 5 && [empty objectForKey:keys[119]] == nil && g_capacity_calls == 1 && g_last_capacity == 5);
    [empty setDictionary:nil];
    check("cf setDictionary:nil clears", [empty count] == 0);

    // Sole-ref child UAF protection in setDictionary: (both __NSCFDictionary and category)
    g_uaf_hits = 0;
    NSDictionary *child = [NSDictionary dictWithKeys:keys vals:vals count:2 mutable:NO];
    __NSCFDictionary *root = (__NSCFDictionary *)[__NSCFDictionary dictWithKeys:keys vals:(id[]){ child } count:1 mutable:YES];
    root->_release_on_clear = YES;
    [root setDictionary:child];
    root->_release_on_clear = NO;
    check("cf setDictionary retains otherDictionary across clear", [root count] == 2 && child->_deallocd && g_uaf_hits == 0);

    g_uaf_hits = 0;
    NSDictionary *child2 = [NSDictionary dictWithKeys:keys vals:vals count:2 mutable:NO];
    NSMutableDictionary *base_root = (NSMutableDictionary *)[NSMutableDictionary dictWithKeys:keys vals:(id[]){ child2 } count:1 mutable:YES];
    base_root->_release_on_clear = YES;
    [base_root setDictionary:child2];
    base_root->_release_on_clear = NO;
    check("category setDictionary retains otherDictionary across clear", [base_root count] == 2 && child2->_deallocd && g_uaf_hits == 0);

    // Re-entrant insert during clear skips _CFDictionarySetCapacity
    g_reinsert_target = empty; g_reinsert_k = keys[50]; g_reinsert_v = vals[50];
    g_capacity_calls = 0;
    [empty setDictionary:src5];
    check("cf setDictionary skips presize after reentrant insert", g_capacity_calls == 0 && [empty count] == 6);

    [empty setDictionary:nil];
    HugeCountDict *huge = (HugeCountDict *)[HugeCountDict dictWithKeys:keys vals:vals count:2 mutable:NO];
    g_capacity_calls = 0;
    [empty addEntriesFromDictionary:huge];
    check("cf addEntries huge count skips presize", [empty count] == 2 && g_capacity_calls == 0);
    g_capacity_calls = 0;
    [empty setDictionary:huge];
    check("cf setDictionary huge count skips presize", [empty count] == 2 && g_capacity_calls == 0);

    // Mutating [other count] inside setDictionary: reads count before clearing self
    MutatingCountDict *mc = (MutatingCountDict *)[MutatingCountDict dictWithKeys:keys vals:vals count:2 mutable:NO];
    mc->_target = empty; mc->_extra_k = keys[10]; mc->_extra_v = vals[10];
    g_capacity_calls = g_last_capacity = 0;
    [empty setDictionary:mc];
    check("cf setDictionary reads count before clear", [empty count] == 2 && g_capacity_calls == 1 && g_last_capacity == 2);

    // 6. removeObjectsForKeys: direct path + nil key throw
    g_remove_calls = g_remove_obj_method_calls = 0;
    [d removeObjectsForKeys:[NSArray arrayWithItems:keys count:3]];
    check("cf removeObjectsForKeys direct", [d count] == 2 && g_remove_calls == 3 && g_remove_obj_method_calls == 0);
    [d removeObjectsForKeys:nil];
    check("cf removeObjectsForKeys:nil safe", [d count] == 2);
    id with_nil[2] = { keys[3], nil };
    caught = 0;
    @try { [d removeObjectsForKeys:[NSArray arrayWithItems:with_nil count:2]]; } @catch (NSException *e) { caught = (e->_name == NSInvalidArgumentException); }
    check("cf removeObjectsForKeys nil element throws", caught);
    [empty setDictionary:nil];
    caught = 0;
    @try { [empty removeObjectsForKeys:[NSArray arrayWithItems:with_nil count:2]]; } @catch (NSException *e) { caught = (e->_name == NSInvalidArgumentException); }
    check("cf removeObjectsForKeys empty dict still validates nil key", caught);

    // 7. Immutable __NSCFDictionary raises on all mutating ops (incl nil/self)
    __NSCFDictionary *imm = (__NSCFDictionary *)[__NSCFDictionary dictWithKeys:keys vals:vals count:2 mutable:NO];
    g_invalid_mutations = 0;
    [imm setObject:vals[0] forKey:keys[0]];
    [imm addEntriesFromDictionary:imm];
    [imm addEntriesFromDictionary:nil];
    [imm setDictionary:imm];
    [imm setDictionary:nil];
    [imm removeObjectsForKeys:nil];
    [imm removeObjectsForKeys:[NSArray arrayWithItems:keys count:1]];
    check("cf immutable rejects all 7 mutating calls", g_invalid_mutations == 7);

    return g_failures ? 1 : 0;
}
