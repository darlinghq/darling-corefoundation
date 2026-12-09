# NSCache evictsObjectsWhenApplicationEntersBackground

`nscache-evicts-background.m` verifies that `NSCache` implements
`-evictsObjectsWhenApplicationEntersBackground` and
`-setEvictsObjectsWhenApplicationEntersBackground:`, defaults to `NO` (as on macOS 10.14.4 and 26.7.3), evicts
cached entries on `UIApplicationDidEnterBackgroundNotification` (via both
`CFNotificationCenterGetLocalCenter()` and `[NSNotificationCenter defaultCenter]`)
when set to `YES`, retains cached entries when `NO`, resumes eviction after toggling
`NO -> YES`, safely handles re-entrant deallocation of another cache during
notification delivery, and unregisters its observers on `-dealloc`.
Build as an Objective-C executable linked against `Foundation` and run with the
candidate `CoreFoundation` library. Success prints:

```
PASS: nscache_evicts_background
```
