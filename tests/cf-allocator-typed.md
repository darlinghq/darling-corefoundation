# cf-allocator-typed

Guest test for `CFAllocatorAllocateTyped` and `CFAllocatorReallocateTyped` (`CFBase.c`).

Checks the default allocator (allocate, grow with the contents kept, zero size, NULL pointer, NULL allocator) and an
allocator made with callbacks (each callback is called, with the hint and never with the descriptor).
Before the change the program does not load, or aborts at the first call: the two functions are not exported.
