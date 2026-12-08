# NSCache evictsObjectsWhenApplicationEntersBackground

`nscache-evicts-background.m` verifies that `NSCache` implements
`-evictsObjectsWhenApplicationEntersBackground` and
`-setEvictsObjectsWhenApplicationEntersBackground:`, defaults to `YES`, evicts
cached entries on `UIApplicationDidEnterBackgroundNotification` (via both
`CFNotificationCenterGetLocalCenter()` and `[NSNotificationCenter defaultCenter]`)
when `YES`, retains cached entries when `NO`, resumes eviction after toggling
`NO -> YES`, safely handles re-entrant deallocation of another cache during
notification delivery, and unregisters its observers on `-dealloc`.
Build as an Objective-C executable linked against `Foundation` and run with the
candidate `CoreFoundation` library. Success prints:

```
PASS: nscache_evicts_background
```
