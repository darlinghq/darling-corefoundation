# The current user's name is not looked up on every call

Build `cfcopyusername-kept.c` against CoreFoundation and run it under Darling. It checks that `CFCopyUserName` returns the effective user's name, then times reads of a preference no domain holds for the current user and for any user.

A read for the current user builds the domain's cache key from the user's name. Before the fix every `CFCopyUserName` call read the password database, so under Darling such a read took about 32 microseconds, 12 to 17 times as long as one for any user. After it, the name found for the user is kept, and the read takes 1.4 to 1.8 times as long.
