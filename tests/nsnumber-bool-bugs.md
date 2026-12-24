# nsnumber-bool-bugs

Build `nsnumber-bool-bugs.m` against Foundation and CoreFoundation and run it under Darling (or macOS) to verify:

- `__NSCFNumber -boolValue` on fractional floats, `-0.0`, `1e30`, `±Inf`, `NaN`, and 128-bit integers with `high != 0, low == 0`.
- `isEqual:` / `isEqualToNumber:nil`, and `compare:nil` / `_reverseCompare:nil` throwing `NSInvalidArgumentException`.
- `__NSCFBoolean` comparisons against `NaN` and 128-bit/negative integers, plus `unsignedLongLongValue`, `_getValue:forType:` buffer sizing, and `integerValue`/`unsignedIntegerValue` return type encodings.
- `CFNumberCompare` ordering for `NaN` and negative fractional doubles (`-0.1`, `-0.5`, `-1.0`, `-1.5`) vs integers, and `NaN` passed to 128-bit `CFNumberGetValue`.

For host-side verification of `NSNumber.m` without Darling, run `./tests/nsnumber-bool-host/run.sh`.
