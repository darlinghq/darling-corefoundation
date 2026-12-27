# Main dispatch queue servicing by CFRunLoop

Build `cfrunloop_main_queue.c` against CoreFoundation and run it under Darling with a timeout. It checks that:

- a zero-timeout run loop that always has a due timer still services the main queue;
- a mode that is not a common mode does not service it;
- a block submitted from another thread wakes a run loop sleeping in a common mode;
- a nested run inside a main-queue block does not service the main queue, but serves due timers;
- a main queue whose blocks keep submitting the next one starves neither a due timer nor a signalled source, and is not starved by them, with a zero timeout, one source at a time and in one long run.

The same program passes on macOS 26.7.3.
