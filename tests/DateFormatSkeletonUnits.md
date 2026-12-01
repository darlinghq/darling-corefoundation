# Date format skeleton and units SPI

Build DateFormatSkeletonUnits.m against Foundation/CoreFoundation and run it under Darling.

`_CFDateFormatterCreateSkeletonFromTemplate(template, locale, UErrorCode *)` and `_CFCalendarGetUnitsFromDateFormat(pattern)` are private CoreFoundation functions that SwiftUI built from OpenSwiftUI imports (it uses them to find the smallest calendar unit of a date format). Both are looked up with `dlsym`, since neither has a public header. The test checks the units of date format patterns (every field letter that counts, the letters that do not, quoted text), the skeleton of templates, that the error out-parameter is optional and written only on failure, that an empty template gives NULL and U_ILLEGAL_ARGUMENT_ERROR, and that the two compose.

The expected values are black-box observations of both functions on macOS 26.7.3 (the program passes unchanged on that system). The quirks they pin (the quarter letters give the month unit, quoted text is not literal, the time zone letters give the time zone unit, 'S', 'e', 'c' and 'j' give nothing) are marked QUIRK in CFCalendar.c.

Installed baseline: the first check fails and the program exits 1, because neither function is exported. Candidate: zero failures.
