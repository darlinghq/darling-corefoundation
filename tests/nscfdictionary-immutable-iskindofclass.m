#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;

static void check_result(const char *label, BOOL ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    failures += !ok;
}

static void check_immutable_dict(const char *label, NSDictionary *d)
{
    char buf[192];
    snprintf(buf, sizeof(buf), "%s is non-nil", label);
    check_result(buf, d != nil);
    snprintf(buf, sizeof(buf), "%s isKindOfClass:NSDictionary == YES", label);
    check_result(buf, [d isKindOfClass:[NSDictionary class]]);
    snprintf(buf, sizeof(buf), "%s isKindOfClass:NSMutableDictionary == NO", label);
    check_result(buf, ![d isKindOfClass:[NSMutableDictionary class]]);
    snprintf(buf, sizeof(buf), "%s isKindOfClass:NSObject == YES", label);
    check_result(buf, [d isKindOfClass:[NSObject class]]);
    snprintf(buf, sizeof(buf), "%s isKindOfClass:[d class] == YES", label);
    check_result(buf, [d isKindOfClass:[d class]]);
    snprintf(buf, sizeof(buf), "%s isKindOfClass:NSArray == NO", label);
    check_result(buf, ![d isKindOfClass:[NSArray class]]);
    snprintf(buf, sizeof(buf), "%s isKindOfClass:Nil == NO", label);
    check_result(buf, ![d isKindOfClass:Nil]);
}

static void check_mutable_dict(const char *label, NSMutableDictionary *d)
{
    char buf[192];
    snprintf(buf, sizeof(buf), "%s is non-nil", label);
    check_result(buf, d != nil);
    snprintf(buf, sizeof(buf), "%s isKindOfClass:NSDictionary == YES", label);
    check_result(buf, [d isKindOfClass:[NSDictionary class]]);
    snprintf(buf, sizeof(buf), "%s isKindOfClass:NSMutableDictionary == YES", label);
    check_result(buf, [d isKindOfClass:[NSMutableDictionary class]]);
    snprintf(buf, sizeof(buf), "%s isKindOfClass:Nil == NO", label);
    check_result(buf, ![d isKindOfClass:Nil]);
    [d setObject:@"mutated-value" forKey:@"mutated-key"];
    snprintf(buf, sizeof(buf), "%s supports setObject:forKey:", label);
    check_result(buf, [[d objectForKey:@"mutated-key"] isEqual:@"mutated-value"]);
}

