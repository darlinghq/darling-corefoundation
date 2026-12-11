# Constant string with another image's class object

Build cache-constant-string-class.m against Foundation and run it under Darling.

The test makes a second class named `__NSCFConstantString` with `objc_duplicateClass`, as a shared-cache library has one, and a constant string that uses it as `isa`. `CFGetTypeID`, `CFStringGetCString` and `CFStringGetLength` must treat it as the CF constant string it is, and the Class objects of both classes (whose metaclasses carry the same name) must not be taken for CF strings.

Before the change `_CFIsCFObject` compared the class object with CoreFoundation's own, classified the string as Objective-C, and CF and the duplicate class's methods called each other until the stack overflowed (signal 11); after it the class name identifies the constant string class and all checks pass.
