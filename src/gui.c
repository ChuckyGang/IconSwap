/*
 * gui.c - the main window.
 *
 *   Fix    <disk or drawer>              [Choose...]
 *   Icons  <drawers with GlowIcons>      [Choose...] [Add...]
 *   [x] Drawers [ ] Programs ...
 *   the old icons, ticked = will be replaced   |  Now    New
 *   [Pick icon...] [Use default] [Tick all] [Untick all] [For 3.1...]
 *   [Replace] [Undo] [Defaults...] [Export...] [About...]
 *   status line
 */
#ifdef ICONSWAPGLOW_HOST
#include "amiga_compat.h"
#endif
#include "iconswapglow.h"
#include "draw.h"
#include "gui.h"
#include "version.h"

#define MAXDIRS 8

enum { G_SCROLL = 1, G_FIX, G_FIXCHOOSE, G_ICONS, G_ICONSCHOOSE, G_ICONSADD,
       G_DRAWERS, G_PROGRAMS, G_DOCUMENTS, G_DISKS, G_GENERIC,
       G_PICK, G_USEGENERIC, G_TICKALL, G_UNTICKALL, G_REPLACE, G_UNDO, G_ABOUT, G_DEFAULTS, G_EXPORT, G_PLANAR };

struct Gui {
    Env  *e;
    Swap *s;
    List_ l;
    struct Gadget *gl, *g_fix, *g_icons, *g_gad[G_PLANAR + 1];
    Item **row;                         /* the icons of the chosen kinds */
    LONG  cur, anchor;
    UBYTE kinds;
    BOOL  generic, quit;
    char  fix[IS_PATHLEN], dir[MAXDIRS][IS_PATHLEN], icons[IS_PATHLEN];
    LONG  ndirs;
    LONG  px, py, pw, ph, statusy, ww;  /* the first preview box */
    char  status[200];
    ULONG tick;
};

static void set_status(struct Gui *g, const char *s)
{
    Env *e = g->e;
    is_strlcpy(g->status, s, sizeof(g->status));
    fill(g->l.w->RPort, e->pen[BACKGROUNDPEN], e->bl + PAD, g->statusy, g->ww - e->bl - e->br - 2 * PAD, e->fh);
    text(e, g->l.w->RPort, e->pen[TEXTPEN], e->bl + PAD, g->statusy, g->ww - e->bl - e->br - 2 * PAD, g->status, FALSE);
}

static void show_counts(struct Gui *g)
{
    char b[200];
    LONG i, t = 0, sel = 0, have = 0;
    ULONG n;
    for (i = 0; i < g->l.total; i++) { t += g->row[i]->tick; sel += g->row[i]->sel; have += g->row[i]->coll != NULL; }
    if (!g->s->root[0]) { set_status(g, GS(MSG_HELP_FIX)); return; }
    if (!g->s->ncoll && g->l.total && !have) { set_status(g, GS(MSG_HELP_ICONS)); return; }
    snprintf(b, sizeof(b), GS(MSG_COUNTS), (unsigned long)g->l.total, (unsigned long)t, (unsigned long)g->s->nglow);
    n = strlen(b);
    if (sel > 1 && n < sizeof(b) - 2) { b[n++] = ' '; snprintf(b + n, sizeof(b) - n, GS(MSG_COUNT_SEL), (unsigned long)sel); }
    set_status(g, b);
}

/* ---- the list ------------------------------------------------------------- */
static const char *how_text(const Item *t)
{
    if (t->done) return GS(MSG_HOW_DONE);
    switch (t->how) {
    case HOW_NAME:    return GS(MSG_HOW_NAME);
    case HOW_GENERIC: return GS(MSG_HOW_GENERIC);
    case HOW_PICKED:  return GS(MSG_HOW_PICKED);
    }
    return GS(MSG_HOW_NONE);
}

