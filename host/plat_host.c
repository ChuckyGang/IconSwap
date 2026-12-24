/* plat_host.c - the operating system: Linux.  Files are written in place,
 * so they keep their mode and extended attributes. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/stat.h>
#include "iconswapglow.h"

static int lasterr;
static volatile int ctrlc;
static void on_int(int s) { (void)s; ctrlc = 1; }

void *mem_alloc(ULONG size) { return calloc(1, size ? size : 1); }
void  mem_free(void *p) { free(p); }
void  plat_puts(const char *s) { fputs(s, stdout); fflush(stdout); }

BOOL plat_break(void)
{
    static int armed;
    if (!armed) { signal(SIGINT, on_int); armed = 1; }
    return ctrlc != 0;
}

void plat_error(char *buf, ULONG size) { snprintf(buf, size, "%s", strerror(lasterr)); }

UBYTE *plat_load(const char *path, ULONG *len)
{
    struct stat st;
    UBYTE *d = NULL;
    int f = open(path, O_RDONLY);
    *len = 0;
    if (f < 0) { lasterr = errno; return NULL; }
    if (fstat(f, &st)) lasterr = errno;
    else if (!S_ISREG(st.st_mode)) lasterr = EISDIR;
    else if (st.st_size > 16 * 1024 * 1024) lasterr = EFBIG;
    else {
        d = mem_alloc((ULONG)st.st_size);
        if (d && read(f, d, (size_t)st.st_size) != st.st_size) { lasterr = errno; free(d); d = NULL; }
        if (d) *len = (ULONG)st.st_size;
    }
    close(f);
    return d;
}

BOOL plat_save(const char *path, const UBYTE *data, ULONG len)
{
    const char *bad = getenv("ICONSWAPGLOW_WRITE_FAIL");         /* test knob: fail on this name, once */
    static int failed;
    int f = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    BOOL ok;
    if (f < 0) { lasterr = errno; return FALSE; }
    if (bad && !failed && strstr(path, bad)) { failed = 1; len /= 2; }
    ok = write(f, data, len) == (ssize_t)len && !(failed == 1);
    if (failed == 1) { failed = 2; errno = ENOSPC; }
    if (!ok) lasterr = errno;
    if (close(f)) { lasterr = errno; ok = FALSE; }
    return ok;
}

struct PFile { int fd; };
PFile *pf_append(const char *path)
{
    PFile *f;
    int fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0) { lasterr = errno; return NULL; }
    f = malloc(sizeof(*f));
    f->fd = fd;
    return f;
}
BOOL pf_write(PFile *f, const void *buf, ULONG len)
{
    if (write(f->fd, buf, len) == (ssize_t)len) return TRUE;
    lasterr = errno;
    return FALSE;
}
BOOL pf_close(PFile *f)
{
    BOOL ok = close(f->fd) == 0;
    if (!ok) lasterr = errno;
    free(f);
    return ok;
}

BOOL plat_exists(const char *path) { struct stat st; return lstat(path, &st) == 0; }
BOOL plat_delete(const char *path) { if (unlink(path) == 0) return TRUE; lasterr = errno; return FALSE; }

void plat_defdir(char *buf, ULONG size)
{
    const char *d = getenv("ICONSWAPGLOW_DEFAULTS"), *h = getenv("HOME");
    if (d) snprintf(buf, size, "%s", d);
    else snprintf(buf, size, "%s/.config/IconSwapGlow", h ? h : "");
}

BOOL plat_mkdir(const char *path)
{
    if (mkdir(path, 0755) == 0 || errno == EEXIST) return TRUE;
    lasterr = errno;
    return FALSE;
}

BOOL plat_scandir(const char *dir, ScanFn fn, void *ud)
{
    DIR *d = opendir(dir);
    struct dirent *e;
    if (!d) { lasterr = errno; return FALSE; }
    while ((e = readdir(d)) != NULL) {
        char p[IS_PATHLEN * 2];
        struct stat st;
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        if (strlen(e->d_name) >= IS_NAMELEN) continue;
        snprintf(p, sizeof(p), "%s/%s", dir, e->d_name);
        if (lstat(p, &st) || !(S_ISDIR(st.st_mode) || S_ISREG(st.st_mode))) continue;
        if (!fn(ud, e->d_name, S_ISDIR(st.st_mode))) break;
    }
    closedir(d);
    return TRUE;
}

LONG plat_volumes(char name[][64], LONG max)
{
    const char *h = getenv("HOME");
    LONG n = 0;
    if (h && strlen(h) < 64 && n < max) strcpy(name[n++], h);
    if (n < max) strcpy(name[n++], "/");
    return n;
}
