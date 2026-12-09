# CFURLCreateFromFSRef

Build `cfurl-create-from-fsref.m` against Foundation, CoreFoundation, and CoreServices and run it under Darling. It checks `CFURLCreateFromFSRef` on a directory (`CFURLHasDirectoryPath` is true), a regular file (`CFURLHasDirectoryPath` is false), valid symlinks to a file and to a directory (via `FSPathMakeRefWithOptions` with `kFSPathMakeRefDoNotFollowLeafSymlink`), a dangling symlink, and a deleted `FSRef`. (A `NULL` `FSRef` is not tested: the call crashes on macOS 10.14.4 and 26.7.3; Darling answers NULL.)

Expected on the installed baseline: deterministic failure on `subdir` (`CFURLHasDirectoryPath` is false because `stat(path, &st)` is inverted), and non-deterministic undefined behavior on a dangling symlink from reading uninitialized `st.st_mode` when `stat()` fails; candidate: zero failures.