static void row(void *ud, LONG i, LONG x, LONG y)
{
    struct Gui *g = (struct Gui *)ud;
    Env *e = g->e;
    struct RastPort *rp = g->l.w->RPort;
    LONG b = g->l.rowh - 3, w = g->l.width, hw, fg;
    char name[IS_PATHLEN];
    Item *t;
    if (i >= g->l.total) { fill(rp, e->pen[SHINEPEN], x, y, w, g->l.rowh); return; }
    t = g->row[i];
    fill(rp, e->pen[t->sel ? FILLPEN : SHINEPEN], x, y, w, g->l.rowh);
    fg = e->pen[t->sel ? FILLTEXTPEN : TEXTPEN];
    if (!t->done) {
        LONG x0 = x + 3, y0 = y + 1;
        fill(rp, e->pen[TEXTPEN], x0, y0, b + 3, b);
        fill(rp, e->pen[SHINEPEN], x0 + 1, y0 + 1, b + 1, b - 2);
        if (t->tick) {
            LONG k;
            SetAPen(rp, e->pen[TEXTPEN]);
            for (k = 0; k < 2; k++) {
                Move(rp, x0 + 2 + k, y0 + b / 2);
                Draw(rp, x0 + b / 3 + 1 + k, y0 + b - 3);
                Draw(rp, x0 + b - 1 + k, y0 + 2);
            }
        }
    }
    x += b + 12; w -= b + 14;
    hw = textw(e, how_text(t));
    if (hw + 60 < w) { text(e, rp, fg, x + w - hw, y + 1, hw, how_text(t), FALSE); w -= hw + 8; }
    is_strlcpy(name, t->path, sizeof(name));
    name[strlen(name) - 5] = 0;
    text(e, rp, fg, x, y + 1, w, name, TRUE);
}

static void preview(struct Gui *g)
{
    Env *e = g->e;
    struct RastPort *rp = g->l.w->RPort;
    Item *t = g->cur >= 0 && g->cur < g->l.total ? g->row[g->cur] : NULL;
    LONG k, y = g->py + g->ph + PAD, w = 2 * g->pw + PAD;
    char path[IS_PATHLEN];
    for (k = 0; k < 2; k++) {
        LONG x = g->px + k * (g->pw + PAD);
        Pic *p = NULL;
        box(e, rp, x, g->py, g->pw, g->ph);
        if (t && !k) { is_join(path, sizeof(path), g->s->root, t->path); p = load_pic(path); }
        if (t && k && t->coll && !t->done) p = load_pic(t->coll->path);
        draw_pic(e, rp, p, x + 2, g->py + 2, g->pw - 4, g->ph - 4);
        pic_free(p);
    }
    fill(rp, e->pen[BACKGROUNDPEN], g->px, y, w, 2 * (e->fh + 1));
    if (t && t->fmt == FMT_NEWICON && !t->done) text(e, rp, e->pen[TEXTPEN], g->px, y, w, GS(MSG_IS_NEWICON), FALSE);
    if (t && t->coll && !t->done) text(e, rp, e->pen[TEXTPEN], g->px, y + e->fh + 1, w, t->coll->path, TRUE);
}

static void make_rows(struct Gui *g)
{
    ULONG i;
    LONG n = 0;
    Item *was = g->cur >= 0 && g->cur < g->l.total ? g->row[g->cur] : NULL;
    mem_free(g->row);
    g->l.total = 0;
    g->cur = g->anchor = -1;
    g->row = (Item **)mem_alloc((g->s->nitem + 1) * sizeof(Item *));
    if (!g->row) return;
    for (i = 0; i < g->s->nitem; i++) {
        Item *t = g->s->item[i];
        if (!(t->kind & g->kinds)) { t->sel = 0; continue; }
        if (t == was) g->cur = g->anchor = n;
        g->row[n++] = t;
    }
    g->l.total = n;
}

static void buttons(struct Gui *g)
{
    struct Window *w = g->l.w;
    BOOL have = g->l.total > 0;
    LONG i;
    for (i = G_PICK; i <= G_REPLACE; i++) gad_set(g->g_gad[i], w, GA_Disabled, !have);
    gad_set(g->g_gad[G_UNDO], w, GA_Disabled, !swap_can_undo(g->s->root));
}

static void redraw(struct Gui *g)
{
    if (g->cur >= 0) list_show(&g->l, g->cur); else list_update(&g->l);
    preview(g);
    buttons(g);
    show_counts(g);
}

/* ---- working ----------------------------------------------------------------- */

