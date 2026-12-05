// Copyright (C) 2026 Lubos Dolezel
//
// Interposes getpwuid and counts the calls; loaded with DYLD_INSERT_LIBRARIES by cfcopyusername-count.c.
#include <pwd.h>
#include <sys/types.h>
volatile int host2_getpwuid_calls;
static struct passwd *counting_getpwuid(uid_t uid) { host2_getpwuid_calls++; return getpwuid(uid); }
__attribute__((used)) static struct { const void *r; const void *o; } host2_interpose
    __attribute__((section("__DATA,__interpose"))) = { (const void *)(unsigned long)&counting_getpwuid, (const void *)(unsigned long)&getpwuid };
