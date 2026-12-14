# Observers without a name

`cfnotification-null-name-observer.c` registers one observer without a name and one with a name for the same owner,
removes the named one and checks the nameless one keeps receiving. Before the change `CFNotificationCenterAddObserver(NULL
name)` or the removal crashed (a NULL name was copied or compared). Guest test; every line prints `PASS`.

It also checks that `kCFNotificationAnyName` and `kCFNotificationAnyObject` act as wildcards in add, post and remove. That is a
decision pending Mac probe X21, not an observed fact.
