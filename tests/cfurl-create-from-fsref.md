# CFURLCreateFromFSRef

Build `cfurl-create-from-fsref.m` against Foundation, CoreFoundation, and CoreServices and run it under Darling. It checks `CFURLCreateFromFSRef` on a directory (`CFURLHasDirectoryPath` is true), a regular file (`CFURLHasDirectoryPath` is false), valid symlinks to a file and to a directory (via `FSPathMakeRefWithOptions` with `kFSPathMakeRefDoNotFollowLeafSymlink`), a dangling symlink (Darling-specific: Darling's `FSPathMakeRefWithOptions` creates an `FSRef` for dangling symlinks), a `NULL` `FSRef`, and a deleted `FSRef`.

Expected on the installed baseline: deterministic failure on `subdir` (`CFURLHasDirectoryPath` is false because `stat(path, &st)` is inverted), and non-deterministic undefined behavior on a dangling symlink from reading uninitialized `st.st_mode` when `stat()` fails; candidate: zero failures.
