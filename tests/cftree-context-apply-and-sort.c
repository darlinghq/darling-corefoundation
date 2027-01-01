// Regression tests for CFTree context management (custom NULL info, reentrant
// retain/release, callback allocation OOM), CFTreeSortChildren (128 and >128
// children), and Darling defensive hardening (NULL info with CFRetain/CFRelease,
// NULL context, removal during apply, root InsertSibling guard).
// Build: clang -framework CoreFoundation tests/cftree-context-apply-and-sort.c -o test
// (add -DDARLING=1 on Darling for Darling-specific defensive hardening checks)

#include <CoreFoundation/CoreFoundation.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static int gFailures = 0;

#define EXPECT(cond, msg)                                                      \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "FAIL line %d: %s\n", __LINE__, (msg));            \
            gFailures++;                                                       \
        }                                                                      \
    } while (0)

#define EXPECTF(cond, fmt, ...)                                                \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "FAIL line %d: " fmt "\n", __LINE__, __VA_ARGS__); \
            gFailures++;                                                       \
        }                                                                      \
    } while (0)

typedef struct {
    int refcount;
    int value;
} NodeBox;

static const void *boxRetain(const void *info) {
    NodeBox *b = (NodeBox *)info;
    b->refcount++;
    return info;
}

static void boxRelease(const void *info) {
    NodeBox *b = (NodeBox *)info;
    b->refcount--;
}

// Custom callbacks that explicitly handle NULL info (must NOT be skipped).
static int gNullCustomRetains = 0;
static int gNullCustomReleases = 0;
static int gNullCustomDescs = 0;

static const void *nullAcceptingRetain(const void *info) {
    gNullCustomRetains++;
    return info;
}

static void nullAcceptingRelease(const void *info) {
    (void)info;
    gNullCustomReleases++;
}

static CFStringRef nullAcceptingCopyDesc(const void *info) {
    (void)info;
    gNullCustomDescs++;
    return (CFStringRef)CFRetain(CFSTR("custom-null-desc"));
}

// Reentrant retain callback: verifies tree still shows old context during retain,
// and optionally performs a nested CFTreeSetContext.
static CFTreeRef gReentrantTree = NULL;
static void *gExpectedOldInfo = NULL;
static int gSawConsistentOldContext = 0;
static int gDoNestedSet = 0;
static NodeBox *gNestedBox = NULL;

static const void *reentrantRetain(const void *info) {
    NodeBox *b = (NodeBox *)info;
    b->refcount++;
    if (gReentrantTree != NULL) {
        CFTreeContext cur = { 0, NULL, NULL, NULL, NULL };
        CFTreeGetContext(gReentrantTree, &cur);
        if (cur.info == gExpectedOldInfo && cur.retain == boxRetain && cur.release == boxRelease) {
            gSawConsistentOldContext = 1;
        }
        if (gDoNestedSet && gNestedBox != NULL) {
            gDoNestedSet = 0;
            CFTreeContext nested = { 0, gNestedBox, boxRetain, boxRelease, NULL };
            CFTreeSetContext(gReentrantTree, &nested);
        }
    }
    return info;
}

static CFComparisonResult compareNodeBoxTrees(const void *v1, const void *v2, void *ctx) {
    (void)ctx;
    CFTreeContext c1 = { 0, NULL, NULL, NULL, NULL };
    CFTreeContext c2 = { 0, NULL, NULL, NULL, NULL };
    CFTreeGetContext((CFTreeRef)v1, &c1);
    CFTreeGetContext((CFTreeRef)v2, &c2);
    int a = ((NodeBox *)c1.info)->value;
    int b = ((NodeBox *)c2.info)->value;
    if (a < b) return kCFCompareLessThan;
    if (a > b) return kCFCompareGreaterThan;
    return kCFCompareEqualTo;
}

#if defined(__DARLING__) || defined(DARLING)
typedef struct {
    int visited;
    int removed;
} RemoveApplyCtx;

