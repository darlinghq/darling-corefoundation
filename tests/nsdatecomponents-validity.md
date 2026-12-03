# NSDateComponents validity and new properties

Build nsdatecomponents-validity.m against Foundation/CoreFoundation (MRC) and run it under Darling. It checks isValidDateInCalendar: and isValidDate against calendar round trips (leap day, 31 April, month 13, hour 24), the nil calendar case, and storage, copying and archiving of dayOfYear and repeatedDay. Expected values are the documented behaviour in NSCalendar.h.
