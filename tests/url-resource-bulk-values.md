# Bulk URL resource values

Build `url-resource-bulk-values.c` against CoreFoundation. Pass the path to a fresh writable file under a temporary directory.

The test sets and reads back both values of the backup exclusion property using the same URL. It then reads the optional localized label and submits an empty dictionary. The original implementation reuses the cached values, which can retain the old exclusion value and crash when the cache contains an absent property.