int main(void)
{
    @autoreleasepool
    {
        id keys3[3] = { @"a", @"b", @"c" };
        id vals3[3] = { @"1", @"2", @"3" };

        NSDictionary *immEmpty = [NSDictionary dictionary];
        NSDictionary *immOne = [NSDictionary dictionaryWithObject:@"v" forKey:@"k"];
        NSDictionary *immThree = [NSDictionary dictionaryWithObjects:vals3 forKeys:keys3 count:3];

        CFStringRef cfKeys[1] = { CFSTR("cfk") };
        CFStringRef cfVals[1] = { CFSTR("cfv") };
        CFDictionaryRef cfImm = CFDictionaryCreate(kCFAllocatorDefault,
                                                   (const void **)cfKeys,
                                                   (const void **)cfVals,
                                                   1,
                                                   &kCFTypeDictionaryKeyCallBacks,
                                                   &kCFTypeDictionaryValueCallBacks);

        NSMutableDictionary *mutSource = [NSMutableDictionary dictionaryWithObject:@"v" forKey:@"k"];
        CFDictionaryRef cfImmCopy = CFDictionaryCreateCopy(kCFAllocatorDefault, (CFDictionaryRef)mutSource);
        NSDictionary *immCopy = [[mutSource copy] autorelease];

        check_immutable_dict("NSDictionary dictionary", immEmpty);
        check_immutable_dict("NSDictionary dictionaryWithObject:forKey:", immOne);
        check_immutable_dict("NSDictionary 3-entry", immThree);
        check_immutable_dict("CFDictionaryCreate", (NSDictionary *)cfImm);
        check_immutable_dict("CFDictionaryCreateCopy", (NSDictionary *)cfImmCopy);
        check_immutable_dict("mut.copy", immCopy);

        NSMutableDictionary *mutEmpty = [NSMutableDictionary dictionary];
        NSMutableDictionary *mutOne = [NSMutableDictionary dictionaryWithObject:@"v" forKey:@"k"];
        CFMutableDictionaryRef cfMut = CFDictionaryCreateMutable(kCFAllocatorDefault,
                                                                 0,
                                                                 &kCFTypeDictionaryKeyCallBacks,
                                                                 &kCFTypeDictionaryValueCallBacks);
        CFMutableDictionaryRef cfMutCopy = CFDictionaryCreateMutableCopy(kCFAllocatorDefault, 0, cfImm);
        NSMutableDictionary *mutCopy = [[immOne mutableCopy] autorelease];

        check_mutable_dict("NSMutableDictionary dictionary", mutEmpty);
        check_mutable_dict("NSMutableDictionary dictionaryWithObject:forKey:", mutOne);
        check_mutable_dict("CFDictionaryCreateMutable", (NSMutableDictionary *)cfMut);
        check_mutable_dict("CFDictionaryCreateMutableCopy", (NSMutableDictionary *)cfMutCopy);
        check_mutable_dict("imm.mutableCopy", mutCopy);

        // Exercise enumerateKeysAndObjectsUsingBlock: on immutable dictionaries (empty, 1-entry, 3-entry, early stop).
        __block NSUInteger visited = 0;
        [immEmpty enumerateKeysAndObjectsUsingBlock:^(id key, id obj, BOOL *stop) {
            (void)key;
            (void)obj;
            (void)stop;
            visited++;
        }];
        check_result("immutable empty enumerate visits 0", visited == 0);

        NSMutableDictionary *seenOne = [NSMutableDictionary dictionary];
        [immOne enumerateKeysAndObjectsUsingBlock:^(id key, id obj, BOOL *stop) {
            (void)stop;
            [seenOne setObject:obj forKey:key];
        }];
        check_result("immutable 1-entry enumerate visits entry",
                     [seenOne count] == 1 && [[seenOne objectForKey:@"k"] isEqual:@"v"]);

        NSMutableDictionary *seenThree = [NSMutableDictionary dictionary];
        [immThree enumerateKeysAndObjectsUsingBlock:^(id key, id obj, BOOL *stop) {
            (void)stop;
            [seenThree setObject:obj forKey:key];
        }];
        check_result("immutable 3-entry enumerate visits all entries",
                     [seenThree count] == 3 &&
                     [[seenThree objectForKey:@"a"] isEqual:@"1"] &&
                     [[seenThree objectForKey:@"b"] isEqual:@"2"] &&
                     [[seenThree objectForKey:@"c"] isEqual:@"3"]);

        __block NSUInteger stopCount = 0;
        [immThree enumerateKeysAndObjectsUsingBlock:^(id key, id obj, BOOL *stop) {
            (void)key;
            (void)obj;
            stopCount++;
            *stop = YES;
        }];
        check_result("immutable 3-entry enumerate honors *stop = YES", stopCount == 1);

        // Mutable dictionary enumeration must remain safe to mutate during iteration (snapshot path).
        NSMutableDictionary *mutIter = [NSMutableDictionary dictionaryWithObjects:vals3 forKeys:keys3 count:3];
        __block NSUInteger mutVisited = 0;
        [mutIter enumerateKeysAndObjectsUsingBlock:^(id key, id obj, BOOL *stop) {
            (void)obj;
            (void)stop;
            mutVisited++;
            [mutIter removeObjectForKey:key];
        }];
        check_result("mutable enumerate supports mutation during iteration",
                     mutVisited == 3 && [mutIter count] == 0);

        if (cfImm != NULL)
            CFRelease(cfImm);
        if (cfImmCopy != NULL)
            CFRelease(cfImmCopy);
        if (cfMut != NULL)
            CFRelease(cfMut);
        if (cfMutCopy != NULL)
            CFRelease(cfMutCopy);
    }
    printf("failures=%d\n", failures);
    return failures ? 1 : 0;
}
