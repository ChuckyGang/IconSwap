/*
 * cli.c - the Shell interface.
 *
 *   IconSwapGlow <disk or drawer> FROM=<GlowIcons> [FROM2=<more>] [LIST]
 *   IconSwapGlow <disk or drawer> FROM=<GlowIcons> REPLACE
 *   IconSwapGlow <disk or drawer> UNDO
 *   IconSwapGlow <disk or drawer> EXPORT=<drawer>
 *   IconSwapGlow <disk or drawer> PLANAR [FROM=<old icons>]
 *
 * Without DRAWERS, PROGRAMS, DOCUMENTS or DISKS it is drawers only.
 * DEFAULTS uses the default icon of the kind where no name matches,
 * NEWICONS replaces NewIcons as well.
 */
#ifdef ICONSWAPGLOW_HOST
#include "amiga_compat.h"
#include <dos/rdargs.h>
#else
#include <exec/types.h>
#include <dos/dos.h>
#include <dos/rdargs.h>
#include <proto/dos.h>
#endif
#include "iconswapglow.h"
#include "cli.h"
#include "version.h"
#include "locale_support.h"

#define TEMPLATE "WHERE,FROM/K,FROM2/K,LIST/S,REPLACE/S,UNDO/S,DRAWERS/S,PROGRAMS/S,DOCUMENTS/S,DISKS/S,DEFAULTS/S,NEWICONS/S,QUIET/S,EXPORT/K,PLANAR/S"
enum { A_WHERE, A_FROM, A_FROM2, A_LIST, A_REPLACE, A_UNDO, A_DRAWERS, A_PROGRAMS, A_DOCUMENTS, A_DISKS,
       A_DEFAULTS, A_NEWICONS, A_QUIET, A_EXPORT, A_PLANAR, A_COUNT };

static void outf(const char *fmt, ...)
{
    char buf[IS_PATHLEN * 2 + 200];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    plat_puts(buf);
}

static BOOL cli_progress(void *ud, const char *what, ULONG n)
{
    (void)ud; (void)what; (void)n;
    return !plat_break();
}

static LONG usage(void)
{
    outf(GS(MSG_CLI_USAGE), ICONSWAPGLOW_VERTITLE);
    outf("%s\n", TEMPLATE);
    return RETURN_ERROR;
}

