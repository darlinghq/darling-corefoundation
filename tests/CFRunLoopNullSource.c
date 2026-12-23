// Darling's run loop source functions ignore a NULL source, as a program has one after IORegisterForSystemPower()
// failed. This is about Darling only: macOS doesn't promise it.
//
// Build and run in a guest: clang CFRunLoopNullSource.c -framework CoreFoundation && ./a.out
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>

// not in the public headers
Boolean CFRunLoopSourceIsSignalled(CFRunLoopSourceRef source);

static int failures;

static void check(int ok, const char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	failures += !ok;
}

static void perform(void *info) { ++*(int *)info; }

int main(void)
{
	int performed = 0;
	CFRunLoopSourceContext context = {.info = &performed, .perform = perform};
	CFRunLoopRef loop = CFRunLoopGetCurrent();

	setvbuf(stdout, NULL, _IONBF, 0);
	CFRunLoopAddSource(loop, NULL, kCFRunLoopDefaultMode);
	check(!CFRunLoopSourceIsValid(NULL), "a NULL source is not valid");
	check(!CFRunLoopSourceIsSignalled(NULL), "a NULL source is not signalled");
	CFRunLoopSourceSignal(NULL);
	CFRunLoopSourceInvalidate(NULL);
	check(1, "signal and invalidate ignore a NULL source");

	CFRunLoopSourceRef source = CFRunLoopSourceCreate(NULL, 0, &context);
	CFRunLoopAddSource(loop, source, kCFRunLoopDefaultMode);
	CFRunLoopSourceSignal(source);
	check(CFRunLoopSourceIsValid(source) && CFRunLoopSourceIsSignalled(source), "a real source is valid and signalled");
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1, true);
	check(performed == 1, "a real source is performed");
	CFRunLoopSourceInvalidate(source);
	check(!CFRunLoopSourceIsValid(source), "an invalidated source is not valid");
	CFRelease(source);
	return failures != 0;
}
