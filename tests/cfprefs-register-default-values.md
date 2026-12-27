# _CFXPreferencesRegisterDefaultValues (quirk)

`cfprefs-register-default-values.c` registers a dictionary of defaults with `_CFXPreferencesRegisterDefaultValues` and reads it back through `CFPreferencesCopyAppValue`. A registered key without a value anywhere else returns its default, a value set for the application, or in the global domain, or in a domain added to the search list afterwards wins over it (and removing the set value brings the default back), registering again adds keys and replaces the value of a key registered before, and a key that was not registered has no value. The global-domain check sets a key in the user's global preferences (and removes it again), which can rewrite that file in the prefix. Build it against CoreFoundation and run it under Darling. It prints `PASS` or `FAIL` per check and `OK` at the end.

The first registration is made before any other preferences call, so the preferences object of the application is created after it and has to pick the defaults up; the application is also read under the name its preferences go by (its bundle identifier, or the process name) and another application sees them too, as on macOS 26.7.3.

There is no documentation or open-source declaration of the function. A system graphics framework calls it with a one-entry immutable dictionary (`METAL_DEVICE_WRAPPER_TYPE = 0`). On macOS 26.7.3 its values were found for every application name and lost to every other value.

Before the change the symbol does not exist in this CoreFoundation, so a program that links to it does not load.
