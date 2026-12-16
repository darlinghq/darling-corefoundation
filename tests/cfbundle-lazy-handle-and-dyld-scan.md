# Lazy CFBundle dlfcn handle resolution and incremental dyld image scan

`cfbundle-lazy-handle-and-dyld-scan.c` verifies that:

1. `CFBundleGetAllBundles` and `CFBundleGetBundleWithIdentifier` discover loaded frameworks and report them as loaded (`CFBundleIsExecutableLoaded == true`) without eagerly calling `dlopen(..., RTLD_NOLOAD)`.
2. `CFBundleGetFunctionPointerForName`, `_CFBundleGetCFMFunctionPointerForName`, and `CFBundleGetDataPointerForName` lazily obtain the bundle handle on demand, return accurate addresses (including under 8-thread contention), and return `NULL` for missing symbols.
3. Creating and releasing unloaded temporary `CFBundleRef` objects does not break discovery.
4. When test framework paths (`BenchA.framework`, `BenchB.framework`, and optional `BenchExtra*.framework` images) are passed as arguments, `CFBundleGetAllBundles` incrementally discovers newly `dlopen`'d frameworks and invalidates cleanly across `dlclose` + `dlopen` swaps even when `_dyld_image_count()` does not increase.

Success prints:

```
PASS: lazy CFBundle dlfcn handle resolution and incremental dyld image scan
```
