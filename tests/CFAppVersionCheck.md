# _CFAppVersionCheck and _CFAppVersionLessThan

Build CFAppVersionCheck.c against CoreFoundation and run it under Darling. It copies itself into an application bundle (identifier org.darlinghq.test.appversion, CFBundleShortVersionString 2.5.3) in a mkdtemp directory under /tmp, runs the copy, and removes the directory.

Checks:
1. _CFAppVersionCheck is true for the application's own identifier whatever the third argument is, and false for another identifier, another application's and the empty one.
2. _CFAppVersionLessThan is true for the own identifier when the version is above the leading number of the short version string (2.5.3 is 2.5): 2.51, 3 and 100 give true, 2.5, 1 and 0 give false.
3. _CFAppVersionLessThan is false for any other identifier.

The behaviour is that a black-box probe saw on macOS 26.1. Before the change the functions do not exist, and the program fails to link.
