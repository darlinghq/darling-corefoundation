# Date format skeleton and units SPI

Build DateFormatSkeletonUnits.m against Foundation/CoreFoundation and run it under Darling.

`_CFDateFormatterCreateSkeletonFromTemplate(template, locale, UErrorCode *)` and `_CFCalendarGetUnitsFromDateFormat(pattern)` are private CoreFoundation functions that SwiftUI built from OpenSwiftUI imports (it uses them to find the smallest calendar unit of a date format). Both are looked up with `dlsym`, since neither has a public header. The test checks the units of date format patterns (field letters, quoted text, am/pm), the skeleton of a template (no literal text, a NULL error out-parameter and locale are accepted, an empty or NULL template gives NULL and an error), and that the two compose.

The expectations are GUESSes from the names, the callers' declarations and the public ICU documentation, not observed on a Mac.

Installed baseline: the first check fails and the program exits 1, because neither function is exported. Candidate: zero failures.