/* From the engine, for every icon: a sign of life, and the close gadget
 * or Esc to stop. */
static BOOL progress(void *ud, const char *what, ULONG n)
{
    struct Gui *g = (struct Gui *)ud;
    struct IntuiMessage *m;
    BOOL go = TRUE;
    if (g->tick++ % 8) return TRUE;
    {
        char b[200];
        snprintf(b, sizeof(b), GS(MSG_WORKING), (unsigned long)n, what);
        set_status(g, b);
    }
    while ((m = GT_GetIMsg(g->l.w->UserPort)) != NULL) {
        ULONG c = m->Class;
        UWORD code = m->Code;
        GT_ReplyIMsg(m);
        if (c == IDCMP_CLOSEWINDOW || (c == IDCMP_VANILLAKEY && code == 27)) go = FALSE;
        if (c == IDCMP_REFRESHWINDOW) { GT_BeginRefresh(g->l.w); GT_EndRefresh(g->l.w, TRUE); }
    }
    return go;
}

/* While the program works its messages are thrown away, so nothing may look
 * alive then: Intuition flips a tick box by itself. */
static void busy(struct Gui *g, BOOL on)
{
    LONG i;
    g->tick = 0;
    for (i = 0; i <= G_PLANAR; i++) gad_set(g->g_gad[i], g->l.w, GA_Disabled, on);
    if (!on) buttons(g);
#ifndef ICONSWAPGLOW_HOST
    {
        struct TagItem t[2];
        t[0].ti_Tag = on ? WA_BusyPointer : TAG_DONE; t[0].ti_Data = TRUE;
        t[1].ti_Tag = TAG_DONE; t[1].ti_Data = 0;
        SetWindowPointerA(g->l.w, t);
    }
#endif
}

static void cannot_read(struct Gui *g, const char *dir)
{
    char b[IS_PATHLEN + 80];
    snprintf(b, sizeof(b), GS(MSG_CANNOT_READ), dir);
    ask(g->l.w, b, GS(MSG_OK));
}

static void rescan(struct Gui *g)
{
    BOOL ok;
    mem_free(g->row); g->row = NULL;                        /* they point at what goes away */
    g->l.total = 0; g->cur = -1; g->l.top = 0;
    list_update(&g->l);
    busy(g, TRUE);
    ok = swap_scan(g->s, g->fix);
    busy(g, FALSE);
    if (!ok) cannot_read(g, g->fix);
    if (!ok || g->s->stopped) { swap_free_items(g->s); g->s->root[0] = 0; g->fix[0] = 0; }
    gad_set(g->g_fix, g->l.w, GTTX_Text, (IPTR)g->fix);
    swap_match(g->s, g->generic ? 0xFF : 0);
    make_rows(g);
    redraw(g);
}

static void choose_fix(struct Gui *g)
{
    char p[IS_PATHLEN];
    is_strlcpy(p, g->fix, sizeof(p));
    if (!pick_dir(g->e, GS(MSG_TITLE_FIX), p, sizeof(p))) return;
    is_strlcpy(g->fix, p, sizeof(g->fix));
    rescan(g);
}

static void choose_icons(struct Gui *g, BOOL add)
{
    char p[IS_PATHLEN];
    LONG i;
    ULONG had;
    BOOL ok;
    is_strlcpy(p, g->ndirs ? g->dir[g->ndirs - 1] : "", sizeof(p));
    if (add && g->ndirs >= MAXDIRS) return;
    if (!pick_dir(g->e, GS(MSG_TITLE_ICONS), p, sizeof(p))) return;
    if (!add) { swap_free_coll(g->s); g->ndirs = 0; }
    for (i = 0; i < g->ndirs; i++) if (!is_stricmp(g->dir[i], p)) return;
    had = g->s->ncoll;
    busy(g, TRUE);
    ok = swap_collect(g->s, p, (UBYTE)g->ndirs);
    busy(g, FALSE);
    if (!ok) cannot_read(g, p);
    else if (g->s->ncoll == had) ask(g->l.w, GS(MSG_NO_GLOW), GS(MSG_OK));
    else is_strlcpy(g->dir[g->ndirs++], p, IS_PATHLEN);
    g->icons[0] = 0;
    for (i = 0; i < g->ndirs; i++) {
        if (i) is_strlcat(g->icons, " + ", sizeof(g->icons));
        is_strlcat(g->icons, g->dir[i], sizeof(g->icons));
    }
    gad_set(g->g_icons, g->l.w, GTTX_Text, (IPTR)g->icons);
    swap_match(g->s, g->generic ? 0xFF : 0);
    redraw(g);
}

