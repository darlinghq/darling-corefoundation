# CFURLGetFSRef input and buffer guards

Build `tests/cfurl-get-fsref-guards.m` against Foundation, CoreFoundation, and CoreServices and run it under Darling (or on macOS). It creates and removes its own `mkdtemp` directory under `/tmp`.

Verifies that `CFURLGetFSRef` returns `false` without crashing for a non-file URL (`https://example.com/path`), an empty path, and a missing file path, and succeeds with a valid `FSRef` roundtrip for both ASCII and multi-byte UTF-8 filenames.

(NULL arguments are not tested: CFURLGetFSRef crashes on a NULL urlref or fsref on macOS 10.14.4 and 26.7.3; Darling answers false.)
