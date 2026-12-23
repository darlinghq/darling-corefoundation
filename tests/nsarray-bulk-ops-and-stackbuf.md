# nsarray-bulk-ops-and-stackbuf

Guest test covering:
- `initWithArray:range:copyItems:YES` slicing, `NSRangeException` on out-of-bounds ranges, and zero leaked copies.
- `removeObject:inRange:` and `removeObjectIdenticalTo:inRange:` removing all matching occurrences in range without OOB.
- `removeObjectsInArray:` removing multiple matching values cleanly.
- `setArray:self` and `addObjectsFromArray:self` on `__NSCFArray`.
- `indexOfObjectWithOptions:NSEnumerationConcurrent` and `indexesOfObjectsWithOptions:NSEnumerationConcurrent` running once without falling through to the serial loop.

Expected output: every line starts with `PASS` and exit status is 0.
