# Preferred languages without AppleLanguages

`preferred-languages-fallback.c` removes the application's `AppleLanguages` and, if no domain still defines it, asserts
`CFLocaleCopyPreferredLanguages()` returns at least one non-empty string (a present but non-array `AppleLanguages` gets the same fallback). If a domain still defines it the run prints `SKIPPED` and exits non-zero, so run it with `CFFIXED_USER_HOME` pointing at an empty directory. It then sets `(fr-FR, en)` and asserts that
list comes back unchanged, and sets an empty array and asserts the result stays empty (macOS 26.1 does the same for an
empty array in the argument domain). Build it as a Darwin executable linked against CoreFoundation and run it inside
Darling. Success prints `PASSED`.

Before the change an absent `AppleLanguages` gave an empty array, so `[NSLocale preferredLanguages][0]` threw
NSRangeException (seen in GoPro Player through the AppCenter SDK). macOS always has a system-provided `AppleLanguages`;
Darling's stand-in is the current locale's language, or `en` for the root locale, in
`__CFLocaleCopyFallbackPreferredLanguage`. Darling does not read the `-AppleLanguages` argument into the preferences
(only bundle localization uses it), so the test sets the preference instead.
