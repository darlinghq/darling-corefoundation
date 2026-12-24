/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Host unit test harness for NSSharedKeySet and NSSharedKeyDictionary. */
#include "mock.h"
#include "sks_body.inc"
#include "skd_body.inc"

static int g_pass = 0, g_fail = 0;
static void check(int cond, const char *name) {
    if (cond) g_pass++;
    else { g_fail++; printf("FAIL: %s\n", name); }
}

static void test_keyset(void) {
    /* Empty key set: 0 mallocs, safe bounds, autoreleased allKeys */
    reset_counters();
    NSSharedKeySet *empty = [[NSSharedKeySet alloc] initWithKeys:NULL count:0];
    check(empty != nil && [empty count] == 0 && [empty isEmpty] && g_mallocs == 0,
          "empty keyset zero malloc");
    check([empty keyAtIndex:0] == nil && [empty maximumIndex] == 0 && [empty indexForKey:@"x"] == NSNotFound,
          "empty keyset safe bounds");
    check([[empty allKeys] count] == 0, "empty keyset allKeys empty");
    NSFastEnumerationState est = { 0 };
    id ebuf[4];
    check([empty countByEnumeratingWithState:&est objects:ebuf count:4] == 0,
          "empty keyset fast enum returns 0");
    [empty release];

    check([[NSSharedKeySet alloc] initWithKeys:NULL count:3] == nil,
          "NULL keys with count > 0 returns nil");
    check([NSSharedKeySet keySetWithKeys:nil] != nil && [[NSSharedKeySet keySetWithKeys:nil] isEmpty],
          "keySetWithKeys:nil returns empty set");
    check([[NSSharedKeySet keySetWithKeys:[NSArray array]] isEmpty],
          "keySetWithKeys:empty returns empty set");

    /* Small keyset (<= 8) dedup + order + fast enum + indexForKey:nil */
    TrackedObj *k1 = [TrackedObj keyWithName:"alpha"];
    TrackedObj *k2 = [TrackedObj keyWithName:"beta"];
    TrackedObj *k1d = [TrackedObj keyWithName:"alpha"];
    id smallKeys[3] = { k1, k2, k1d };
    NSSharedKeySet *sksSmall = [[NSSharedKeySet alloc] initWithKeys:smallKeys count:3];
    check([sksSmall count] == 2 && [sksSmall indexForKey:k1] == 0 && [sksSmall indexForKey:k2] == 1 &&
          [sksSmall indexForKey:k1d] == 0 && [sksSmall indexForKey:nil] == NSNotFound &&
          [sksSmall keyAtIndex:2] == nil,
          "small keyset deduplicates, preserves order, handles nil");
    NSFastEnumerationState sst = { 0 };
    check([sksSmall countByEnumeratingWithState:&sst objects:ebuf count:4] == 2 &&
          sst.itemsPtr[0] == k1 && sst.itemsPtr[1] == k2,
          "small keyset fast enum returns keys");
    [sksSmall release];
    [k1 release]; [k2 release]; [k1d release];
    check(g_key_live == 0, "small keyset dealloc releases all keys");

    /* Exact boundary counts: 8 (linear), 9 (hashed), 9 -> 8 dedup (compact linear), 65 (heap temp) */
    const int N = 256;
    TrackedObj *arr[N];
    for (int i = 0; i < N; i++) {
        char buf[24]; snprintf(buf, sizeof(buf), "key_%d", i);
        arr[i] = [TrackedObj keyWithName:buf];
    }
    reset_counters();
    NSSharedKeySet *sks8 = [[NSSharedKeySet alloc] initWithKeys:(id *)arr count:8];
    check([sks8 count] == 8 && g_mallocs == 1 && [sks8 indexForKey:arr[7]] == 7,
          "count==8 linear single alloc");
    [sks8 release];

    reset_counters();
    NSSharedKeySet *sks9 = [[NSSharedKeySet alloc] initWithKeys:(id *)arr count:9];
    check([sks9 count] == 9 && g_mallocs == 1 && [sks9 indexForKey:arr[8]] == 8 &&
          [sks9 indexForKey:nil] == NSNotFound,
          "count==9 hashed single alloc");
    [sks9 release];

    id dup9[9];
    for (int i = 0; i < 8; i++) dup9[i] = arr[i];
    dup9[8] = arr[3];
    NSSharedKeySet *sks9to8 = [[NSSharedKeySet alloc] initWithKeys:dup9 count:9];
    check([sks9to8 count] == 8 && [sks9to8 indexForKey:arr[7]] == 7 && [sks9to8 indexForKey:arr[8]] == NSNotFound,
          "9->8 dedup compacts cleanly");
    [sks9to8 release];

    NSArray *ka65 = [NSArray arrayWithObjects:(const id *)arr count:65];
    reset_counters();
    NSSharedKeySet *sks65 = [NSSharedKeySet keySetWithKeys:ka65];
    check([sks65 count] == 65 && [sks65 indexForKey:arr[64]] == 64 && g_mallocs == 2,
          "keySetWithKeys(65) heap temp + keyset alloc freed cleanly");
    [sks65 release];
    [ka65 release];

    /* Throwing keySetWithKeys(65) frees heap temp buffer */
    arr[64]->_throwOnHash = 1;
    NSArray *ka65Bad = [NSArray arrayWithObjects:(const id *)arr count:65];
    long live65 = g_live_mallocs;
    long ex65 = g_exception_raises;
    @try { [NSSharedKeySet keySetWithKeys:ka65Bad]; } @catch (id e) { (void)e; }
    arr[64]->_throwOnHash = 0;
    check(g_exception_raises == ex65 + 1 && g_live_mallocs == live65,
          "throwing keySetWithKeys(65) frees temp buffer");
    [ka65Bad release];

    /* 256-key hash set: O(1) lookup, single-alloc, fast enum */
    reset_counters();
    NSSharedKeySet *sks = [[NSSharedKeySet alloc] initWithKeys:(id *)arr count:N];
    check([sks count] == N && g_mallocs == 1, "256-key set single allocation");
    TrackedObj *probe = [TrackedObj keyWithName:"key_255"];
    reset_counters();
    check([sks indexForKey:probe] == 255 && g_isequal_calls <= 4, "256-key set O(1) hash lookup");
    [probe release];
    NSFastEnumerationState st = { 0 };
    id buf[16];
    check([sks countByEnumeratingWithState:&st objects:buf count:16] == N &&
          st.itemsPtr[0] == arr[0] && st.itemsPtr[255] == arr[255],
          "keyset fast enumeration returns full _keys slice");
    check([sks countByEnumeratingWithState:&st objects:buf count:16] == 0,
          "keyset fast enumeration terminates");

    /* Hash collision chain + missing key on collision chain */
    TrackedObj *ck[12];
    for (int i = 0; i < 12; i++) {
        char cb[16]; snprintf(cb, sizeof(cb), "col_%d", i);
        ck[i] = [TrackedObj keyWithName:cb];
        ck[i]->_forceHash = 42;
    }
    NSSharedKeySet *colSet = [[NSSharedKeySet alloc] initWithKeys:(id *)ck count:12];
    TrackedObj *cmiss = [TrackedObj keyWithName:"col_miss"];
    cmiss->_forceHash = 42;
    check([colSet indexForKey:ck[11]] == 11 && [colSet indexForKey:cmiss] == NSNotFound,
          "collision chain finds last key and misses absent key");
    [cmiss release];
    [colSet release];
    for (int i = 0; i < 12; i++) [ck[i] release];

    /* Duplicates shrinking > 8 to 10 (still hashed) */
    id dup12[12];
    for (int i = 0; i < 10; i++) dup12[i] = arr[i];
    dup12[10] = arr[0]; dup12[11] = arr[5];
    NSSharedKeySet *shrunkH = [[NSSharedKeySet alloc] initWithKeys:dup12 count:12];
    check([shrunkH count] == 10 && [shrunkH indexForKey:arr[9]] == 9 && [shrunkH indexForKey:arr[10]] == NSNotFound,
          "dedup >8 staying >8 shifts hash metadata properly");
    [shrunkH release];

    /* Exception safety: nil key (<= 8 and > 8) and throwing hash (> 8) leak nothing */
    long liveBefore = g_live_mallocs;
    long keysBefore = g_key_live;
    id nilSmall[3] = { arr[0], nil, arr[1] };
    long exBefore = g_exception_raises;
    @try { [[NSSharedKeySet alloc] initWithKeys:nilSmall count:3]; } @catch (id e) { (void)e; }
    check(g_exception_raises == exBefore + 1 && g_live_mallocs == liveBefore,
          "nil key <=8 raises without leak");

    id nilBig[10];
    for (int i = 0; i < 10; i++) nilBig[i] = arr[i];
    nilBig[7] = nil;
    exBefore = g_exception_raises;
    @try { [[NSSharedKeySet alloc] initWithKeys:nilBig count:10]; } @catch (id e) { (void)e; }
    check(g_exception_raises == exBefore + 1 && g_live_mallocs == liveBefore,
          "nil key >8 raises and releases block");

    TrackedObj *badHash = [TrackedObj keyWithName:"boom"];
    badHash->_throwOnHash = 1;
    id throwBig[10];
    for (int i = 0; i < 9; i++) throwBig[i] = arr[i];
    throwBig[9] = badHash;
    exBefore = g_exception_raises;
    @try { [[NSSharedKeySet alloc] initWithKeys:throwBig count:10]; } @catch (id e) { (void)e; }
    [badHash release];
    check(g_exception_raises == exBefore + 1 && g_live_mallocs == liveBefore && g_key_live == keysBefore,
          "throwing hash >8 releases block and prior keys");

    [sks release];
    for (int i = 0; i < N; i++) [arr[i] release];
    check(g_key_live == 0, "256-key set dealloc releases all keys");
}

