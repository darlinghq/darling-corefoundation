# Concurrent CFURLGetFSRef and CFURLCreateFromFSRef

`cfurl-fsref-concurrent.m` synchronizes 8 worker threads on a condition variable
so even-indexed workers start with `CFURLGetFSRef` and odd-indexed workers
start with `CFURLCreateFromFSRef` on a temporary file URL, asserting roundtrip
path suffixes and thread-safe one-time initialization of the CoreServices `FSRef`
function pointers. Build as an Objective-C executable linked against
`CoreFoundation`, `CoreServices`, and `Foundation`, and run with the candidate
`CoreFoundation` library. Success prints:

```
PASS: cfurl_fsref_concurrent
```
