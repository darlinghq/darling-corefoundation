# CFURLGetFSRef input and buffer guards

Build `tests/cfurl-get-fsref-guards.m` against Foundation, CoreFoundation, and CoreServices and run it under Darling (or on macOS). It creates and removes its own `mkdtemp` directory under `/tmp`.

Verifies that `CFURLGetFSRef` returns `false` without crashing for `NULL` `urlref`, `NULL` `fsref`, a non-file URL (`https://example.com/path`), an empty path, and a missing file path, and succeeds with a valid `FSRef` roundtrip for both ASCII and multi-byte UTF-8 filenames.
