/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling developers
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

#import <Foundation/NSObject.h>
#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSInvocation.h>
#import <Foundation/NSBlockInvocation.h>
#import <Block_private.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond, ...) do { \
	if (cond) { \
		printf("PASS "); \
	} else { \
		printf("FAIL "); \
		failures++; \
	} \
	printf(__VA_ARGS__); \
	printf("\n"); \
} while (0)

int main(void)
{
	{
		__block int got = 0;
		id fwd = __NSMakeSpecialForwardingCaptureBlock("v12@?0i8", ^(NSBlockInvocation *inv) {
			[inv getArgument:&got atIndex:1];
		});

		CHECK(fwd != nil, "forwarding block is created");
		CHECK(strcmp(_Block_signature(fwd), "v12@?0i8") == 0, "signature is preserved");

		// The compiler-built block the forwarding block borrows its descriptor from
		// carries an extended layout, so the forwarding block must say so too:
		// otherwise its layout is read as an old-style GC layout string.
		CHECK(_Block_layout(fwd) == NULL, "no GC layout string is reported (got %p)", (const void *)_Block_layout(fwd));
		CHECK(_Block_extended_layout(fwd) != NULL, "extended layout is reported (got %p)", (const void *)_Block_extended_layout(fwd));

		((void (^)(int))fwd)(37);
		CHECK(got == 37, "forwarded invocation receives its argument");
		Block_release(fwd);
	}

	printf("%s\n", failures ? "FAILED" : "PASS: nsblockinvocation-forwarding-layout");
	return failures != 0;
}
