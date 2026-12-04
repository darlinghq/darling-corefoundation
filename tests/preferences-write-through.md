# Preferences set without a synchronize call survive an abrupt end of the process

Build `preferences-write-through.m` with Foundation and run it under Darling (no display needed; every run uses a domain of its own). It starts itself as children that set preferences (`CFPreferencesSetAppValue`, `CFPreferencesSetMultiple` with removals, `-[NSUserDefaults setObject:forKey:]`) and end with `_exit()` or with SIGKILL, never synchronizing, and checks the preferences file after each child (keys written earlier by another writer must stay) and the values a further process reads.

Before the change the values were only written by an explicit synchronize or by the exit handler, so a process ended by `_exit()` or a signal lost them. After it, every check passes. The same program passes on macOS (26.7.3 and 10.14.4, where the preferences daemon keeps the values and writes the file within seconds).
