# URL resource property cache isolation from `_resourceInfo`

Verifies that Darling's `CFURLCopyResourcePropertyForKey`, `CFURLCopyResourcePropertiesForKeys`, and `CFURLSetResourcePropertyForKey` keep their per-URL dictionary cache separate from `url->_resourceInfo` (`__CFURLResourceInfoPtr` / `__CFURLSetResourceInfoPtr`), which belongs to `CoreServicesInternal`.

## Checks
1. Calling `CFURLCopyResourcePropertyForKey` / `CFURLCopyResourcePropertiesForKeys` on a fresh `CFURLRef` leaves `__CFURLResourceInfoPtr(url)` as `NULL`.
2. Installing a non-dictionary sentinel CF object (`CFDataRef`) via `__CFURLSetResourceInfoPtr` retains it by 1 and preserves it across subsequent `CFURLCopyResourcePropertyForKey`, `CFURLCopyResourcePropertiesForKeys`, and `CFURLSetResourcePropertyForKey` calls.
3. Releasing the `CFURLRef` releases the sentinel back to its prior retain count.
4. Both orderings are tested (property reads before sentinel install, and sentinel install before property reads), plus `__CFURLResourceInfoPtr(NULL) == NULL`.
