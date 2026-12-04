#include <stdio.h>

// Diagnostics that must survive a release build, so this cannot be compiled out.
// stderr rather than stdout: it is unbuffered, so the message still reaches the terminal
// when the process is about to die by signal, and it is where macOS writes these.
#define RELEASE_LOG(fmt, ...) fprintf(stderr, fmt "\n", ##__VA_ARGS__)
#define DEBUG_LOG(fmt, ...)
#define DEBUG_BREAK() __builtin_trap()
#define UNLIKELY(x) __builtin_expect((x),0)


/* run-once code and autorelease pools for the sources of Foundation too (CFOnce.h) */
#include "CFOnce.h"

/* the number of nanoseconds in a second (libdispatch's time.h has it, which the ppc slice does not have) */
#ifndef NSEC_PER_SEC
#define NSEC_PER_SEC 1000000000ull
#endif