/* A picture for every selected line. */
static void use_icon(struct Gui *g, BOOL generic)
{
    LONG i, n = 0, missing = 0;
    Coll *c = NULL;
    for (i = 0; i < g->l.total; i++) if (g->row[i]->sel && !g->row[i]->done) n++;
    if (!n) { set_status(g, GS(MSG_SELECT_FIRST)); return; }
    if (!generic) {
        c = pick_icon(g->e, g->s, g->cur >= 0 ? g->row[g->cur]->kind : K_DRAWERS, TRUE);
        swap_match(g->s, g->generic ? 0xFF : 0);              /* there may be new defaults */
        if (!c) { redraw(g); return; }
    }
    for (i = 0; i < g->l.total; i++) {
        Item *t = g->row[i];
        if (!t->sel || t->done) continue;
        if (generic) c = swap_generic(g->s, t->type);
        if (!c) { missing++; continue; }
        t->coll = c;
        t->how = HOW_PICKED;
        t->tick = 1;
    }
    redraw(g);
    if (missing) set_status(g, GS(MSG_NO_GENERIC));
}

static void defaults(struct Gui *g)
{
    static char last[IS_PATHLEN];
    char note[300], why[100], p[IS_PATHLEN];
    LONG act, n;
    BOOL say = FALSE;
    while ((act = default_icons(g->e, g->s, say ? note : NULL)) != 0) {
        say = FALSE;
        if (act == DEF_FILL) {
            is_strlcpy(p, last, sizeof(p));
            if (!pick_dir(g->e, GS(MSG_TITLE_ICONS), p, sizeof(p))) continue;
            is_strlcpy(last, p, sizeof(last));
            busy(g, TRUE);
            n = swap_fill_defaults(g->s, p);
            busy(g, FALSE);
            say = TRUE;
            if (n > 0) snprintf(note, sizeof(note), GS(MSG_FILLED), (unsigned long)n);
            else if (!n) is_strlcpy(note, GS(MSG_FILLED_NONE), sizeof(note));
        } else {
            Coll *c;
            if (!g->s->ncoll) choose_icons(g, FALSE);           /* pictures to choose from */
            if (!g->s->ncoll) continue;
            c = pick_icon(g->e, g->s, type_kind((UBYTE)act), FALSE);
            if (!c) continue;
            n = swap_set_default(g->s, (UBYTE)act, c) ? 1 : -1;
        }
        if (n < 0) { say = TRUE; plat_error(why, sizeof(why)); is_strlcpy(note, why, sizeof(note)); }
    }
    swap_match(g->s, g->generic ? 0xFF : 0);
    redraw(g);
}

static void result(struct Gui *g, LONG msg, ULONG n, ULONG failed, const char *err)
{
    char b[600];
    if (failed) {
        ULONG l;
        snprintf(b, sizeof(b), GS(msg), (unsigned long)n);
        l = strlen(b);
        b[l++] = '\n';
        snprintf(b + l, sizeof(b) - l, GS(MSG_FAILED), (unsigned long)failed, err);
        ask(g->l.w, b, GS(MSG_OK));
    }
    snprintf(b, sizeof(b), GS(msg), (unsigned long)n);
    set_status(g, b);
}

static void replace(struct Gui *g)
{
    char err[300];
    ULONG failed, n;
    LONG i, t = 0;
    for (i = 0; i < g->l.total; i++) t += g->row[i]->tick;
    if (!t) { set_status(g, GS(MSG_TICK_FIRST)); return; }
    busy(g, TRUE);
    n = swap_apply(g->s, g->kinds, &failed, err, sizeof(err));
    busy(g, FALSE);
    redraw(g);
    result(g, MSG_REPLACED, n, failed, err);
}