LONG cli_run(void)
{
    SIPTR a[A_COUNT];
    struct RDArgs *rda;
    Swap *s = NULL;
    LONG rc = RETURN_OK, i, n;
    ULONG k, failed = 0, ticked = 0, none = 0;
    UBYTE kinds = 0;
    char err[300];

    memset(a, 0, sizeof(a));
    rda = ReadArgs((CONST_STRPTR)TEMPLATE, a, NULL);
    if (!rda) return usage();
    for (i = 0, n = 0; i < A_COUNT; i++) if (a[i]) n++;
    if (!n) { FreeArgs(rda); return CLI_NO_ARGS; }
    if (!a[A_WHERE] || (!a[A_UNDO] && !a[A_EXPORT] && !a[A_PLANAR] && !a[A_FROM] && !a[A_DEFAULTS])) { FreeArgs(rda); return usage(); }

    s = (Swap *)mem_alloc(sizeof(Swap));
    if (!s) { FreeArgs(rda); return RETURN_FAIL; }
    swap_init(s);
    s->progress = cli_progress;

    if (a[A_UNDO]) {
        n = swap_undo(s, (const char *)a[A_WHERE], &failed, err, sizeof(err));
        if (n < 0) { outf("%s\n", GS(MSG_NO_UNDO)); rc = RETURN_WARN; }
        else {
            outf(GS(MSG_UNDONE), (unsigned long)n); outf("\n");
            if (failed) { outf(GS(MSG_FAILED), (unsigned long)failed, err); outf("\n"); rc = RETURN_ERROR; }
        }
        goto done;
    }
    if (a[A_EXPORT]) {
        char to[IS_PATHLEN];
        is_strlcpy(to, (const char *)a[A_EXPORT], sizeof(to));
        n = swap_export(s, (const char *)a[A_WHERE], to, sizeof(to), &failed, err, sizeof(err));
        if (n >= 0) { outf(GS(MSG_EXPORTED), (unsigned long)n, to); outf("\n"); }
        else if (err[0]) { outf("%s\n", err); rc = RETURN_ERROR; }
        if (s->stopped) { outf("%s\n", GS(MSG_STOPPED)); rc = RETURN_WARN; }
        if (failed) { outf(GS(MSG_FAILED), (unsigned long)failed, err); outf("\n"); rc = RETURN_ERROR; }
        goto done;
    }
    if (a[A_PLANAR]) {
        n = swap_add_planar(s, (const char *)a[A_WHERE], (const char *)a[A_FROM], &failed, err, sizeof(err));
        if (n >= 0) { outf(GS(MSG_PLANAR_DONE), (unsigned long)n); outf("\n"); }
        else if (err[0]) { outf("%s\n", err); rc = RETURN_ERROR; }
        if (s->stopped) { outf("%s\n", GS(MSG_STOPPED)); rc = RETURN_WARN; }
        if (failed) { outf(GS(MSG_FAILED), (unsigned long)failed, err); outf("\n"); rc = RETURN_ERROR; }
        goto done;
    }
    if (a[A_DRAWERS])   kinds |= K_DRAWERS;
    if (a[A_PROGRAMS])  kinds |= K_PROGRAMS;
    if (a[A_DOCUMENTS]) kinds |= K_DOCUMENTS;
    if (a[A_DISKS])     kinds |= K_DISKS;
    if (!kinds) kinds = K_DRAWERS;

    for (i = A_FROM; i <= A_FROM2; i++)
        if (a[i] && !swap_collect(s, (const char *)a[i], (UBYTE)(i - A_FROM))) {
            outf(GS(MSG_CANNOT_READ), (const char *)a[i]); outf("\n");
            rc = RETURN_ERROR;
            goto done;
        }
    if (!s->stopped && !swap_scan(s, (const char *)a[A_WHERE])) {
        outf(GS(MSG_CANNOT_READ), (const char *)a[A_WHERE]); outf("\n");
        rc = RETURN_ERROR;
        goto done;
    }
    if (s->stopped) { outf("%s\n", GS(MSG_STOPPED)); rc = RETURN_WARN; goto done; }
    if (a[A_FROM] && !s->ncoll) { outf("%s\n", GS(MSG_NO_GLOW)); rc = RETURN_ERROR; goto done; }
    if (!a[A_FROM]) {                                        /* then there must be a default */
        for (i = 1; i <= ICT_TRASH; i++) if ((type_kind((UBYTE)i) & kinds) && swap_generic(s, (UBYTE)i)) break;
        if (i > ICT_TRASH) { outf("%s\n", GS(MSG_NO_GENERIC)); rc = RETURN_ERROR; goto done; }
    }
    swap_match(s, a[A_DEFAULTS] ? kinds : 0);

    for (k = 0; k < s->nitem; k++) {
        Item *t = s->item[k];
        if (!(t->kind & kinds)) { t->tick = 0; continue; }
        if (a[A_NEWICONS] && t->coll) t->tick = 1;
        if (t->tick) ticked++; else none++;
        if (a[A_QUIET] || a[A_REPLACE]) continue;
        outf("%s %-44s %s\n", t->tick ? "[x]" : "[ ]", t->path,
             t->how == HOW_NONE ? GS(MSG_HOW_NONE) : t->how == HOW_GENERIC ? GS(MSG_HOW_GENERIC) : t->coll->path);
    }
    if (!a[A_REPLACE]) {
        outf(GS(MSG_CLI_SUM), (unsigned long)ticked, (unsigned long)none, (unsigned long)s->nglow);
        outf("\n");
        goto done;
    }
    k = swap_apply(s, kinds, &failed, err, sizeof(err));
    outf(GS(MSG_REPLACED), (unsigned long)k); outf("\n");
    if (s->stopped) { outf("%s\n", GS(MSG_STOPPED)); rc = RETURN_WARN; }
    if (failed) { outf(GS(MSG_FAILED), (unsigned long)failed, err); outf("\n"); rc = RETURN_ERROR; }
done:
    swap_free(s);
    mem_free(s);
    FreeArgs(rda);
    return rc;
}
