# NSCalendar copy

Build CalendarCopy.m against Foundation/CoreFoundation (ARC or MRC) and run it under Darling. It configures a Gregorian calendar (de_DE locale, America/New_York time zone, first weekday 4, minimum days in first week 3, Gregorian start date 1752-01-01, all different from de_DE's defaults), copies it and checks that the copy keeps every setting, computes the same hour and is independent of the original.

Before the earlier `-copyWithZone:` fix: five failures (locale, time zone, first weekday, minimum days, hour). On master before this change the start date and `NSNotFound` checks should fail; candidate: zero failures.

It also checks that `-ordinalityOfUnit:inUnit:forDate:` returns `NSNotFound`, not `kCFNotFound`, for a unit pair without an ordinality (a year in a day, and a quarter in a year), that `-rangeOfUnit:inUnit:forDate:` returns `{NSNotFound, NSNotFound}` for a year in a day, and that the minimum and maximum ranges of quarter and nanosecond never hold `kCFNotFound` cast to unsigned. It copies a Buddhist and an ISO 8601 calendar and checks the identifier, Gregorian start date and year of each copy.
