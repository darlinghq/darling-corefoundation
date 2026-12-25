// CFLAGS: -framework CoreFoundation
// Regression test for out-of-bounds reads of the '*' width/precision argument; see string-format-incomplete-star.md.
// Each case runs in a forked child whose default allocator puts new large blocks directly after a PROT_NONE
// page, so reading values[-2] faults. A signal or a wrong result in the child is a FAIL.
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

// 25 literal chunks: makes sizeSpecs large enough that the value array is heap allocated, not on the stack.
#define P "%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%"
#define GUARD_MIN 256
#define MAX_BLOCKS 256

static struct { void *base; size_t map; void *ptr; size_t size; } blocks[MAX_BLOCKS];

static void *g_alloc(CFIndex size, CFOptionFlags hint, void *info) {
    if (size < GUARD_MIN) return malloc(size);
    size_t pg = (size_t)sysconf(_SC_PAGESIZE);
    size_t map = pg + ((size + pg - 1) / pg) * pg;
    char *base = mmap(NULL, map, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (base == MAP_FAILED || mprotect(base, pg, PROT_NONE) != 0) abort();
    for (int i = 0; i < MAX_BLOCKS; i++)
        if (!blocks[i].base) { blocks[i].base = base; blocks[i].map = map; blocks[i].ptr = base + pg; blocks[i].size = size; return base + pg; }
    abort();
}
static int g_find(void *p) {
    for (int i = 0; i < MAX_BLOCKS; i++) if (blocks[i].base && blocks[i].ptr == p) return i;
    return -1;
}
static void g_free(void *p, void *info) {
    int i = g_find(p);
    if (i < 0) { free(p); return; }
    munmap(blocks[i].base, blocks[i].map);
    blocks[i].base = NULL;
}
static void *g_realloc(void *p, CFIndex size, CFOptionFlags hint, void *info) {
    int i = g_find(p);
    if (i < 0) return realloc(p, size);
    void *n = g_alloc(size, hint, info);
    size_t old = blocks[i].size;
    memcpy(n, p, old < (size_t)size ? old : (size_t)size);
    g_free(p, info);
    return n;
}

typedef CFStringRef (*CaseFn)(void);

static CFStringRef c_trail_star(void)       { return CFStringCreateWithFormat(NULL, NULL, CFSTR(P "abc%*")); }
static CFStringRef c_trail_prec_star(void)  { return CFStringCreateWithFormat(NULL, NULL, CFSTR(P "abc%.*")); }
static CFStringRef c_trail_both(void)       { return CFStringCreateWithFormat(NULL, NULL, CFSTR(P "abc%*.*")); }
static CFStringRef c_trail_len(void)        { return CFStringCreateWithFormat(NULL, NULL, CFSTR(P "abc%*ll")); }
static CFStringRef c_trail_left(void)       { return CFStringCreateWithFormat(NULL, NULL, CFSTR(P "abc%-*")); }
static CFStringRef c_star_invalid(void)     { return CFStringCreateWithFormat(NULL, NULL, CFSTR(P "abc%*!")); }
static CFStringRef c_trail_pos(void)        { return CFStringCreateWithFormat(NULL, NULL, CFSTR(P "abc%1$*")); }
static CFStringRef c_complete(void)         { return CFStringCreateWithFormat(NULL, NULL, CFSTR(P "%*d"), 4, 7); }
static CFStringRef c_complete_prec(void)    { return CFStringCreateWithFormat(NULL, NULL, CFSTR(P "%.*f"), 2, 1.0); }
static CFStringRef c_negative_width(void)   { return CFStringCreateWithFormat(NULL, NULL, CFSTR(P "%*d|"), -4, 7); }
static CFStringRef c_positional(void)       { return CFStringCreateWithFormat(NULL, NULL, CFSTR(P "%1$*2$d"), 7, 4); }

static CFStringRef c_wide_trail(void) {
    // U+20AC does not fit in 8-bit storage, so the parser reads the UniChar format.
    UniChar f[64]; CFIndex n = 0;
    for (int i = 0; i < 25; i++) { f[n++] = '%'; f[n++] = '%'; }
    f[n++] = 0x20AC; f[n++] = '%'; f[n++] = '*';
    CFStringRef fmt = CFStringCreateWithCharacters(NULL, f, n);
    CFStringRef s = CFStringCreateWithFormat(NULL, NULL, fmt);
    CFRelease(fmt);
    return s;
}
static CFStringRef c_wide_complete(void) {
    UniChar f[64]; CFIndex n = 0;
    for (int i = 0; i < 25; i++) { f[n++] = '%'; f[n++] = '%'; }
    f[n++] = 0x20AC; f[n++] = '%'; f[n++] = '*'; f[n++] = 'd';
    CFStringRef fmt = CFStringCreateWithCharacters(NULL, f, n);
    CFStringRef s = CFStringCreateWithFormat(NULL, NULL, fmt, 4, 7);
    CFRelease(fmt);
    return s;
}

static const struct { const char *name; CaseFn fn; const char *want; } cases[] = {
    { "trailing %*",          c_trail_star,      "%%%%%%%%%%%%%%%%%%%%%%%%%abc" },
    { "trailing %.*",         c_trail_prec_star, "%%%%%%%%%%%%%%%%%%%%%%%%%abc" },
    { "trailing %*.*",        c_trail_both,      "%%%%%%%%%%%%%%%%%%%%%%%%%abc" },
    { "trailing %*ll",        c_trail_len,       "%%%%%%%%%%%%%%%%%%%%%%%%%abc" },
    { "trailing %-*",         c_trail_left,      "%%%%%%%%%%%%%%%%%%%%%%%%%abc" },
    { "%*! (invalid type)",   c_star_invalid,    NULL },
    { "trailing %1$*",        c_trail_pos,       "%%%%%%%%%%%%%%%%%%%%%%%%%abc" },
    { "complete %*d",         c_complete,        "%%%%%%%%%%%%%%%%%%%%%%%%%   7" },
    { "complete %.*f",        c_complete_prec,   "%%%%%%%%%%%%%%%%%%%%%%%%%1.00" },
    { "negative width %*d",   c_negative_width,  "%%%%%%%%%%%%%%%%%%%%%%%%%7   |" },
    { "positional %1$*2$d",   c_positional,      "%%%%%%%%%%%%%%%%%%%%%%%%%   7" },
    { "UTF-16 trailing %*",   c_wide_trail,      "%%%%%%%%%%%%%%%%%%%%%%%%%\xE2\x82\xAC" },
    { "UTF-16 complete %*d",  c_wide_complete,   "%%%%%%%%%%%%%%%%%%%%%%%%%\xE2\x82\xAC   7" },
};
#define NCASES (sizeof cases / sizeof cases[0])

// Child: returns 0 on a matching result. The output of "%*!" is not pinned (it only has to not fault).
static int run_case(size_t i) {
    CFAllocatorContext ctx = { 0, NULL, NULL, NULL, NULL, g_alloc, g_realloc, g_free, NULL };
    CFAllocatorRef a = CFAllocatorCreate(kCFAllocatorSystemDefault, &ctx);
    CFAllocatorSetDefault(a);
    CFStringRef s = cases[i].fn();
    if (!s) return 2;
    if (!cases[i].want) return 0;
    char buf[160] = {0};
    CFStringGetCString(s, buf, sizeof buf, kCFStringEncodingUTF8);
    return strcmp(buf, cases[i].want) == 0 ? 0 : 1;
}

int main(void) {
    int pass = 0;
    for (size_t i = 0; i < NCASES; i++) {
        fflush(NULL);
        pid_t pid = fork();
        if (pid == 0) _exit(run_case(i));
        int st = 0;
        if (pid < 0 || waitpid(pid, &st, 0) != pid) {
            printf("FAIL %s: no child status\n", cases[i].name);
            continue;
        }
        int ok = WIFEXITED(st) && WEXITSTATUS(st) == 0;
        if (ok) printf("PASS %s\n", cases[i].name);
        else if (WIFSIGNALED(st)) printf("FAIL %s: killed by signal %d\n", cases[i].name, WTERMSIG(st));
        else printf("FAIL %s: wrong result (child status %d)\n", cases[i].name, WIFEXITED(st) ? WEXITSTATUS(st) : -1);
        pass += ok;
    }
    printf("%d/%zu passed\n", pass, NCASES);
    return pass == (int)NCASES ? 0 : 1;
}
