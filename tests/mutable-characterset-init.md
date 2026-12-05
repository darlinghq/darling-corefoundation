# NSMutableCharacterSet init

Build mutable-characterset-init.m against Foundation (MRC) and run it under Darling. `[[NSMutableCharacterSet alloc] init]` (Swift's `NSMutableCharacterSet()`) must be an empty set that can be changed: it adds a BMP range and a supplementary-plane range, removes characters, copies it mutably and adds more, and checks membership after each step; `[[NSCharacterSet alloc] init]` stays an empty set.

Installed baseline: every add is lost (init returned an immutable set, so the mutators did nothing); candidate: zero failures.
