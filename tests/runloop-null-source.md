# NULL run loop sources are ignored

Build `runloop-null-source.c` against CoreFoundation and run it under Darling. It passes a NULL source to `CFRunLoopAddSource` (default and common modes), `CFRunLoopContainsSource` and `CFRunLoopRemoveSource`, then adds, finds and removes a real source to show that the normal path still works. The first add and the first remove each log one warning on stderr.

Before the change the first call dereferences the NULL source and the process crashes; after it, the test prints PASS. This differs from Apple's CoreFoundation, which crashes, on purpose: IOKit notification-port lookups can return a NULL source here because no iokitd publishes IOPMrootDomain.

Not run when this was written: `CFRunLoop.c` was checked with `clang -fsyntax-only` and the Darling build flags only.
