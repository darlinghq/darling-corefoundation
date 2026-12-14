# Constants observed on macOS

`observed-ns-constants.m` looks up, by exported symbol, the eleven macOS 26 `NSCalendarIdentifier*` constants (public
`NSCalendar.h`), the `NSLocaleMeasurementSystem*` / `NSLocaleTemperatureUnit*` constants, `kCFNotificationAnyName`,
`kCFNotificationAnyObject`, `kCFPreferencesDidChangeObject` and `_kCFStreamPropertyHTTPTrailer`, checks that each comes from the
CoreFoundation image and holds the value read through `dlsym` on macOS 26.1 (Mac probe, libfix-foundation request 1). Build as an
Objective-C executable linked to Foundation and run in a guest with the candidate CoreFoundation. Success prints
`PASS: 21 constants, 0 failures`.

The calendar constants only name the calendars: `CFCalendarCreateWithIdentifier` still does not build them.
