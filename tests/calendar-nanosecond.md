# Nanosecond calendar differences

`calendar-nanosecond.m` checks `-[NSCalendar components:fromDate:toDate:options:]`
with `NSCalendarUnitNanosecond`: sub-millisecond and 30 day intervals, negative
intervals, and nanosecond combined with larger units. Build it as an Objective-C
executable linked to Foundation and run with the candidate CoreFoundation
library. Success prints:

```
PASS: calendar nanosecond differences
```

`calendar-nanosecond-host/run.sh` runs the same method on a Linux host, against
models of `NSDate`, `NSDateComponents` and the CF difference function.