static void export_pack(struct Gui *g)
{
    static char last[IS_PATHLEN];
    char from[IS_PATHLEN], to[IS_PATHLEN], err[300], b[IS_PATHLEN + 300];
    ULONG failed;
    LONG n;
    is_strlcpy(from, g->fix, sizeof(from));
    if (!pick_dir(g->e, GS(MSG_TITLE_EXPORT), from, sizeof(from))) return;
    is_strlcpy(to, last, sizeof(to));
    if (!pick_dir(g->e, GS(MSG_TITLE_EXPORT_TO), to, sizeof(to))) return;
    is_strlcpy(last, to, sizeof(last));
    busy(g, TRUE);
    n = swap_export(g->s, from, to, sizeof(to), &failed, err, sizeof(err));
    busy(g, FALSE);
    if (n < 0) {
        if (err[0]) ask(g->l.w, err, GS(MSG_OK));
        set_status(g, g->s->stopped ? GS(MSG_STOPPED) : "");
        return;
    }
    if (failed) {
        snprintf(b, sizeof(b), GS(MSG_FAILED), (unsigned long)failed, err);
        ask(g->l.w, b, GS(MSG_OK));
    }
    snprintf(b, sizeof(b), GS(MSG_EXPORTED), (unsigned long)n, to);
    if (g->s->stopped) { is_strlcat(b, " ", sizeof(b)); is_strlcat(b, GS(MSG_STOPPED), sizeof(b)); }
    set_status(g, b);
}

/* GlowIcons with only a dot for older systems get a proper planar picture. */
static void add_planar(struct Gui *g)
{
    static char last[IS_PATHLEN];
    char b[IS_PATHLEN + 500], old[IS_PATHLEN], err[300];
    ULONG failed;
    LONG n, how;
    if (!g->s->root[0]) choose_fix(g);
    if (!g->s->root[0]) return;
    snprintf(b, sizeof(b), GS(MSG_PLANAR_ASK), g->s->root);
    how = ask(g->l.w, b, GS(MSG_PLANAR_BTNS));               /* the last one is 0 */
    if (!how) return;
    if (how == 1) {
        is_strlcpy(old, last, sizeof(old));
        if (!pick_dir(g->e, GS(MSG_TITLE_PLANAR), old, sizeof(old))) return;
        is_strlcpy(last, old, sizeof(last));
    }
    busy(g, TRUE);
    n = swap_add_planar(g->s, g->s->root, how == 1 ? old : NULL, &failed, err, sizeof(err));
    busy(g, FALSE);
    if (n < 0) {
        if (err[0]) ask(g->l.w, err, GS(MSG_OK));
        set_status(g, g->s->stopped ? GS(MSG_STOPPED) : "");
        return;
    }
    redraw(g);
    result(g, MSG_PLANAR_DONE, (ULONG)n, failed, err);
}

static void undo(struct Gui *g)
{
    char err[300];
    ULONG failed;
    LONG n;
    busy(g, TRUE);
    n = swap_undo(g->s, g->fix, &failed, err, sizeof(err));
    busy(g, FALSE);
    if (n < 0) return;
    rescan(g);
    result(g, MSG_UNDONE, (ULONG)n, failed, err);
}

/* ---- events ------------------------------------------------------------------ */
static void set_tick(struct Gui *g, Item *t, BOOL on)
{
    if (t->done || (on && !t->coll)) return;
    t->tick = on;
    (void)g;
}

static void click(struct Gui *g, WORD mx, WORD my, UWORD qual)
{
    LONG i = list_at(&g->l, mx, my), k;
    Item *t;
    if (i < 0) return;
    t = g->row[i];
    if (mx < g->l.x + g->l.rowh + 6) {                       /* the box: also for all selected lines */
        BOOL on = !t->tick;
        if (!t->sel) { for (k = 0; k < g->l.total; k++) g->row[k]->sel = 0; t->sel = 1; }
        for (k = 0; k < g->l.total; k++) if (g->row[k]->sel) set_tick(g, g->row[k], on);
        g->cur = g->anchor = i;
        list_draw(&g->l);
        preview(g);
        show_counts(g);
        if (on && !t->tick && !t->done) set_status(g, GS(MSG_PICK_FIRST));
        return;
    }
    if (qual & 0x0008) { t->sel = !t->sel; g->anchor = i; }   /* Ctrl */
    else {
        if (!(qual & 0x0003) || g->anchor < 0) {
            for (k = 0; k < g->l.total; k++) g->row[k]->sel = 0;
            g->anchor = i;
        }
        for (k = g->anchor < i ? g->anchor : i; k <= (g->anchor < i ? i : g->anchor); k++) g->row[k]->sel = 1;
    }
    g->cur = i;
    list_draw(&g->l);
    preview(g);
    show_counts(g);
}

