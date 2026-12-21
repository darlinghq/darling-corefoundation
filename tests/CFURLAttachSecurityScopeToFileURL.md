# _CFURLAttachSecurityScopeToFileURL

Build `CFURLAttachSecurityScopeToFileURL.c` against CoreFoundation and run it under Darling. It looks the SPI up with `dlsym`, attaches an extension to a file URL, replaces it, removes it with NULL, and passes a non-file URL and NULL (both log an error and return). Output ends with `ALL PASSED`.

Before the fix the symbol is not exported and the `dlsym` check fails.
