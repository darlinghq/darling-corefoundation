# NSCache calls user code outside its lock

`nscache-delegate-outside-lock.m` checks the places where `NSCache` calls user code: the delegate's
`-cache:willEvictObject:` and `-discardContentIfPossible` for an object dearer than the whole cost limit, the
`-discardContentIfPossible` of discardable content that a new object replaces, and the `-isContentDiscarded` that
`-objectForKey:` asks of discardable content. The delegate and the content use the cache from those calls. The cache
called them with its lock held, so the first use of the cache from inside them never returned; the test arms a
10 second alarm around each case and prints FAIL when it fires. The too dear case starts from an empty cache, so the only
callbacks are those of the too dear object, not those of a trim of other entries. Build it as an Objective-C
executable linked to Foundation and run with the candidate CoreFoundation library. Success prints:

```
PASS: nscache_delegate_outside_lock
```
