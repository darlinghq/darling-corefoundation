# NSTimer bug fixes and guards

Guest test: `tests/nstimer-bugs-and-guards.m`
Host test: `tests/nstimer-host/run.sh`

Covers:
- `CFRunLoopAddTimer` returning early on `NULL` `rl` or `rlt` (preventing SIGSEGV when `scheduledTimerWithTimeInterval:...block:NULL` passes `nil`).
- `_CFRunLoopTimerCopyContextInfo` atomically validating and retaining `context.info` under `rlt->_lock`, closing the cross-thread TOCTOU UAF in `-[__NSCFTimer fire]` and `-[__NSCFTimer userInfo]` (host).
- `_NSPlaceholderTimer` inheriting from `NSTimer` (not `__NSCFTimer`) with `SINGLETON_RR()`, `_isDeallocating`, `_tryRetain`, `isEqual:`, and `hash`, so placeholder messages never invoke `CFRelease`, recurse through `CFEqual`/`CFHash`, or read past the placeholder object (host + guest).
- Shared `__NSCreateTimer` helper clamping non-positive and `NaN` repeating intervals (`!(ti > 0.0)`) to `0.0001` so `CFRunLoopTimerCreate` does not halt on `NaN` (host + guest).
- `_NSTimerInfo` guarding `NULL` blocks and `Block_copy` failure in `initWithBlock:` and guarding `block != NULL` in `dealloc` (host).
- `__NSFireTimer` checking `info != NULL` and `CFRunLoopTimerIsValid`, retaining `timer` and `info`, and dropping redundant `info->target` retains (host).
- `__NSCFTimer -fire` using `_CFRunLoopTimerCopyContextInfo`, retaining `self`, supporting direct firing of block timers, guarding `target != nil && selector != NULL`, and auto-invalidating valid non-repeating timers (host + guest).
- `__NSCFTimer -userInfo` returning `nil` after invalidation (host + guest) and `-isEqual:` short-circuiting `other == self` (host).
