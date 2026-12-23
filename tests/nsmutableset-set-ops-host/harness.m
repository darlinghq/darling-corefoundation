/*
 * Copyright (C) 2026 Cristian Magherusan-Stanciu
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Host test harness compiling the real minusSet:/intersectSet:/unionSet:/setSet:
// methods extracted from NSSet.m against minimal CFSet/NSCountedSet models.
#include "mock.h"

@interface __NSCFSet : NSMutableSet
@end
@interface HugeCountSet : NSSet
@end
@implementation HugeCountSet
- (NSUInteger)count { return (1UL << 28); }
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id *)buf count:(NSUInteger)len
{
    (void)buf;
    (void)len;
    if (state->state != 0) return 0;
    state->state = 1;
    state->itemsPtr = _items;
    state->mutationsPtr = &_mut_gen;
    return _count;
}
@end

@interface MutatingCountSet : NSSet
{
@public
    NSSet *_victim;
    id *_extra;
    NSUInteger _extra_count;
}
@end
@implementation MutatingCountSet
- (NSUInteger)count
{
    if (_victim != nil && _extra != NULL) {
        for (NSUInteger i = 0; i < _extra_count; i++) {
            [_victim addObject:_extra[i]];
        }
        _extra = NULL;
    }
    return [super count];
}
@end

@implementation __NSCFSet
#include "cf-methods.inc"
@end

@implementation ReentrantVictim
- (void)dealloc
{
    if (_targetSet != nil && _otherToRemove != nil) {
        id victim = _otherToRemove;
        _otherToRemove = nil;
        [(NSSet *)_targetSet removeObject:victim];
    }
    [super dealloc];
}
@end

int main(void)
{
    (void)NSMallocException;
    (void)NSInvalidArgumentException;

    enum { MAX_OBJ = 260 };
    id objs[MAX_OBJ];
    for (int i = 0; i < MAX_OBJ; i++) objs[i] = [[NSString alloc] init];

    // __NSCFSet tests
    g_mutable_array_allocs = 0;
    g_invalid_mutations = 0;
    g_exceptions_raised = 0;
    g_enum_mutations = 0;
    g_retain_calls = 0;
    g_release_calls = 0;
    g_uaf_hits = 0;

    __NSCFSet *cf = (__NSCFSet *)[__NSCFSet setWithItems:objs count:5 mutable:YES];
    [cf minusSet:nil];
    check("cf minusSet:nil", [cf count] == 5);
    [cf minusSet:[NSSet setWithItems:objs + 3 count:4 mutable:NO]];
    check("cf minusSet: partial", [cf count] == 3 && [cf member:objs[0]] && ![cf member:objs[3]]);
    [cf minusSet:cf];
    check("cf minusSet:self", [cf count] == 0);

    __NSCFSet *cf2 = (__NSCFSet *)[__NSCFSet setWithItems:objs count:10 mutable:YES];
    [cf2 intersectSet:cf2];
    check("cf intersectSet:self", [cf2 count] == 10);
    [cf2 intersectSet:[NSSet setWithItems:objs + 4 count:10 mutable:NO]];
    check("cf intersectSet: partial", [cf2 count] == 6 && ![cf2 member:objs[0]] && [cf2 member:objs[4]]);
    [cf2 intersectSet:nil];
    check("cf intersectSet:nil", [cf2 count] == 0);

    g_set_capacity_calls = 0;
    g_last_capacity = 0;
    [cf2 unionSet:[NSSet setWithItems:objs count:150 mutable:NO]];
    check("cf unionSet: into empty >64", [cf2 count] == 150);
    check("cf unionSet: presized empty set", g_set_capacity_calls == 1 && g_last_capacity == 150);
    g_set_capacity_calls = 0;
    [cf2 unionSet:[NSSet setWithItems:objs + 150 count:5 mutable:NO]];
    check("cf unionSet: non-empty skips presize", [cf2 count] == 155 && g_set_capacity_calls == 0);
    [cf2 unionSet:cf2];
    check("cf unionSet:self", [cf2 count] == 155);
    [cf2 intersectSet:[NSSet setWithItems:objs + 50 count:120 mutable:NO]];
    check("cf intersectSet: >64", [cf2 count] == 105 && [cf2 member:objs[50]] && ![cf2 member:objs[49]]);
    [cf2 minusSet:[NSSet setWithItems:objs + 100 count:60 mutable:NO]];
    check("cf minusSet: >64", [cf2 count] == 50 && [cf2 member:objs[50]] && ![cf2 member:objs[100]]);

    // TOCTOU test: [other count] grows self from 5 -> 85 (>64) before CFSetGetValues.
    __NSCFSet *toctou = (__NSCFSet *)[__NSCFSet setWithItems:objs count:5 mutable:YES];
    MutatingCountSet *mc = (MutatingCountSet *)[MutatingCountSet setWithItems:objs count:1 mutable:NO];
    mc->_victim = toctou;
    mc->_extra = objs + 5;
    mc->_extra_count = 80;
    [toctou intersectSet:mc];
    check("cf intersectSet: TOCTOU resize safe", [toctou count] == 1 && [toctou member:objs[0]]);

    // Huge bogus count must skip _CFSetSetCapacity.
    __NSCFSet *empty_huge = (__NSCFSet *)[__NSCFSet setWithItems:NULL count:0 mutable:YES];
    HugeCountSet *huge = (HugeCountSet *)[HugeCountSet setWithItems:objs count:2 mutable:NO];
    g_set_capacity_calls = 0;
    [empty_huge unionSet:huge];
    check("cf unionSet: huge count skips presize", [empty_huge count] == 2 && g_set_capacity_calls == 0);
    g_set_capacity_calls = 0;
    [empty_huge setSet:huge];
    check("cf setSet: huge count skips presize", [empty_huge count] == 2 && g_set_capacity_calls == 0);

    [cf2 setSet:cf2];
    check("cf setSet:self preserves", [cf2 count] == 50);
    g_set_capacity_calls = 0;
    [cf2 setSet:[NSSet setWithItems:objs count:12 mutable:NO]];
    check("cf setSet: replaces and presizes", [cf2 count] == 12 && g_set_capacity_calls == 1 && g_last_capacity == 12);
    [cf2 setSet:nil];
    check("cf setSet:nil clears", [cf2 count] == 0);

    __NSCFSet *imm = (__NSCFSet *)[__NSCFSet setWithItems:objs count:2 mutable:NO];
    [imm minusSet:imm];
    [imm intersectSet:imm];
    [imm unionSet:imm];
    [imm setSet:imm];
    [imm minusSet:nil];
    [imm intersectSet:nil];
    [imm unionSet:nil];
    [imm setSet:nil];
    check("cf immutable raises 8 times (incl nil)", g_invalid_mutations == 8);

    // MockCountedSet tests (category fallback)
    id dup_init[3] = { objs[0], objs[0], objs[1] };
    MockCountedSet *cs = (MockCountedSet *)[MockCountedSet setWithItems:dup_init count:3 mutable:YES];
    id u_arr[2] = { objs[0], objs[2] };
    [cs unionSet:[NSSet setWithItems:u_arr count:2 mutable:NO]];
    check("counted unionSet does not bump existing", [cs countForObject:objs[0]] == 2 && [cs countForObject:objs[2]] == 1);
    [cs unionSet:cs];
    check("counted unionSet:self", [cs countForObject:objs[0]] == 2);
    [cs minusSet:cs];
    check("counted minusSet:self decrements by 1", [cs countForObject:objs[0]] == 1 && [cs countForObject:objs[1]] == 0 && [cs countForObject:objs[2]] == 0);
    [cs setSet:cs];
    check("counted setSet:self does not wipe", [cs countForObject:objs[0]] == 1);

    // >128 absent items in MockCountedSet intersectSet: (exercises malloc + realloc) and minusSet:other (>64)
    id big_dup[320];
    for (int i = 0; i < 160; i++) {
        big_dup[i * 2] = objs[i];
        big_dup[i * 2 + 1] = objs[i];
    }
    MockCountedSet *cs_big = (MockCountedSet *)[MockCountedSet setWithItems:big_dup count:320 mutable:YES];
    [cs_big intersectSet:[NSSet setWithItems:objs + 10 count:20 mutable:NO]];
    check("counted intersectSet >128 absent decrements by 1", [cs_big count] == 160 && [cs_big countForObject:objs[10]] == 2 && [cs_big countForObject:objs[9]] == 1);
    [cs_big minusSet:[NSSet setWithItems:objs + 80 count:70 mutable:NO]];
    check("counted minusSet:other >64", [cs_big count] == 90 && [cs_big countForObject:objs[80]] == 0 && [cs_big countForObject:objs[10]] == 2);
    [cs_big minusSet:cs_big];
    check("counted minusSet:self >64", [cs_big count] == 20 && [cs_big countForObject:objs[10]] == 1 && [cs_big countForObject:objs[9]] == 0);

    // Re-entrant -dealloc during minusSet:self must retain snapshot entries across the loop.
    ReentrantVictim *v1 = [[ReentrantVictim alloc] init];
    ReentrantVictim *v2 = [[ReentrantVictim alloc] init];
    id v_arr[2] = { v1, v2 };
    MockCountedSet *cs_re = (MockCountedSet *)[MockCountedSet setWithItems:v_arr count:2 mutable:YES];
    cs_re->_release_on_remove = YES;
    v1->_targetSet = cs_re;
    v1->_otherToRemove = v2;
    v2->_targetSet = cs_re;
    v2->_otherToRemove = nil;
    [cs_re minusSet:cs_re];
    check("reentrant minusSet:self no UAF", [cs_re count] == 0 && v1->_deallocd && v2->_deallocd && g_uaf_hits == 0);

    check("balanced retain/release", g_retain_calls == g_release_calls - g_remove_releases);
    check("zero NSMutableArray allocations", g_mutable_array_allocs == 0);
    check("zero fast-enumeration mutations", g_enum_mutations == 0);
    check("zero unexpected exceptions", g_exceptions_raised == 0);
    return g_failures ? 1 : 0;
}