static void move_to(struct Gui *g, LONG i, BOOL shift)
{
    LONG k;
    if (!g->l.total) return;
    if (i < 0) i = 0;
    if (i >= g->l.total) i = g->l.total - 1;
    if (!shift || g->anchor < 0) g->anchor = i;
    for (k = 0; k < g->l.total; k++)
        g->row[k]->sel = (k >= g->anchor && k <= i) || (k >= i && k <= g->anchor);
    g->cur = i;
    list_show(&g->l, i);
    preview(g);
    show_counts(g);
}

static void frames(struct Gui *g)
{
    Env *e = g->e;
    struct RastPort *rp = g->l.w->RPort;
    box(e, rp, g->l.x - 2, g->l.y - 2, g->l.width + 4, g->l.vis * g->l.rowh + 4);
    text(e, rp, e->pen[TEXTPEN], g->px, g->py - e->fh - 1, g->pw, GS(MSG_NOW), FALSE);
    text(e, rp, e->pen[TEXTPEN], g->px + g->pw + PAD, g->py - e->fh - 1, g->pw, GS(MSG_NEW), FALSE);
}

static void about(struct Gui *g)
{
    char b[600];
    snprintf(b, sizeof(b), GS(MSG_ABOUT), ICONSWAPGLOW_VERTITLE, IconSwapGlow_BuildStamp);
    ask(g->l.w, b, GS(MSG_OK));
}

static void gadget(struct Gui *g, struct Gadget *gad)
{
    static const UBYTE bit[4] = { K_DRAWERS, K_PROGRAMS, K_DOCUMENTS, K_DISKS };
    LONG i;
    switch (gad->GadgetID) {
    case G_FIXCHOOSE:   choose_fix(g); break;
    case G_ICONSCHOOSE: choose_icons(g, FALSE); break;
    case G_ICONSADD:    choose_icons(g, TRUE); break;
    case G_DRAWERS: case G_PROGRAMS: case G_DOCUMENTS: case G_DISKS:
        i = bit[gad->GadgetID - G_DRAWERS];
        if (gad_checked(gad, g->l.w)) g->kinds |= (UBYTE)i; else g->kinds &= (UBYTE)~i;
        make_rows(g);
        redraw(g);
        break;
    case G_GENERIC:
        g->generic = gad_checked(gad, g->l.w);
        swap_match(g->s, g->generic ? 0xFF : 0);
        redraw(g);
        break;
    case G_PICK:       use_icon(g, FALSE); break;
    case G_USEGENERIC: use_icon(g, TRUE); break;
    case G_TICKALL: case G_UNTICKALL:
        for (i = 0; i < g->l.total; i++) set_tick(g, g->row[i], gad->GadgetID == G_TICKALL);
        list_draw(&g->l);
        show_counts(g);
        break;
    case G_REPLACE: replace(g); break;
    case G_UNDO:    undo(g); break;
    case G_ABOUT:   about(g); break;
    case G_DEFAULTS: defaults(g); break;
    case G_EXPORT:   export_pack(g); break;
    case G_PLANAR:   add_planar(g); break;
    }
}

