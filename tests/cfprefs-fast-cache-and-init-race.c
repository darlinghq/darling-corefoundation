/*
 * Guest test for CFPreferences fast domain cache and concurrent
 * _CFStandardApplicationPreferences initialization.
 */
#include <CoreFoundation/CoreFoundation.h>
#include <pthread.h>
#include <stdio.h>

static int fails = 0;
static void check(int ok, const char *name) {
    if (ok) printf("PASS %s\n", name);
    else { printf("FAIL %s\n", name); fails++; }
}

/* Exported by CoreFoundation, not in the public header. */
extern void CFPreferencesFlushCaches(void);

static CFStringRef g_suite = NULL;
static pthread_mutex_t g_gate_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_gate_cv = PTHREAD_COND_INITIALIZER;
static int g_gate_ready = 0;
static int g_worker_mismatches = 0;

static void *worker(void *arg) {
    (void)arg;
    pthread_mutex_lock(&g_gate_mu);
    if (++g_gate_ready == 4) pthread_cond_broadcast(&g_gate_cv);
    else while (g_gate_ready < 4) pthread_cond_wait(&g_gate_cv, &g_gate_mu);
    pthread_mutex_unlock(&g_gate_mu);
    for (int i = 0; i < 40; i++) {
        CFPropertyListRef v = CFPreferencesCopyAppValue(CFSTR("k"), g_suite);
        if (!v || !CFEqual(v, CFSTR("cur")))
            __sync_fetch_and_add(&g_worker_mismatches, 1);
        if (v) CFRelease(v);
    }
    return NULL;
}

int main(void) {
    g_suite = CFSTR("org.darlinghq.test.cfprefscache");
    CFPreferencesSetValue(CFSTR("k"), CFSTR("any"), g_suite, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSetValue(CFSTR("k"), CFSTR("cur"), g_suite, kCFPreferencesCurrentUser, kCFPreferencesCurrentHost);
    CFPreferencesSetValue(CFSTR("k"), CFSTR("global"), g_suite, kCFPreferencesAnyUser, kCFPreferencesAnyHost);

    CFTypeRef vAny = CFPreferencesCopyValue(CFSTR("k"), g_suite, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFTypeRef vCur = CFPreferencesCopyValue(CFSTR("k"), g_suite, kCFPreferencesCurrentUser, kCFPreferencesCurrentHost);
    CFTypeRef vGlob = CFPreferencesCopyValue(CFSTR("k"), g_suite, kCFPreferencesAnyUser, kCFPreferencesCurrentHost);
    check(vAny && CFEqual(vAny, CFSTR("any")), "CurrentUser/AnyHost returns distinct value");
    check(vCur && CFEqual(vCur, CFSTR("cur")), "CurrentUser/CurrentHost returns distinct value");
    check(vGlob && CFEqual(vGlob, CFSTR("global")), "AnyUser/CurrentHost normalizes to AnyHost");
    if (vAny) CFRelease(vAny);
    if (vCur) CFRelease(vCur);
    if (vGlob) CFRelease(vGlob);

    pthread_t ts[4];
    for (int i = 0; i < 4; i++) pthread_create(&ts[i], NULL, worker, NULL);
    for (int i = 0; i < 4; i++) pthread_join(ts[i], NULL);
    check(g_worker_mismatches == 0, "concurrent first-access CFPreferencesCopyAppValue returns expected value");

    CFPreferencesFlushCaches();
    CFTypeRef vAfter = CFPreferencesCopyValue(CFSTR("k"), g_suite, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    check(vAfter && CFEqual(vAfter, CFSTR("any")), "lookup succeeds after CFPreferencesFlushCaches");
    if (vAfter) CFRelease(vAfter);

    CFPreferencesSetValue(CFSTR("k"), NULL, g_suite, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSetValue(CFSTR("k"), NULL, g_suite, kCFPreferencesCurrentUser, kCFPreferencesCurrentHost);
    CFPreferencesSetValue(CFSTR("k"), NULL, g_suite, kCFPreferencesAnyUser, kCFPreferencesAnyHost);
    return fails != 0;
}
