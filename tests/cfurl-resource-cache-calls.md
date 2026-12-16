# CFURL resource-cache calls, CFFileSecurityGetTypeID, CFStringTokenizerGetCurrentSubTokens

`cfurl-resource-cache-calls.m` exercises `CFURLClearResourcePropertyCache`, `CFURLClearResourcePropertyCacheForKey`,
`CFURLSetTemporaryResourcePropertyForKey`, `CFURLStartAccessingSecurityScopedResource`,
`CFURLStopAccessingSecurityScopedResource`, the `_CFURLCopyResourcePropertyForKeyFromCache`,
`_CFURLCopyResourcePropertiesForKeysFromCache`, `_CFURLCacheResourcePropertyForKey` and
`_CFURLCacheResourcePropertiesForKeys` SPI (semantics from the comments in `CFURLPriv.h`) `CFFileSecurityGetTypeID` and `CFStringTokenizerGetCurrentSubTokens` (zero ranges for a plain word: the compound-word
databases are not available).

Build as an Objective-C executable linked to Foundation and CoreFoundation and run in a guest with the candidate
CoreFoundation. Every line prints `PASS`; the exit status is 0. Before the change the calls are missing exports (the
census of Xcode 26.3 under Darling lists all of them as names that no Darling image defines, so the cached
CoreFoundation's own copies ran on Darling's URL objects).

`_CFURLCacheResourcePropertyForKey(s)` return `YES` when the value could be read, `_CFURLCopyResource...FromCache` never
reads the file system. The security-scope calls always succeed: there is no sandbox, as in
`-[NSURL startAccessingSecurityScopedResource]`.
