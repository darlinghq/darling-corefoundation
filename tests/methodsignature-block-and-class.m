/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

extern const char *_protocol_getMethodTypeEncoding(Protocol *p, SEL sel, BOOL isRequiredMethod, BOOL isInstanceMethod);

@interface NSMethodSignature (PrivateSPI)
- (NSString *)_typeString;
- (NSMethodSignature *)_signatureForBlockAtArgumentIndex:(NSInteger)idx;
- (Class)_classForObjectAtArgumentIndex:(NSInteger)idx;
@end

@protocol SampleRemoteInterface
- (void)fetchItems:(NSArray *)names
        completion:(void (^)(NSString *title, NSArray *items, NSError *error))reply;
- (NSProgress *)loadDocument:(NSString<NSCopying> *)name
                    delegate:(id<NSCopying>)delegate
                  completion:(void (^)(NSObject<NSSecureCoding> *obj))reply;
@end

static int failures = 0;
#define CHECK(cond, msg) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL line %d: %s\n", __LINE__, msg); \
		failures++; \
	} \
} while (0)

int main(void)
{
	@autoreleasepool {
		/* 1. Real protocol encoding flow matching WebKit _WKRemoteObjectInterface */
		const char *fetchTypes = _protocol_getMethodTypeEncoding(
			@protocol(SampleRemoteInterface),
			@selector(fetchItems:completion:),
			YES,
			YES);
		CHECK(fetchTypes != NULL, "fetchItems:completion: extended encoding present");
		if (fetchTypes != NULL) {
			NSMethodSignature *sig = [NSMethodSignature signatureWithObjCTypes:fetchTypes];
			CHECK(sig != nil, "fetchItems signature created");
			CHECK(sig.numberOfArguments == 4, "fetchItems has 4 arguments");
			CHECK([sig _classForObjectAtArgumentIndex:0] == nil, "self has no class annotation");
			CHECK([sig _classForObjectAtArgumentIndex:1] == nil, "_cmd has no class annotation");
			CHECK([sig _classForObjectAtArgumentIndex:2] == [NSArray class], "arg 2 is NSArray");
			CHECK([sig _signatureForBlockAtArgumentIndex:2] == nil, "arg 2 is not a block");
			CHECK([sig _classForObjectAtArgumentIndex:3] == nil, "block arg 3 must not report inner class");

			NSMethodSignature *blockSig = [sig _signatureForBlockAtArgumentIndex:3];
			CHECK(blockSig != nil, "block arg 3 returns non-nil block signature");
			if (blockSig != nil) {
				CHECK([blockSig _typeString] != nil, "block signature has _typeString");
				CHECK(blockSig.numberOfArguments == 4, "reply block has 4 args (block + 3 params)");
				NSInvocation *inv = [NSInvocation invocationWithMethodSignature:blockSig];
				CHECK(inv != nil, "NSInvocation created from reply block signature");
				CHECK([blockSig _classForObjectAtArgumentIndex:1] == [NSString class], "reply arg 1 is NSString");
				CHECK([blockSig _classForObjectAtArgumentIndex:2] == [NSArray class], "reply arg 2 is NSArray");
				CHECK([blockSig _classForObjectAtArgumentIndex:3] == [NSError class], "reply arg 3 is NSError");
			}
		}

		/* 2. Protocol-qualified class, protocol-only id, NSProgress return type */
		const char *loadTypes = _protocol_getMethodTypeEncoding(
			@protocol(SampleRemoteInterface),
			@selector(loadDocument:delegate:completion:),
			YES,
			YES);
		CHECK(loadTypes != NULL, "loadDocument extended encoding present");
		if (loadTypes != NULL) {
			NSMethodSignature *sig = [NSMethodSignature signatureWithObjCTypes:loadTypes];
			CHECK(sig != nil, "loadDocument signature created");
			CHECK([sig _classForObjectAtArgumentIndex:-1] == [NSProgress class], "return class at -1 is NSProgress");
			CHECK([sig _classForObjectAtArgumentIndex:2] == [NSString class], "NSString<NSCopying> resolves to NSString");
			CHECK([sig _signatureForBlockAtArgumentIndex:2] == nil, "NSString<NSCopying> is not mistaken for a block");
			CHECK([sig _classForObjectAtArgumentIndex:3] == nil, "id<NSCopying> has no concrete class");
			CHECK([sig _signatureForBlockAtArgumentIndex:3] == nil, "id<NSCopying> is not mistaken for a block");
			CHECK([sig _classForObjectAtArgumentIndex:4] == nil, "block arg 4 has no object class");

			NSMethodSignature *blockSig = [sig _signatureForBlockAtArgumentIndex:4];
			CHECK(blockSig != nil, "loadDocument reply block signature created");
			if (blockSig != nil) {
				CHECK(blockSig.numberOfArguments == 2, "loadDocument reply block has 2 args");
				CHECK([blockSig _classForObjectAtArgumentIndex:1] == [NSObject class], "reply arg NSObject<NSSecureCoding> resolves to NSObject");
			}
		}

		/* 3. Synthetic edge cases: qualifiers, pointers, structs, untyped block, nested block, interning, OOB */
		NSMethodSignature *edge = [NSMethodSignature signatureWithObjCTypes:
			"v@:r@\"NSString\"^@\"NSString\"{Pair=\"first\"@\"NSString\"\"second\"i}@?r@?<v@?@\"NSString\">@?<v@?@?<v@?@\"NSNumber\">>@\"NoSuchDarlingClass12345\""];
		CHECK(edge != nil, "edge signature created");
		if (edge != nil) {
			CHECK([edge _classForObjectAtArgumentIndex:-1] == nil, "void return has nil class");
			CHECK([edge _signatureForBlockAtArgumentIndex:-1] == nil, "void return has nil block sig");
			CHECK([edge _classForObjectAtArgumentIndex:2] == [NSString class], "const-qualified NSString resolves");
			CHECK([edge _classForObjectAtArgumentIndex:3] == nil, "pointer ^@\"NSString\" returns nil class");
			CHECK([edge _classForObjectAtArgumentIndex:4] == nil, "struct with quoted fields returns nil class");
			CHECK([edge _signatureForBlockAtArgumentIndex:5] == nil, "untyped @? returns nil block sig");

			NSMethodSignature *qBlock = [edge _signatureForBlockAtArgumentIndex:6];
			NSMethodSignature *direct = [NSMethodSignature signatureWithObjCTypes:"v@?@\"NSString\""];
			CHECK(qBlock != nil, "const-qualified block signature resolves");
			CHECK(qBlock == direct, "block signature omits trailing '>' and matches interned signature");

			NSMethodSignature *outerBlock = [edge _signatureForBlockAtArgumentIndex:7];
			CHECK(outerBlock != nil, "nested outer block resolves");
			if (outerBlock != nil) {
				NSMethodSignature *innerBlock = [outerBlock _signatureForBlockAtArgumentIndex:1];
				CHECK(innerBlock != nil, "nested inner block resolves");
				if (innerBlock != nil) {
					CHECK([innerBlock _classForObjectAtArgumentIndex:1] == [NSNumber class], "nested inner block arg is NSNumber");
				}
			}

			CHECK([edge _classForObjectAtArgumentIndex:8] == nil, "unknown class name returns nil");

			/* Out-of-bounds indices must return nil safely */
			CHECK([edge _signatureForBlockAtArgumentIndex:-2] == nil, "OOB -2 block returns nil");
			CHECK([edge _classForObjectAtArgumentIndex:-2] == nil, "OOB -2 class returns nil");
			CHECK([edge _signatureForBlockAtArgumentIndex:(NSInteger)edge.numberOfArguments] == nil, "OOB count block returns nil");
			CHECK([edge _classForObjectAtArgumentIndex:(NSInteger)edge.numberOfArguments] == nil, "OOB count class returns nil");
			CHECK([edge _signatureForBlockAtArgumentIndex:NSIntegerMax] == nil, "OOB NSIntegerMax block returns nil");
			CHECK([edge _classForObjectAtArgumentIndex:NSIntegerMax] == nil, "OOB NSIntegerMax class returns nil");
			CHECK([edge _signatureForBlockAtArgumentIndex:NSIntegerMin] == nil, "OOB NSIntegerMin block returns nil");
			CHECK([edge _classForObjectAtArgumentIndex:NSIntegerMin] == nil, "OOB NSIntegerMin class returns nil");
		}

		/* 4. Block return value at index -1 */
		NSMethodSignature *retBlockSig = [NSMethodSignature signatureWithObjCTypes:"@?<v@?@\"NSString\">@:"];
		CHECK(retBlockSig != nil, "block-returning signature created");
		if (retBlockSig != nil) {
			NSMethodSignature *rb = [retBlockSig _signatureForBlockAtArgumentIndex:-1];
			CHECK(rb != nil, "return block at -1 resolves");
			if (rb != nil) {
				CHECK([rb _classForObjectAtArgumentIndex:1] == [NSString class], "return block arg 1 is NSString");
			}
		}

		/* 5. Unbalanced '>' inside quoted annotation, unclosed quote, empty annotations, heap-allocated (>256) buffers */
		NSMethodSignature *quotedGt = [NSMethodSignature signatureWithObjCTypes:"v@:@?<v@?@\"A>B\"@\"NSString\">@?<>@\"\""];
		CHECK(quotedGt != nil, "quoted '>' inside block encoding parses");
		if (quotedGt != nil) {
			NSMethodSignature *qgtBlock = [quotedGt _signatureForBlockAtArgumentIndex:2];
			CHECK(qgtBlock != nil, "block with quoted '>' resolves");
			if (qgtBlock != nil) {
				CHECK(qgtBlock.numberOfArguments == 3, "block with quoted '>' keeps trailing NSString arg");
				CHECK([qgtBlock _classForObjectAtArgumentIndex:1] == nil, "unknown A>B class returns nil");
				CHECK([qgtBlock _classForObjectAtArgumentIndex:2] == [NSString class], "arg after quoted '>' is NSString");
			}
			CHECK([quotedGt _signatureForBlockAtArgumentIndex:3] == nil, "empty @?<> returns nil");
			CHECK([quotedGt _classForObjectAtArgumentIndex:4] == nil, "empty @\"\" returns nil");
		}

		BOOL unclosedRaised = NO;
		@try {
			(void)[NSMethodSignature signatureWithObjCTypes:"v@:@?<v@?@\"NSString>"];
		} @catch (NSException *ex) {
			unclosedRaised = [ex.name isEqualToString:NSInvalidArgumentException];
		}
		CHECK(unclosedRaised, "unclosed quote inside block annotation raises NSInvalidArgumentException");

		/* Heap buffer path (>= 256 bytes) for both block signature and class name */
		char longBlockTypes[512];
		size_t pos = (size_t)snprintf(longBlockTypes, sizeof(longBlockTypes), "v@:@?<v@?");
		for (int k = 0; k < 25; k++) {
			pos += (size_t)snprintf(longBlockTypes + pos, sizeof(longBlockTypes) - pos, "@\"NSString\"");
		}
		snprintf(longBlockTypes + pos, sizeof(longBlockTypes) - pos, ">");
		NSMethodSignature *longBlockSig = [NSMethodSignature signatureWithObjCTypes:longBlockTypes];
		CHECK(longBlockSig != nil, "long (>256) block outer signature created");
		if (longBlockSig != nil) {
			NSMethodSignature *innerLong = [longBlockSig _signatureForBlockAtArgumentIndex:2];
			CHECK(innerLong != nil, "long (>256) inner block signature resolves via heap path");
			if (innerLong != nil) {
				CHECK(innerLong.numberOfArguments == 26, "long inner block has 26 args");
				CHECK([innerLong _classForObjectAtArgumentIndex:25] == [NSString class], "25th arg of long block is NSString");
			}
		}

		char longClassTypes[320];
		memset(longClassTypes, 'A', sizeof(longClassTypes));
		memcpy(longClassTypes, "v@:@\"", 5);
		longClassTypes[5 + 270] = '"';
		longClassTypes[5 + 271] = '\0';
		NSMethodSignature *longClassSig = [NSMethodSignature signatureWithObjCTypes:longClassTypes];
		CHECK(longClassSig != nil, "long (>256) class name signature created");
		if (longClassSig != nil) {
			CHECK([longClassSig _classForObjectAtArgumentIndex:2] == nil, "long (>256) unknown class returns nil via heap path");
		}

		if (failures != 0) {
			fprintf(stderr, "FAIL methodsignature-block-and-class: %d\n", failures);
			return 1;
		}
		printf("PASS: methodsignature-block-and-class\n");
		return 0;
	}
}