static void removeEveryOtherChild(const void *val, void *ctx) {
    RemoveApplyCtx *st = (RemoveApplyCtx *)ctx;
    CFTreeRef child = (CFTreeRef)val;
    CFTreeContext c = { 0, NULL, NULL, NULL, NULL };
    CFTreeGetContext(child, &c);
    st->visited++;
    if ((((NodeBox *)c.info)->value % 2) == 0) {
        CFTreeRemove(child);
        st->removed++;
    }
}
#endif

typedef struct {
    int failAllocs;
    int allowBeforeFail;
    int allocCount;
    int freeCount;
} FailAllocState;

static void *failingAlloc(CFIndex allocSize, CFOptionFlags hint, void *info) {
    (void)hint;
    FailAllocState *st = (FailAllocState *)info;
    if (st->failAllocs) {
        if (st->allowBeforeFail > 0) {
            st->allowBeforeFail--;
        } else {
            return NULL;
        }
    }
    void *p = malloc((size_t)(allocSize > 0 ? allocSize : 1));
    if (p) st->allocCount++;
    return p;
}

static void failingDealloc(void *ptr, void *info) {
    if (!ptr) return;
    FailAllocState *st = (FailAllocState *)info;
    st->freeCount++;
    free(ptr);
}

typedef struct {
    CFTreeRef root;
    CFTreeRef extra;
    int seen[8];
    int count;
} StepApplyCtx;

