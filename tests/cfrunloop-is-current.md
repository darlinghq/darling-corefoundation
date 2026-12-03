# _CFRunLoopIsCurrent

Build cfrunloop-is-current.m against Foundation/CoreFoundation and run it under Darling. It checks that the calling thread's run loop is current, that NULL and another thread's run loop are not, and that re-arming a timer that belongs to another thread's run loop (CFRunLoopTimerSetNextFireDate) creates no run loop for the calling thread. The last check is the one the function exists for: CFRunLoopGetCurrent creates a run loop for a thread that has none.

Installed baseline: one failure (the timer case); candidate: zero failures.
