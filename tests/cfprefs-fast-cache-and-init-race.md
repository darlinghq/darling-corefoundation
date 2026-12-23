# cfprefs-fast-cache-and-init-race

Guest test verifying:
- Distinct cached domains for `(kCFPreferencesCurrentUser, kCFPreferencesAnyHost)` and `(kCFPreferencesCurrentUser, kCFPreferencesCurrentHost)`.
- Concurrent first-access `CFPreferencesCopyAppValue` across 4 threads on a fresh suite.
- Clean rebuild after `CFPreferencesFlushCaches`.

Expected output: every line starts with `PASS` and exit status is 0.