#if defined(__DARLING__) || defined(DARLING)
// Removes the child after the first one, and appends one while at the last.
static void removeNextAndAppend(const void *val, void *ctx) {
    StepApplyCtx *step = (StepApplyCtx *)ctx;
    CFTreeRef child = (CFTreeRef)val;
    CFTreeContext context = { 0, NULL, NULL, NULL, NULL };
    CFTreeGetContext(child, &context);
    int value = ((NodeBox *)context.info)->value;
    if (step->count < 8) step->seen[step->count++] = value;
    if (value == 0) CFTreeRemove(CFTreeGetNextSibling(child));
    if (value == 3) CFTreeAppendChild(step->root, step->extra);
}
#endif

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);

    // 1. Custom callbacks with NULL info MUST still be invoked (retain, copyDescription, release).
    {
        CFTreeContext customNull = { 0, NULL, nullAcceptingRetain, nullAcceptingRelease, nullAcceptingCopyDesc };
        CFTreeRef t = CFTreeCreate(kCFAllocatorDefault, &customNull);
        EXPECT(t != NULL, "CFTreeCreate with custom callbacks and NULL info must succeed");
        if (t != NULL) {
            EXPECTF(gNullCustomRetains == 1, "custom retain(NULL) must be called (got %d)", gNullCustomRetains);
            CFStringRef desc = CFCopyDescription(t);
            EXPECT(desc != NULL, "CFCopyDescription with custom copyDescription(NULL) must succeed");
            EXPECTF(gNullCustomDescs == 1, "custom copyDescription(NULL) must be called (got %d)", gNullCustomDescs);
            if (desc) CFRelease(desc);
            CFRelease(t);
            EXPECTF(gNullCustomReleases == 1, "custom release(NULL) must be called on dealloc (got %d)", gNullCustomReleases);
        }
    }

    // 2. Reentrant retain during CFTreeSetContext sees consistent old state and
    //    survives a nested CFTreeSetContext without double-release or leak.
    {
        NodeBox origBox = { 1, 10 };
        NodeBox nestedBox = { 1, 20 };
        NodeBox outerBox = { 1, 30 };
        CFTreeContext origCtx = { 0, &origBox, boxRetain, boxRelease, NULL };
        CFTreeRef t = CFTreeCreate(kCFAllocatorDefault, &origCtx);
        EXPECT(t != NULL && origBox.refcount == 2, "CFTreeCreate must retain origBox");
        if (t != NULL) {
            gReentrantTree = t;
            gExpectedOldInfo = &origBox;
            gSawConsistentOldContext = 0;
            gDoNestedSet = 1;
            gNestedBox = &nestedBox;

            CFTreeContext outerCtx = { 0, &outerBox, reentrantRetain, boxRelease, NULL };
            CFTreeSetContext(t, &outerCtx);
            gReentrantTree = NULL;

            EXPECT(gSawConsistentOldContext == 1, "reentrant retain must see consistent old context");
            EXPECTF(origBox.refcount == 1, "origBox must be released once (ref=%d)", origBox.refcount);
            EXPECTF(nestedBox.refcount == 1, "nestedBox must be replaced and released once (ref=%d)", nestedBox.refcount);
            EXPECTF(outerBox.refcount == 2, "outerBox must remain retained (ref=%d)", outerBox.refcount);

            CFTreeContext finalCtx = { 0, NULL, NULL, NULL, NULL };
            CFTreeGetContext(t, &finalCtx);
            EXPECT(finalCtx.info == &outerBox, "final context must hold outerBox");
            CFRelease(t);
            EXPECTF(outerBox.refcount == 1, "outerBox must be released on dealloc (ref=%d)", outerBox.refcount);
        }
    }

    // 3. CFTreeSortChildren at exact 128 (stack buffer) and 160 (>128 heap temp buffer),
    //    verifying sort order and _rightmostChild update.
    {
        CFTreeContext emptyCtx = { 0, NULL, NULL, NULL, NULL };
        int sizes[2] = { 128, 160 };
        for (int s = 0; s < 2; s++) {
            int n = sizes[s];
            CFTreeRef root = CFTreeCreate(kCFAllocatorDefault, &emptyCtx);
            NodeBox boxes[160];
            for (int i = 0; i < n; i++) {
                boxes[i].refcount = 1;
                boxes[i].value = (n - 1 - i);
                CFTreeContext cc = { 0, &boxes[i], NULL, NULL, NULL };
                CFTreeRef child = CFTreeCreate(kCFAllocatorDefault, &cc);
                CFTreeAppendChild(root, child);
                CFRelease(child);
            }

            CFTreeSortChildren(root, compareNodeBoxTrees, NULL);
            EXPECTF(CFTreeGetChildCount(root) == n, "sorted child count expected %d got %ld",
                    n, (long)CFTreeGetChildCount(root));

            for (int i = 0; i < n; i++) {
                CFTreeRef ch = CFTreeGetChildAtIndex(root, i);
                EXPECT(ch != NULL, "sorted child must be non-NULL");
                if (ch == NULL) break;
                CFTreeContext got = { 0, NULL, NULL, NULL, NULL };
                CFTreeGetContext(ch, &got);
                if (((NodeBox *)got.info)->value != i) {
                    EXPECTF(0, "n=%d sorted child[%d] expected %d got %d", n, i, i, ((NodeBox *)got.info)->value);
                    break;
                }
            }

            NodeBox tailBox = { 1, 999 };
            CFTreeContext tailCtx = { 0, &tailBox, NULL, NULL, NULL };
            CFTreeRef tail = CFTreeCreate(kCFAllocatorDefault, &tailCtx);
            CFTreeAppendChild(root, tail);
            CFRelease(tail);
            CFTreeRef last = CFTreeGetChildAtIndex(root, n);
            EXPECT(last != NULL, "last child after append must be non-NULL");
            if (last != NULL) {
                CFTreeContext lastCtx = { 0, NULL, NULL, NULL, NULL };
                CFTreeGetContext(last, &lastCtx);
                EXPECT(((NodeBox *)lastCtx.info)->value == 999,
                       "append after sort must attach at new rightmostChild");
            }
            CFRelease(root);
        }
    }

    // 4. OOM on CFTreeCreate callback allocation (2nd alloc) and CFTreeSetContext callback alloc.
    {
        FailAllocState st = { 0, 0, 0, 0 };
        CFAllocatorContext actx = { 0, &st, NULL, NULL, NULL, failingAlloc, NULL, failingDealloc, NULL };
        CFAllocatorRef alloc = CFAllocatorCreate(kCFAllocatorDefault, &actx);

        NodeBox createBox = { 1, 5 };
        CFTreeContext createCtx = { 0, &createBox, boxRetain, boxRelease, NULL };
        st.failAllocs = 1;
        st.allowBeforeFail = 1; // let _CFRuntimeCreateInstance succeed, fail callbacks alloc
        CFTreeRef oomTree = CFTreeCreate(alloc, &createCtx);
        st.failAllocs = 0;
        st.allowBeforeFail = 0;
        EXPECT(oomTree == NULL && createBox.refcount == 1,
               "CFTreeCreate OOM on callbacks alloc must return NULL without retaining info");

        NodeBox origBox = { 1, 7 };
        CFTreeContext origCtx = { 0, &origBox, boxRetain, boxRelease, NULL };
        CFTreeRef t = CFTreeCreate(alloc, &origCtx);
        EXPECT(t != NULL && origBox.refcount == 2, "CFTreeCreate with custom allocator must succeed");
        if (t != NULL) {
            NodeBox newBox = { 1, 8 };
            CFTreeContext newCtx = { 0, &newBox, boxRetain, boxRelease, NULL };
            st.failAllocs = 1;
            CFTreeSetContext(t, &newCtx);
            st.failAllocs = 0;

            CFTreeContext afterOom = { 0, NULL, NULL, NULL, NULL };
            CFTreeGetContext(t, &afterOom);
            EXPECT(afterOom.info == &origBox && origBox.refcount == 2 && newBox.refcount == 1,
                   "CFTreeSetContext OOM must preserve original context");
            CFRelease(t);
            EXPECTF(origBox.refcount == 1, "original box must be released on dealloc (ref=%d)", origBox.refcount);
        }
        EXPECTF(st.allocCount > 0 && st.allocCount == st.freeCount,
                "custom allocator alloc/free mismatch (alloc=%d free=%d)", st.allocCount, st.freeCount);
        CFRelease(alloc);
    }

