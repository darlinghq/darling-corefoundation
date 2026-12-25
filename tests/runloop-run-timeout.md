# Time limit of CFRunLoopRunInMode

Build `runloop-run-timeout.c` against CoreFoundation and run it under Darling; every line prints PASS and the program exits with 0. It checks that a run ends at its limit and not before (also a limit of 0.5 ms and one that is not a whole number of milliseconds), 100 short runs, a source signalled by another thread and a repeating run loop timer during a run with a limit, and a limit while SIGALRM arrives every 10 ms.

The ppc slice is built without libdispatch. It waits with the receive timeout of `mach_msg` there, so build the test for ppc as well as for i386 and x86_64.
