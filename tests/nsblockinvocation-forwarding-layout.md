# NSBlockInvocation forwarding block layout

Build `nsblockinvocation-forwarding-layout.m` against Foundation/CoreFoundation and run it under Darling.

`__NSMakeSpecialForwardingCaptureBlock` borrows the copy and dispose helpers and the layout pointer from a compiler-built block. That block carries `BLOCK_HAS_EXTENDED_LAYOUT`, so its layout field holds a compact extended-layout value, not a pointer to a string. The forwarding block must carry the same flag. Without it, `_Block_layout` returns that compact value as if it were an old-style GC layout string and `_Block_extended_layout` returns NULL.

Checks: the forwarding block keeps its signature, reports no GC layout (`_Block_layout` is NULL) and an extended layout (`_Block_extended_layout` is not NULL), and still forwards an invocation with its argument.

Installed baseline: `FAIL no GC layout string is reported` and `FAIL extended layout is reported`. Candidate: all checks pass.