#if defined(__DARLING__) || defined(DARLING)
    // 5. Darling defensive hardening: NULL info with CFRetain/CFRelease/CFCopyDescription,
    //    NULL context in CFTreeCreate/SetContext/GetContext, NULL comparator, negative index,
    //    removal during CFTreeApplyFunctionToChildren, and root/parented CFTreeInsertSibling.
    {
        CFTreeContext cfNull = { 0, NULL, CFRetain, CFRelease, CFCopyDescription };
        CFTreeRef t = CFTreeCreate(kCFAllocatorDefault, &cfNull);
        EXPECT(t != NULL, "CFTreeCreate with CFRetain/CFRelease and NULL info must succeed");
        if (t != NULL) {
            CFStringRef desc = CFCopyDescription(t);
            EXPECT(desc != NULL && CFStringGetLength(desc) > 0, "CFCopyDescription with NULL CFType info must succeed");
            if (desc) CFRelease(desc);

            CFStringRef s = CFStringCreateWithCString(kCFAllocatorDefault, "hello", kCFStringEncodingUTF8);
            CFTreeContext cfStr = { 0, (void *)s, CFRetain, CFRelease, CFCopyDescription };
            CFTreeSetContext(t, &cfStr);
            CFRelease(s);

            CFTreeSetContext(t, NULL);
            CFTreeContext got = { 0, (void *)(uintptr_t)1, NULL, NULL, NULL };
            CFTreeGetContext(t, &got);
            EXPECT(got.info == NULL && got.retain == NULL && got.release == NULL,
                   "CFTreeSetContext(NULL) must reset context to NULL");
            CFTreeGetContext(t, NULL);
            EXPECT(CFTreeGetChildAtIndex(t, -1) == NULL, "negative child index must return NULL");
            CFTreeSortChildren(t, NULL, NULL);
            CFRelease(t);
        }

        CFTreeRef nullCtxTree = CFTreeCreate(kCFAllocatorDefault, NULL);
        EXPECT(nullCtxTree != NULL, "CFTreeCreate(NULL) must not crash");
        if (nullCtxTree) CFRelease(nullCtxTree);

        // Safe removal of current child during CFTreeApplyFunctionToChildren.
        CFTreeContext emptyCtx = { 0, NULL, NULL, NULL, NULL };
        CFTreeRef root = CFTreeCreate(kCFAllocatorDefault, &emptyCtx);
        enum { kChildren = 8 };
        NodeBox boxes[kChildren];
        for (int i = 0; i < kChildren; i++) {
            boxes[i].refcount = 1;
            boxes[i].value = i;
            CFTreeContext cc = { 0, &boxes[i], boxRetain, boxRelease, NULL };
            CFTreeRef child = CFTreeCreate(kCFAllocatorDefault, &cc);
            CFTreeAppendChild(root, child);
            CFRelease(child);
        }

        RemoveApplyCtx rctx = { 0, 0 };
        CFTreeApplyFunctionToChildren(root, removeEveryOtherChild, &rctx);
        EXPECTF(rctx.visited == kChildren, "applier must visit all %d children (got %d)", kChildren, rctx.visited);
        EXPECTF(rctx.removed == kChildren / 2, "expected %d removals (got %d)", kChildren / 2, rctx.removed);
        EXPECTF(CFTreeGetChildCount(root) == kChildren / 2,
                "remaining child count expected %d (got %ld)", kChildren / 2, (long)CFTreeGetChildCount(root));
        for (int i = 0; i < kChildren; i++) {
            int exp = ((i % 2) == 0) ? 1 : 2;
            EXPECTF(boxes[i].refcount == exp, "box[%d] refcount expected %d got %d", i, exp, boxes[i].refcount);
        }

        // The applier removes the next child, and appends one.
        CFTreeRef parent = CFTreeCreate(kCFAllocatorDefault, &emptyCtx);
        NodeBox stepBoxes[5];
        StepApplyCtx step = { parent, NULL, { 0 }, 0 };
        for (int i = 0; i < 5; i++) {
            stepBoxes[i].refcount = 1;
            stepBoxes[i].value = i;
            CFTreeContext cc = { 0, &stepBoxes[i], boxRetain, boxRelease, NULL };
            CFTreeRef child = CFTreeCreate(kCFAllocatorDefault, &cc);
            if (i < 4) {
                CFTreeAppendChild(parent, child);
                CFRelease(child);
            } else {
                step.extra = child;
            }
        }
        CFTreeApplyFunctionToChildren(parent, removeNextAndAppend, &step);
        EXPECTF(step.count == 4 && step.seen[0] == 0 && step.seen[1] == 2 && step.seen[2] == 3 && step.seen[3] == 4,
                "expected to visit 0 2 3 4 (got %d: %d %d %d %d)", step.count, step.seen[0], step.seen[1],
                step.seen[2], step.seen[3]);
        CFRelease(step.extra);
        CFRelease(parent);
        for (int i = 0; i < 5; i++) {
            EXPECTF(stepBoxes[i].refcount == 1, "stepBoxes[%d] refcount expected 1 got %d", i, stepBoxes[i].refcount);
        }

        // CFTreeInsertSibling on root and with already-parented sibling.
        NodeBox sibBox = { 1, 99 };
        CFTreeContext sibCtx = { 0, &sibBox, boxRetain, boxRelease, NULL };
        CFTreeRef sib = CFTreeCreate(kCFAllocatorDefault, &sibCtx);
        CFTreeInsertSibling(root, sib);
        EXPECT(CFTreeGetNextSibling(root) == NULL && CFTreeGetParent(sib) == NULL,
               "InsertSibling on root must be a no-op");
        CFTreeRef firstChild = CFTreeGetFirstChild(root);
        CFTreeRef secondChild = (firstChild != NULL) ? CFTreeGetNextSibling(firstChild) : NULL;
        if (firstChild != NULL && secondChild != NULL) {
            CFTreeInsertSibling(firstChild, secondChild);
            EXPECTF(CFTreeGetChildCount(root) == kChildren / 2,
                    "InsertSibling with already-parented sibling must be a no-op (got %ld)",
                    (long)CFTreeGetChildCount(root));
        }
        CFRelease(sib);
        EXPECTF(sibBox.refcount == 1, "orphan sibling must not be leaked (ref=%d)", sibBox.refcount);

        CFRelease(root);
        for (int i = 0; i < kChildren; i++) {
            EXPECTF(boxes[i].refcount == 1, "box[%d] leaked after root release (ref=%d)", i, boxes[i].refcount);
        }
    }
#endif

    if (gFailures != 0) {
        fprintf(stderr, "TOTAL FAILURES: %d\n", gFailures);
        return 1;
    }
    printf("ALL PASSED\n");
    return 0;
}
