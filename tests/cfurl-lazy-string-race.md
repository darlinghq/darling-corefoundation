# CFURL lazy sanitized string is published thread-safely

`cfurl-lazy-string-race.c` creates URLs that need percent-escaping, then has 16 threads race the first
`CFURLGetString`, `CFURLCopyHostName` and `CFURLGetByteRangeForComponent` on the same URL, for 300 rounds of
fresh URLs. Each racing `CFURLGetString` must equal the string a private twin URL computed single-threaded, and
`malloc_zone_check` must pass after every round. Before the fix the racing threads each ran the unsynchronized
publication of `_extra`, `_sanitizedString` and the flags, so one thread freed the string another had stored.
Build it as a C executable linked to `CoreFoundation` and run it with the candidate `CoreFoundation` library, with
`MallocScribble=1 MallocGuardEdges=1 MallocErrorAbort=1 MallocCorruptionAbort=1` set so that the corruption aborts
the process. Success prints:

```
PASS: cfurl_lazy_string_race
```

Observed in a Darling guest with the malloc variables above, 20 runs each: the CoreFoundation before the fix failed 20 of 20
(SIGSEGV, and SIGABRT from malloc error abort on a Debug build of the same base); with the fix it passed 20 of 20.
