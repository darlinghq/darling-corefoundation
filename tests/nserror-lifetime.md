# NSError lifetime

Build nserror-lifetime.m against Foundation and run it under Darling (or on macOS, where it passes). It checks that an error frees its user info when it goes away, that what it hands out outlives it, and that a copy has the class of the original. It also checks that `[NSDictionary dictionary]` is a shared object that is never freed, because the Swift runtime uses it for errors without a user info (64-bit only).

Without the fix the user info is never freed and the copy of an NSError subclass is a plain NSError.
