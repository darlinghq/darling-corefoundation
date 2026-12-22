# Known issues

- CFArray.c:48 `1 << flsl(capacity)` overflows int for capacity >= 2^30 (existing; only with an ~8 GB array).
