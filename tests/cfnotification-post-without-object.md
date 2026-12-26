# Notifications without an object

`cfnotification-post-without-object.c` registers observers for no object, for one object and for another one, with and without a
name, and posts to each without an object, with its object and with the other one. An observer of one object only gets the
notifications of that object. Before the change it also got those without an object.

Prints `PASS`. Passes on macOS 26.7.3.
