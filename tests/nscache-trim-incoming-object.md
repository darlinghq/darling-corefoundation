# NSCache trim with an expensive incoming object

`nscache-trim-incoming-object.m` adds three cheap objects to an `NSCache` with a total cost limit of 100,
then one object of cost 1000, then checks that the expensive object is not kept and the cache still works.
The trim code counts the incoming object but the key and value arrays it fills hold only the stored
entries; it read the extra slot. The test re-runs itself in a child with `MallocScribble=1`, so
that slot holds `0xaa` bytes and reading it crashes. Build it as an Objective-C executable linked to
Foundation and run with the candidate CoreFoundation library. Success prints:

```
PASS: nscache_trim_incoming_object
```
