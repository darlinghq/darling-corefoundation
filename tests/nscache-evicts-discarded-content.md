# NSCache evicts discarded content, and only that

`nscache-evicts-discarded-content.m` stores discardable-content objects in an `NSCache` and checks what a later
`-setObject:forKey:` does to them. With `evictsObjectsWithDiscardedContent` set (the default) the cache evicts the
objects whose content has been discarded, as the reference describes the property; it does not discard the content of
the other objects, and it keeps the objects whose content is still in use. With the property off, an object whose
content was discarded stays. Over its count limit the cache evicts exactly one entry and discards the content of
that entry only. Build it as an Objective-C executable linked to Foundation and run with the candidate
CoreFoundation library. Success prints:

```
PASS: nscache_evicts_discarded_content
```