static BOOL build(struct Gui *g)
{
    static const LONG kl[5] = { MSG_DRAWERS, MSG_PROGRAMS, MSG_DOCUMENTS, MSG_DISKS, MSG_GENERIC };
    static const LONG bl[10] = { MSG_BTN_PICK, MSG_BTN_GENERIC, MSG_BTN_TICKALL, MSG_BTN_UNTICKALL, MSG_BTN_PLANAR,
                                MSG_BTN_REPLACE, MSG_BTN_UNDO, MSG_BTN_DEFAULTS, MSG_BTN_EXPORT, MSG_BTN_ABOUT };
    static const UBYTE id[10] = { G_PICK, G_USEGENERIC, G_TICKALL, G_UNTICKALL, G_PLANAR, G_REPLACE, G_UNDO, G_DEFAULTS, G_EXPORT, G_ABOUT };
    Env *e = g->e;
    struct Gadget *p;
    LONG x0 = e->bl + PAD, right, x, y, bh = e->fh + 4, lw, cw, aw, i, bw, wh, by, ch = bh < 11 ? 11 : bh;
    g->ww = e->scr->Width < 760 ? e->scr->Width : 760;
    wh = e->scr->Height < 520 ? e->scr->Height - 2 : 520;
    right = g->ww - e->br - PAD;
    p = CreateContext(&g->gl);

    lw = textw(e, GS(MSG_LBL_FIX));
    if (textw(e, GS(MSG_LBL_ICONS)) > lw) lw = textw(e, GS(MSG_LBL_ICONS));
    lw += 8;
    cw = textw(e, GS(MSG_BTN_CHOOSE)) + 12; aw = textw(e, GS(MSG_BTN_ADD)) + 12;
    y = e->bt + PAD;
    p = g->g_fix = mk(e, p, TEXT_KIND, GS(MSG_LBL_FIX), G_FIX, PLACETEXT_LEFT, x0 + lw, y, right - x0 - lw - cw - aw - 2 * PAD, bh,
                      GTTX_Border, TRUE, 0, 0, 0, 0);
    p = g->g_gad[G_FIXCHOOSE] = mk(e, p, BUTTON_KIND, GS(MSG_BTN_CHOOSE), G_FIXCHOOSE, PLACETEXT_IN, right - cw - aw - PAD, y, cw, bh, 0, 0, 0, 0, 0, 0);
    y += bh + PAD;
    p = g->g_icons = mk(e, p, TEXT_KIND, GS(MSG_LBL_ICONS), G_ICONS, PLACETEXT_LEFT, x0 + lw, y, right - x0 - lw - cw - aw - 2 * PAD, bh,
                        GTTX_Border, TRUE, 0, 0, 0, 0);
    p = g->g_gad[G_ICONSCHOOSE] = mk(e, p, BUTTON_KIND, GS(MSG_BTN_CHOOSE), G_ICONSCHOOSE, PLACETEXT_IN, right - cw - aw - PAD, y, cw, bh, 0, 0, 0, 0, 0, 0);
    p = g->g_gad[G_ICONSADD] = mk(e, p, BUTTON_KIND, GS(MSG_BTN_ADD), G_ICONSADD, PLACETEXT_IN, right - aw, y, aw, bh, 0, 0, 0, 0, 0, 0);
    y += bh + PAD;
    for (i = 0, x = x0; i < 5; i++) {                        /* as many per line as fit */
        LONG w = 26 + 6 + textw(e, GS(kl[i])) + 10;
        if (x > x0 && x + w - 10 > right) { x = x0; y += ch + 2; }
        p = g->g_gad[G_DRAWERS + i] = mk(e, p, CHECKBOX_KIND, GS(kl[i]), (UWORD)(G_DRAWERS + i), PLACETEXT_RIGHT, x, y, 26, 11,
               GTCB_Checked, i == 0 || i == 4, 0, 0, 0, 0);
        x += w;
    }
    y += ch + PAD;

    g->statusy = wh - e->bb - PAD - e->fh;
    by = g->statusy - 2 * (bh + PAD);
    for (i = 0; i < 10; i++) {
        LONG k = i % 5;
        bw = (right - x0 - 4 * PAD) / 5;
        p = g->g_gad[id[i]] = mk(e, p, BUTTON_KIND, GS(bl[i]), id[i], PLACETEXT_IN,
                 x0 + k * (bw + PAD), by + (i < 5 ? 0 : bh + PAD), bw, bh, GA_Disabled, i < 7 && i != 4, 0, 0, 0, 0);
    }

    g->pw = (right - x0) / 6;
    if (g->pw < 90) g->pw = 90;
    g->px = right - 2 * g->pw - PAD;
    g->py = y + e->fh + 2;
    g->ph = by - PAD - 2 * (e->fh + 1) - PAD - g->py;
    if (g->ph > 110) g->ph = 110;
    g->l.x = x0 + 2; g->l.y = y + 2;
    g->l.rowh = e->fh + 3;
    g->l.width = g->px - PAD - SCROLLW - 2 - g->l.x;
    g->l.vis = (by - PAD - y - 4) / g->l.rowh;
    g->l.cols = 1;
    if (g->l.vis < 3 || g->ph < 20) return FALSE;
    p = g->l.scroll = mk_scroller(e, p, G_SCROLL, g->l.x + g->l.width + 2, y, g->l.vis * g->l.rowh + 4);
    if (!p) return FALSE;
    g->l.w = win_open(e, ICONSWAPGLOW_VERTITLE, g->ww, wh, g->gl);
    return g->l.w != NULL;
}

