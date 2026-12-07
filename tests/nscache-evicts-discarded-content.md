# NSCache evicts discarded content, and only that

`nscache-evicts-discarded-content.m` stores discardable-content objects in an `NSCache` and checks what a later
`-setObject:forKey:` does to them. With `evictsObjectsWithDiscardedContent` set (the default) the cache evicts the
objects whose content has been discarded, as the reference describes the property, when they are looked up; a store
under the limits evicts nothing and does not discard the content of the other objects (Mac OS X 10.14.4 and
macOS 26.7.3 behave this way). With the property off, an object whose content was discarded stays. Over its count limit the cache evicts exactly one entry and discards the content of
that entry only. Build it as an Objective-C executable linked to Foundation and run with the candidate
CoreFoundation library. Success prints:

```
PASS: nscache_evicts_discarded_content
```
