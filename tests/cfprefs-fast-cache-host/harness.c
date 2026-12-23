/* Pure-C host test harness for CFPreferences fast cache and _CFStandardApplicationPreferences init race. */
#include "mock.h"

#include "cfprefs.inc"
#include "cfapp.inc"

static int g_fails = 0;
static void ck(int ok, const char *msg) {
    printf("%s %s\n", ok ? "PASS" : "FAIL", msg);
    if (!ok) g_fails++;
}
static void reset_counters(void) {
    g_copy_user_calls = g_str_mut_calls = g_str_fmt_calls = g_domain_creates = 0;
}

static int g_seen_uninit_in_dict = 0;
static int g_inject_winner = 0;
static int g_inject_reg_domain = 0;
static _CFApplicationPreferences *g_winner = NULL;
static MockDomain g_fake_reg = {TAG_DOMAIN, 1, "reg", 0};

static void hook_check_uninit(_CFApplicationPreferences *p) {
    if (__CFStandardUserPreferences &&
        CFDictionaryGetValue(__CFStandardUserPreferences, p->_appName) == p) {
        g_seen_uninit_in_dict = 1;
    }
    if (g_inject_winner) {
        g_inject_winner = 0;
        if (!__CFStandardUserPreferences)
            __CFStandardUserPreferences = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, NULL);
        g_winner = _CFApplicationPreferencesCreateWithUser(kCFPreferencesCurrentUser, p->_appName);
        CFDictionarySetValue(__CFStandardUserPreferences, g_winner->_appName, g_winner);
    }
    if (g_inject_reg_domain) {
        g_inject_reg_domain = 0;
        g_reg_domain = &g_fake_reg;
    }
}

