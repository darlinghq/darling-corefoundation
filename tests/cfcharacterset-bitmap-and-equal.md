# CFCharacterSet annex-plane bounds and equality fixes

Guest test: `tests/cfcharacterset-bitmap-and-equal.c`
Host test: `tests/cfcharacterset-host/run.sh`

Covers:
- Rejecting annex plane IDs outside `1..MAX_ANNEX_PLANE` in `CFCharacterSetCreateWithBitmapRepresentation`, `__CFCSetPutCharacterSetToAnnexPlane`, `__CFCSetGetAnnexPlaneCharacterSet`, and `__CFCSetGetAnnexPlaneCharacterSetNoAlloc`, guarding `plane < 0` in `__CFCSetAllocateAnnexForPlane`, and switching annex bit macros to `1U << plane` (host + guest).
- Releasing the previous plane bitmap or compact bitmap when a bitmap representation repeats a plane index (host compact/dense transitions + guest replacement check).
- Fixing `__CFCreateCompactBitmap` OOM `NULL` dereference (host extracts and tests the real function with poisoned `malloc`), plus `CFAllocatorAllocate`/`Reallocate` and `CFCharacterSetCreateMutable`/`CreateMutableCopy` OOM guards across annex allocation, bitmap creation, and `CFCharacterSetCreateInvertedSet` (host).
- Adding OOM guards inside `__CFCharacterSetCreateCopy` and `CFCharacterSetIntersect`'s annex copy loop (source-level fix; not extracted in host test).
- Fixing `__CFCharacterSetEqual` for `__kCFCharSetClassRange` (`len1 == len2` and `{0, 0}` empty equality instead of `&&`) and `__kCFCharSetClassString` (`buf1 == buf1End && buf2 == buf2End` tail check) (host + guest; `{0, 0}` range host-only).
