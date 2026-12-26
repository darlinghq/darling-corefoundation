# File reference URLs

`CFURLCreateFileReferenceURL` / `-[NSURL fileReferenceURL]` make a
`file:///.file/id=<volume>.<object>` URL that names a file system object, and
`CFURLCreateFilePathURL` and the path accessors resolve it with `fsgetpath`.

Build and run in the guest (x86_64 or i386):

    clang -framework Foundation -framework CoreFoundation nsurl-file-reference.m -o nsurl-file-reference
    ./nsurl-file-reference

It prints `PASS (0 failures)`. It also passes on Mac OS X 10.14.4 and macOS 26.7.3.

Without the implementation `CFURLCreateFileReferenceURL` returns NULL and the program crashes.

Darling resolves a reference only in a process that has seen the object (see
`fsgetpath` in darling-xnu), so the test does not pass references between
processes.