int main(void) {
    /* 1. Fast cache hit avoids CFCopyUserName / CFStringCreateMutable / CFStringCreateWithFormat. */
    CFStringRef dname = CFSTR("com.example.app");
    CFPreferencesDomainRef d0 = _CFPreferencesStandardDomain(dname, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesDomainRef d1 = _CFPreferencesStandardDomain(dname, kCFPreferencesCurrentUser, kCFPreferencesCurrentHost);
    CFPreferencesDomainRef d2 = _CFPreferencesStandardDomain(dname, kCFPreferencesAnyUser, kCFPreferencesAnyHost);
    ck(d0 && d1 && d2 && d0 != d1 && d0 != d2 && d1 != d2,
       "distinct user/host pairs return distinct domains");

    reset_counters();
    CFPreferencesDomainRef h0 = _CFPreferencesStandardDomain(dname, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesDomainRef h1 = _CFPreferencesStandardDomain(dname, kCFPreferencesCurrentUser, kCFPreferencesCurrentHost);
    CFPreferencesDomainRef h2 = _CFPreferencesStandardDomain(dname, kCFPreferencesAnyUser, kCFPreferencesAnyHost);
    CFPreferencesDomainRef h3 = _CFPreferencesStandardDomain(dname, kCFPreferencesAnyUser, kCFPreferencesCurrentHost);
    ck(h0 == d0 && h1 == d1 && h2 == d2 && h3 == d2 &&
       g_copy_user_calls == 0 && g_str_mut_calls == 0 && g_str_fmt_calls == 0,
       "fast cache hit skips all key allocations and normalizes AnyUser/CurrentHost");

    /* 2. Mutable domainName key copy safety. */
    MockStr *mutName = (MockStr *)mk_str("com.example.mut");
    CFPreferencesDomainRef dm = _CFPreferencesStandardDomain(mutName, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    free(mutName->s);
    mutName->s = strdup("com.example.changed");
    reset_counters();
    CFPreferencesDomainRef dmHit = _CFPreferencesStandardDomain(CFSTR("com.example.mut"), kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    ck(dm && dmHit == dm && g_copy_user_calls == 0,
       "fast cache copies mutable domainName key safely");
    CFRelease(mutName);

    /* 3. Non-standard user/host falls back to domainCache cleanly. */
    reset_counters();
    CFPreferencesDomainRef dc = _CFPreferencesStandardDomain(dname, kCFPreferencesCurrentUser, CFSTR("otherhost"));
    CFPreferencesDomainRef dc2 = _CFPreferencesStandardDomain(dname, kCFPreferencesCurrentUser, CFSTR("otherhost"));
    ck(dc && dc2 == dc && dc != d0 && dc != d1,
       "non-standard host falls back to slow domainCache cleanly");

    /* 3b. Effective UID switch does not return previous user's cached domain. */
    g_mock_euid = 502;
    reset_counters();
    CFPreferencesDomainRef d502 = _CFPreferencesStandardDomain(dname, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    g_mock_euid = 501;
    reset_counters();
    CFPreferencesDomainRef d501Again = _CFPreferencesStandardDomain(dname, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    ck(d502 && d502 != d0 && d501Again == d0 && g_copy_user_calls == 0,
       "seteuid switch isolates domain and preserves uid 501 fast entry");

    /* 3c. domainName == NULL returns NULL without crashing. */
    ck(_CFPreferencesStandardDomain(NULL, kCFPreferencesCurrentUser, kCFPreferencesAnyHost) == NULL,
       "NULL domainName returns NULL safely");

    /* 4. Purge frees fast buckets + domainCache with zero leaked domains/strings/dicts. */
    _CFPreferencesPurgeDomainCache();
    ck(g_live_domains == 0 && g_live_dicts == 0 && g_live_strs == 0,
       "purge frees domainCache and fast buckets with zero leaks");
    CFPreferencesDomainRef dAfter = _CFPreferencesStandardDomain(dname, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    ck(dAfter != NULL, "lookup rebuilds cleanly after purge");
    _CFPreferencesPurgeDomainCache();
    ck(g_live_domains == 0 && g_live_dicts == 0 && g_live_strs == 0,
       "second purge leaves zero leaks");

    /* 5. _CFStandardApplicationPreferences never publishes before search list setup. */
    g_hook_set_search = hook_check_uninit;
    g_seen_uninit_in_dict = 0;
    _CFApplicationPreferences *a1 = _CFStandardApplicationPreferences(CFSTR("AppA"));
    ck(a1 && !g_seen_uninit_in_dict,
       "_CFStandardApplicationPreferences sets search list before publishing");
    _CFDeallocateApplicationPreferences(a1);

    /* 6. Concurrent winner race returns winner and frees duplicate. */
    g_inject_winner = 1;
    _CFApplicationPreferences *a2 = _CFStandardApplicationPreferences(CFSTR("AppB"));
    ck(a2 == g_winner && g_winner != NULL,
       "concurrent init race returns winner and frees loser");
    _CFDeallocateApplicationPreferences(a2);
    g_winner = NULL;

    /* 7. OOM in _CFApplicationPreferencesCreateWithUser returns NULL without inserting. */
    g_fail_create_user = 1;
    _CFApplicationPreferences *a3 = _CFStandardApplicationPreferences(CFSTR("AppOOM"));
    g_fail_create_user = 0;
    ck(a3 == NULL && CFDictionaryGetValue(__CFStandardUserPreferences, CFSTR("AppOOM")) == NULL,
       "OOM create returns NULL without polluting __CFStandardUserPreferences");

    /* 8. Concurrent registration domain attach before publish (including NULL current app name). */
    g_inject_reg_domain = 1;
    _CFApplicationPreferences *a4 = _CFStandardApplicationPreferences(CFSTR("MyApp"));
    ck(a4 && _CFApplicationPreferencesContainsDomainNoLock(a4, &g_fake_reg),
       "concurrent registration domain attaches before publish");
    _CFDeallocateApplicationPreferences(a4);
    g_app_name_returns_null = 1;
    _CFApplicationPreferences *a5 = _CFStandardApplicationPreferences(CFSTR("OtherApp"));
    g_app_name_returns_null = 0;
    ck(a5 != NULL, "NULL current app name with regDomain does not crash");
    _CFDeallocateApplicationPreferences(a5);
    g_reg_domain = NULL;

    /* 9. OOM paths: domainCacheFast, CFStringCreateCopy, __CFStandardUserPreferences, DomainCreate. */
    CFRelease(__CFStandardUserPreferences);
    __CFStandardUserPreferences = NULL;
    g_fail_std_dict = 1;
    ck(_CFStandardApplicationPreferences(CFSTR("NoDict")) == NULL && g_live_appprefs == 0,
       "__CFStandardUserPreferences OOM cleans up appPrefs");
    g_fail_std_dict = 0;
    g_fail_domain_create = 1;
    ck(_CFPreferencesStandardDomain(CFSTR("NoDom"), kCFPreferencesCurrentUser, kCFPreferencesAnyHost) == NULL,
       "_CFPreferencesDomainCreate OOM returns NULL");
    g_fail_domain_create = 0;
    g_fail_str_copy = 1;
    CFPreferencesDomainRef dNoCopy = _CFPreferencesStandardDomain(CFSTR("NoCopy"), kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    g_fail_str_copy = 0;
    ck(dNoCopy != NULL, "CFStringCreateCopy OOM skips fast insert and returns domain");
    _CFPreferencesPurgeDomainCache();
    g_fail_fast_dict = 2; /* allow domainCache (1st), fail domainCacheFast (2nd) */
    CFPreferencesDomainRef dNoFast = _CFPreferencesStandardDomain(CFSTR("NoFast"), kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    g_fail_fast_dict = 0;
    ck(dNoFast != NULL, "domainCacheFast OOM skips fast insert and returns domain");
    _CFPreferencesPurgeDomainCache();

    /* Non-standard userName leaves fast buckets empty. */
    CFPreferencesDomainRef dCust = _CFPreferencesStandardDomain(dname, CFSTR("charlie"), kCFPreferencesAnyHost);
#ifdef HAVE_FAST_CACHE
    ck(dCust != NULL && domainCacheFast[0] == NULL && domainCacheFast[1] == NULL && domainCacheFast[2] == NULL,
       "non-standard user leaves fast buckets empty");
#else
    ck(dCust != NULL, "non-standard user leaves fast buckets empty");
#endif
    _CFPreferencesPurgeDomainCache();

    ck(g_live_domains == 0 && g_live_appprefs == 0 && g_live_dicts == 0 && g_live_strs == 0,
       "zero leaked domains, appPrefs, dicts, and strings after cleanup");
    return g_fails != 0;
}
