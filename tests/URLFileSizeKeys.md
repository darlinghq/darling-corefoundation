# NSURL size resource keys

Build URLFileSizeKeys.m against Foundation and run it under Darling (or on macOS). It creates and removes its own mkdtemp directory under /tmp.

NSURLFileSizeKey, NSURLTotalFileSizeKey, NSURLFileAllocatedSizeKey and NSURLTotalFileAllocatedSizeKey have values for a regular file; for a directory each key succeeds without a value (no entry in resourceValuesForKeys:); a missing file fails with NSFileReadNoSuchFileError. The behaviour is that of macOS 26.7.3 and 10.14.4.

Before the change the allocated and total sizes had no value for a file and the file size was answered for directories.
