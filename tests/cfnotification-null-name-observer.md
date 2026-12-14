# Observers without a name

`cfnotification-null-name-observer.c` registers one observer without a name and one with a name for the same owner,
removes the named one and checks the nameless one keeps receiving. Before the change `CFNotificationCenterAddObserver(NULL
name)` or the removal crashed (a NULL name was copied or compared). Guest test; every line prints `PASS`.