static void test_dictionary(void) {
    /* initWithKeySet:nil and empty keyset */
    check([[NSSharedKeyDictionary alloc] initWithKeySet:nil] == nil,
          "initWithKeySet:nil returns nil");
    NSSharedKeySet *eks = [[NSSharedKeySet alloc] initWithKeys:NULL count:0];
    NSSharedKeyDictionary *ed = [[NSSharedKeyDictionary alloc] initWithKeySet:eks];
    NSFastEnumerationState est = { 0 };
    id ebuf[4];
    check(ed != nil && [ed count] == 0 && [ed countByEnumeratingWithState:&est objects:ebuf count:4] == 0,
          "empty-keyset dict count and fast enum are 0");
    /* Side-only dict fast enum */
    TrackedObj *skOnly = [TrackedObj keyWithName:"only"];
    TrackedObj *svOnly = [TrackedObj valueWithTag:7];
    [ed setObject:svOnly forKey:skOnly];
    NSFastEnumerationState sOnly = { 0 };
    check([ed countByEnumeratingWithState:&sOnly objects:ebuf count:4] == 1 && ebuf[0] == skOnly,
          "side-only dict fast enum yields side key");
    check([ed countByEnumeratingWithState:&sOnly objects:ebuf count:4] == 0,
          "side-only dict fast enum terminates");
    [skOnly release]; [svOnly release];
    [ed release]; [eks release];

    TrackedObj *k[4];
    for (int i = 0; i < 4; i++) {
        char buf[16]; snprintf(buf, sizeof(buf), "k%d", i);
        k[i] = [TrackedObj keyWithName:buf];
    }
    NSArray *ka = [NSArray arrayWithObjects:(const id *)k count:4];
    NSSharedKeySet *sks = [NSSharedKeySet keySetWithKeys:ka];
    NSSharedKeyDictionary *d = [[NSSharedKeyDictionary alloc] initWithKeySet:sks];

    /* removeObjectForKey on absent shared key & nil key */
    [d removeObjectForKey:k[0]];
    check([d count] == 0, "remove absent shared key does not underflow count");
    long exBefore = g_exception_raises;
    @try { [d removeObjectForKey:nil]; } @catch (id e) { (void)e; }
    check(g_exception_raises == exBefore + 1, "removeObjectForKey:nil raises");

    /* Self-replacement at rc=1 for shared key */
    TrackedObj *v1 = [TrackedObj valueWithTag:100];
    [d setObject:v1 forKey:k[1]];
    [v1 release];
    [d setObject:v1 forKey:k[1]];
    check([d objectForKey:k[1]] == v1 && [d count] == 1, "self-replacement at rc=1 safe");

    /* Side keys: no KVO, throwing insert leaves _mutations unchanged */
    TrackedObj *sideK1 = [TrackedObj keyWithName:"side1"];
    TrackedObj *sideK2 = [TrackedObj keyWithName:"side2"];
    TrackedObj *sv1 = [TrackedObj valueWithTag:201];
    TrackedObj *sv2 = [TrackedObj valueWithTag:202];
    reset_counters();
    [d setObject:sv1 forKey:sideK1];
    [d setObject:sv2 forKey:sideK2];
    check(g_kvo_calls == 0 && [d count] == 3, "side dict inserts avoid KVO and count is 3");
    [sv1 release]; [sv2 release];
    /* Side key self-replacement */
    [d setObject:sv1 forKey:sideK1];
    check([d objectForKey:sideK1] == sv1 && [d count] == 3, "side-key self-replacement safe");

    /* Capture mutation counter, verify throwing side insert & absent side remove don't bump it */
    NSFastEnumerationState mst = { 0 };
    check([d countByEnumeratingWithState:&mst objects:ebuf count:1] == 1, "prime mutation probe");
    unsigned long mutBefore = *mst.mutationsPtr;
    TrackedObj *badSide = [TrackedObj keyWithName:"badSide"];
    badSide->_throwOnInsert = 1;
    exBefore = g_exception_raises;
    @try { [d setObject:v1 forKey:badSide]; } @catch (id e) { (void)e; }
    check(g_exception_raises == exBefore + 1 && *mst.mutationsPtr == mutBefore,
          "throwing side insert leaves mutations unchanged");
    [badSide release];
    TrackedObj *absentSide = [TrackedObj keyWithName:"absentSide"];
    [d removeObjectForKey:absentSide];
    check(*mst.mutationsPtr == mutBefore, "absent side remove leaves mutations unchanged");
    [absentSide release];

    /* Sparse fast enum with extra[0] clobber (NSFastEnumerationEnumerator.m:41) */
    NSFastEnumerationState st = { 0 };
    int seen = 0;
    while (1) {
        NSUInteger n = [d countByEnumeratingWithState:&st objects:ebuf count:1];
        if (n == 0) break;
        check(ebuf[0] != nil, "fast enum yielded non-nil key");
        st.extra[0] = 999;
        seen++;
    }
    check(seen == 3, "sparse fast enum survives extra[0] clobber and yields 3");

    /* len > 1 spanning primary + side in one call */
    NSFastEnumerationState spanSt = { 0 };
    id spanBuf[4] = { nil, nil, nil, nil };
    check([d countByEnumeratingWithState:&spanSt objects:spanBuf count:4] == 3,
          "fast enum len=4 spans primary + side");

    /* Early break inside _sideDic phase (after primary slot consumed) leaks 0 mallocs */
    NSFastEnumerationState ebSt = { 0 };
    id eb2[2];
    reset_counters();
    check([d countByEnumeratingWithState:&ebSt objects:eb2 count:2] == 2 && ebSt.extra[4] == 1 && g_mallocs == 0,
          "fast enum early break inside side phase zero malloc");

    /* getObjects:andKeys:count: partial side + NULL/both-NULL/0/over-count */
    [d getObjects:NULL andKeys:NULL count:3];
    [d getObjects:eb2 andKeys:eb2 count:0];
    id outO1[1] = { nil }, outK1[1] = { nil };
    [d getObjects:outO1 andKeys:outK1 count:1];
    check(outO1[0] == v1 && outK1[0] == k[1], "getObjects:count:1 returns primary");
    id outO2[2] = { nil, nil }, outK2[2] = { nil, nil };
    [d getObjects:outO2 andKeys:NULL count:2];
    check(outO2[0] == v1 && outO2[1] != nil, "getObjects partial side with NULL keys safe");
    [d getObjects:NULL andKeys:outK2 count:2];
    check(outK2[0] == k[1] && outK2[1] != nil, "getObjects partial side with NULL objects safe");
    id outO5[5] = { nil, nil, nil, nil, nil }, outK5[5] = { nil, nil, nil, nil, nil };
    [d getObjects:outO5 andKeys:outK5 count:5];
    check(outO5[0] == v1 && outO5[1] != nil && outO5[2] != nil && outO5[3] == nil,
          "getObjects count > dict.count fills exact 3");

    /* nil key / nil object */
    exBefore = g_exception_raises;
    @try { [d setObject:nil forKey:k[0]]; } @catch (id e) { (void)e; }
    check(g_exception_raises == exBefore + 1, "setObject:nil raises");
    exBefore = g_exception_raises;
    @try { [d setObject:v1 forKey:nil]; } @catch (id e) { (void)e; }
    check(g_exception_raises == exBefore + 1, "setObject:forKey:nil raises");
    check([d objectForKey:nil] == nil, "objectForKey:nil returns nil");

    /* remove present shared key, side key, and last side key */
    [d removeObjectForKey:k[1]];
    [d removeObjectForKey:sideK1];
    [d removeObjectForKey:sideK2];
    check([d count] == 0 && [d objectForKey:k[1]] == nil && [d objectForKey:sideK1] == nil,
          "remove shared and all side keys yields count 0");
    [d release]; [sks release]; [ka release];
    [sideK1 release]; [sideK2 release];
    for (int i = 0; i < 4; i++) [k[i] release];
    check(g_val_live == 0 && g_key_live == 0, "dict dealloc releases all keys and values");

    /* Hashed keyset (> 8) + _sideDic zero-leak check */
    TrackedObj *hk[10];
    for (int i = 0; i < 10; i++) {
        char hb[16]; snprintf(hb, sizeof(hb), "hk%d", i);
        hk[i] = [TrackedObj keyWithName:hb];
    }
    TrackedObj *hs = [TrackedObj keyWithName:"hside"];
    TrackedObj *hv1 = [TrackedObj valueWithTag:1], *hv2 = [TrackedObj valueWithTag:2];
    NSSharedKeySet *hks = [[NSSharedKeySet alloc] initWithKeys:(id *)hk count:10];
    NSSharedKeyDictionary *hd = [[NSSharedKeyDictionary alloc] initWithKeySet:hks];
    [hd setObject:hv1 forKey:hk[9]];
    [hd setObject:hv2 forKey:hs];
    [hv1 release]; [hv2 release]; [hs release];
    for (int i = 0; i < 10; i++) [hk[i] release];
    [hd release]; [hks release];
    check(g_key_live == 0 && g_val_live == 0, "hashed keyset + side dict dealloc releases all");

    /* keyEnumerator + multi-batch partial getObjects (> 16 side keys, rem < sideCount) */
    NSSharedKeySet *mbks = [[NSSharedKeySet alloc] initWithKeys:NULL count:0];
    NSSharedKeyDictionary *mbd = [[NSSharedKeyDictionary alloc] initWithKeySet:mbks];
    TrackedObj *mk[20];
    TrackedObj *mv[20];
    for (int i = 0; i < 20; i++) {
        char mb[16]; snprintf(mb, sizeof(mb), "mb%d", i);
        mk[i] = [TrackedObj keyWithName:mb];
        mv[i] = [TrackedObj valueWithTag:300 + i];
        [mbd setObject:mv[i] forKey:mk[i]];
        [mv[i] release];
    }
    id mbOut[18] = { nil };
    [mbd getObjects:mbOut andKeys:NULL count:18];
    int mbNonNil = 0;
    for (int i = 0; i < 18; i++) if (mbOut[i] != nil) mbNonNil++;
    check(mbNonNil == 18, "multi-batch partial getObjects (18 of 20) NULL keys safe");
    NSEnumerator *mke = [mbd keyEnumerator];
    int mseen = 0;
    while ([mke nextObject] != nil) mseen++;
    check(mseen == 20, "keyEnumerator yields exact 20 side keys");
    [mke release];
    [mbd release]; [mbks release];
    for (int i = 0; i < 20; i++) [mk[i] release];
    /* Note: mock autorelease is a no-op so [mbd keyEnumerator]'s allKeys array remains retained. */
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    NSInvalidArgumentException = @"NSInvalidArgumentException";
    reset_counters();
    test_keyset();
    test_dictionary();
    check(g_live_mallocs == 0, "no leaked mallocs");
    check(g_dead_messages == 0, "no unrecognized selectors");
    printf("PASS=%d FAIL=%d mallocs=%ld live_mallocs=%ld key_live=%ld val_live=%ld dead_msgs=%ld\n",
           g_pass, g_fail, g_mallocs, g_live_mallocs, g_key_live, g_val_live, g_dead_messages);
    return g_fail ? 1 : 0;
}