int gui_run(void)
{
    struct Gui *g = (struct Gui *)mem_alloc(sizeof(*g));
    int rc = 20;
    if (!g) return 20;
    g->s = (Swap *)mem_alloc(sizeof(Swap));
    g->e = env_open();
    if (!g->s || !g->e) goto out;
    swap_init(g->s);
    g->s->progress = progress;
    g->s->ud = g;
    g->kinds = K_DRAWERS;
    g->generic = TRUE;
    g->cur = g->anchor = -1;
    g->l.e = g->e; g->l.row = row; g->l.ud = g;
    if (!build(g)) goto out;
    rc = 0;
    frames(g);
    redraw(g);
    while (!g->quit) {
        struct IntuiMessage *m;
        WaitPort(g->l.w->UserPort);
        while (!g->quit && (m = GT_GetIMsg(g->l.w->UserPort)) != NULL) {
            ULONG cls = m->Class;
            UWORD code = m->Code, qual = m->Qualifier;
            WORD mx = m->MouseX, my = m->MouseY;
            struct Gadget *gad = (struct Gadget *)m->IAddress;
            BOOL shift = (qual & 0x0003) != 0;
            GT_ReplyIMsg(m);
            switch (cls) {
            case IDCMP_CLOSEWINDOW: g->quit = TRUE; break;
            case IDCMP_REFRESHWINDOW:
                GT_BeginRefresh(g->l.w);
                frames(g); list_draw(&g->l); preview(g); set_status(g, g->status);
                GT_EndRefresh(g->l.w, TRUE);
                break;
            case IDCMP_MOUSEBUTTONS: if (code == SELECTDOWN) click(g, mx, my, qual); break;
            case IDCMP_GADGETDOWN: case IDCMP_MOUSEMOVE:
                if (gad == g->l.scroll) { g->l.top = code; list_draw(&g->l); }
                break;
            case IDCMP_GADGETUP:
                if (gad == g->l.scroll) { g->l.top = code; list_draw(&g->l); }
                else gadget(g, gad);
                break;
            case IDCMP_RAWKEY:
                if (code == 0x4C) move_to(g, g->cur - 1, shift);
                if (code == 0x4D) move_to(g, g->cur + 1, shift);
                if (code == 0x7A) { g->l.top -= 3; list_update(&g->l); }
                if (code == 0x7B) { g->l.top += 3; list_update(&g->l); }
                break;
            case IDCMP_VANILLAKEY:
                if (code == ' ' && g->cur >= 0) {
                    LONG k;
                    BOOL on = !g->row[g->cur]->tick;
                    for (k = 0; k < g->l.total; k++) if (g->row[k]->sel) set_tick(g, g->row[k], on);
                    list_draw(&g->l);
                    show_counts(g);
                } else if (code == 1) {                       /* Ctrl-A: select every line */
                    LONG k;
                    for (k = 0; k < g->l.total; k++) g->row[k]->sel = 1;
                    list_draw(&g->l);
                    show_counts(g);
                }
                break;
            }
        }
    }
out:
    if (g->l.w) CloseWindow(g->l.w);
    if (g->gl) FreeGadgets(g->gl);
    mem_free(g->row);
    if (g->s) { swap_free(g->s); mem_free(g->s); }
    env_close(g->e);
    mem_free(g);
    return rc;
}
