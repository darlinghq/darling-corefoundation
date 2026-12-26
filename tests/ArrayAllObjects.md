# NSArray allObjects

Build ArrayAllObjects.m against Foundation and CoreFoundation and run it under Darling (or on macOS).

`-allObjects` of an array is in no public header, but macOS answers it: an immutable array equal to the receiver, and for a mutable receiver a different object that is a snapshot of it. The test covers empty, literal, mutable and CFArray receivers and subclasses with only the primitive methods. The expected values are those of macOS 26.7.3.

Before the change no array responded to the selector; after it all checks pass.
