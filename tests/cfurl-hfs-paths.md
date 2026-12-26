# HFS style file system paths

Build cfurl-hfs-paths.c against CoreFoundation and run it under Darling (or macOS). It converts between POSIX and
HFS style paths with `CFURLCopyFileSystemPath` and `CFURLCreateWithFileSystemPath`, taking the startup volume's
name from the HFS path of `/`.

It prints `PASS`. macOS 10.14.4 differs in one case, `::a`, where it drops the leading parent step; Darling follows
the HFS path rule.
