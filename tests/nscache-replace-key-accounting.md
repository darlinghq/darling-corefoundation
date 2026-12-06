# NSCache accounting when a key is replaced

`nscache-replace-key-accounting.m` fills an `NSCache` to its count limit and to its total cost limit, then stores
new objects under keys the cache already holds. Nothing may be evicted for them, since the number of objects
and the total cost do not grow by more than the cost difference. It then stores a fourth object that does not fit
while a delegate adds a free object from inside `-cache:willEvictObject:`; that second set must not evict anything
more. Build it as an Objective-C executable linked to Foundation and run with the candidate CoreFoundation
library. Success prints:

```
PASS: nscache_replace_key_accounting
```
