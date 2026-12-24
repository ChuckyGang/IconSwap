/*
 * swap.c - the collection of GlowIcons, the icons to replace, and what to
 * do with them.
 *
 * Before an icon is written, the old file goes into IconSwapGlow.undo<n> in
 * the directory that was fixed (one file per replacement run), so a run can
 * be taken back, also after a crash in the middle.  Format, big endian:
 *   "ISU1", then for every icon: UWORD path length, path (relative),
 *   ULONG size, the old file, ULONG CRC-32 of the new file, ULONG CRC-32
 *   of this record so far.
 */
#include "iconswapglow.h"
#include "locale_support.h"

struct Block { struct Block *next; ULONG used; char mem[8000]; };

static char *keep(struct Block **chain, const char *str)
{
    ULONG l = strlen(str) + 1;
    struct Block *b = *chain;
    if (!b || b->used + l > sizeof(b->mem)) {
        b = (struct Block *)mem_alloc(sizeof(struct Block));
        if (!b) return NULL;
        b->next = *chain;
        *chain = b;
    }
    memcpy(b->mem + b->used, str, l);
    b->used += l;
    return b->mem + b->used - l;
}

static BOOL grow(void ***list, ULONG n, ULONG *room)
{
    void **p;
    ULONG want = *room ? *room * 2 : 128;
    if (n < *room) return TRUE;
    p = (void **)mem_alloc(want * sizeof(void *));
    if (!p) return FALSE;
    if (*list) { memcpy(p, *list, n * sizeof(void *)); mem_free(*list); }
    *list = p;
    *room = want;
    return TRUE;
}

UBYTE type_kind(UBYTE type)
{
    switch (type) {
    case ICT_DRAWER:  return K_DRAWERS;
    case ICT_TOOL:    return K_PROGRAMS;
    case ICT_PROJECT: return K_DOCUMENTS;
    case ICT_DISK: case ICT_TRASH: return K_DISKS;
    }
    return 0;
}

/* The default icons are ordinary files in a drawer of their own, so they can
 * also be put there by hand.  The name says what a file is for: some drawer
 * pictures come as program icons. */
static const char *const defname[ICT_TRASH + 1] = {
    NULL, "def_disk.info", "def_drawer.info", "def_tool.info", "def_project.info", "def_trashcan.info"
};

static void load_default(Swap *s, UBYTE type)
{
    char dir[IS_PATHLEN];
    Coll *c = &s->def[type];
    Icon ic;
    ULONG len;
    UBYTE *d;
    memset(c, 0, sizeof(*c));
    plat_defdir(dir, sizeof(dir));
    is_join(s->defpath[type], IS_PATHLEN, dir, defname[type]);
    d = plat_load(s->defpath[type], &len);
    if (d && icon_parse(&ic, d, len) && ic.fmt == FMT_GLOW && ic.img1.len) {
        c->path = s->defpath[type];
        c->name = is_basename(c->path);
        c->type = type;
        c->crc = icon_piccrc(&ic);
    }
    mem_free(d);
}

void swap_init(Swap *s)
{
    UBYTE t;
    memset(s, 0, sizeof(*s));
    for (t = 1; t <= ICT_TRASH; t++) load_default(s, t);
}

BOOL swap_set_default(Swap *s, UBYTE type, const Coll *c)
{
    char dir[IS_PATHLEN];
    ULONG len;
    UBYTE *d = plat_load(c->path, &len);
    BOOL ok;
    if (!d) return FALSE;
    plat_defdir(dir, sizeof(dir));
    ok = plat_mkdir(dir) && plat_save(s->defpath[type], d, len);
    mem_free(d);
    if (ok) load_default(s, type);
    return ok;
}

static void free_blocks(struct Block **chain)
{
    struct Block *b, *next;
    for (b = *chain; b; b = next) { next = b->next; mem_free(b); }
    *chain = NULL;
}

void swap_free_items(Swap *s)
{
    ULONG i;
    for (i = 0; i < s->nitem; i++) mem_free(s->item[i]);
    mem_free(s->item);
    free_blocks(&s->iblocks);
    s->item = NULL; s->nitem = s->aitem = 0;
    s->nglow = s->nbad = 0;
}

void swap_free_coll(Swap *s)
{
    ULONG i;
    for (i = 0; i < s->nitem; i++) { s->item[i]->coll = NULL; s->item[i]->how = HOW_NONE; s->item[i]->tick = 0; }
    for (i = 0; i < s->ncoll; i++) mem_free(s->coll[i]);
    mem_free(s->coll);
    free_blocks(&s->cblocks);
    memset(s->bucket, 0, sizeof(s->bucket));
    s->coll = NULL; s->ncoll = s->acoll = 0;
}

void swap_free(Swap *s)
{
    swap_free_items(s);
    swap_free_coll(s);
}

/* ---- walking a directory tree ------------------------------------------- */
struct Dir { struct Dir *next; char path[1]; };      /* relative to the top */
enum { W_SCAN, W_GLOW, W_PLANAR, W_DOTS };             /* old icons, or: GlowIcons / icons with a
                                                    * planar picture into coll, GlowIcons without */
struct Walk {
    Swap *s;
    const char *top;
    struct Dir *todo, *cur;
    BOOL nomem;
    UBYTE what;
    UBYTE n;
    ULONG count;
    char rel[IS_PATHLEN], full[IS_PATHLEN], dir[IS_PATHLEN];
};

static BOOL is_info(const char *name)
{
    ULONG l = strlen(name);
    return l > 5 && !is_stricmp(name + l - 5, ".info");
}

static void look_at(struct Walk *w, const char *name)
{
    Swap *s = w->s;
    Icon ic;
    ULONG len;
    UBYTE *d = plat_load(w->full, &len);
    if (!d || !icon_parse(&ic, d, len)) {
        if (w->what == W_SCAN) s->nbad++;
    } else if (w->what == W_GLOW || w->what == W_PLANAR) {
        if ((w->what == W_GLOW ? ic.fmt == FMT_GLOW && ic.img1.len : icon_has_planar(&ic)) && type_kind(ic.type)) {
            Coll *c = (Coll *)mem_alloc(sizeof(Coll));
            if (c && grow((void ***)&s->coll, s->ncoll, &s->acoll) && (c->path = keep(&s->cblocks, w->full)) != NULL) {
                c->name = is_basename(c->path);
                c->hash = is_hash(name);
                c->crc = icon_piccrc(&ic);
                c->type = ic.type;
                c->dir = w->n;
                s->coll[s->ncoll++] = c;
            } else { mem_free(c); w->nomem = TRUE; }
        }
    } else if (w->what == W_SCAN && (ic.fmt == FMT_GLOW || ic.fmt == FMT_TRUECOL)) {
        s->nglow++;
    } else if (type_kind(ic.type) && (w->what == W_SCAN || (ic.fmt == FMT_GLOW && !icon_has_planar(&ic)))) {
        Item *t = (Item *)mem_alloc(sizeof(Item));
        if (t && grow((void ***)&s->item, s->nitem, &s->aitem) && (t->path = keep(&s->iblocks, w->rel)) != NULL) {
            t->name = is_basename(t->path);
            t->hash = is_hash(name);
            t->type = ic.type;
            t->kind = type_kind(ic.type);
            t->fmt = ic.fmt;
            s->item[s->nitem++] = t;
        } else { mem_free(t); w->nomem = TRUE; }
    }
    mem_free(d);
}

static BOOL walk_entry(void *ud, const char *name, BOOL isdir)
{
    struct Walk *w = (struct Walk *)ud;
    if (strlen(w->top) + strlen(w->cur->path) + strlen(name) + 3 > IS_PATHLEN) return TRUE;
    is_join(w->rel, sizeof(w->rel), w->cur->path, name);
    if (isdir) {
        struct Dir *d = (struct Dir *)mem_alloc(sizeof(struct Dir) + strlen(w->rel));
        if (!d) { w->nomem = TRUE; return FALSE; }
        strcpy(d->path, w->rel);
        d->next = w->todo;
        w->todo = d;
    } else if (is_info(name)) {
        is_join(w->full, sizeof(w->full), w->top, w->rel);
        look_at(w, name);
        w->count++;
        if (w->nomem) return FALSE;
        if (w->s->progress && !w->s->progress(w->s->ud, w->rel, w->count)) { w->s->stopped = TRUE; return FALSE; }
    }
    return TRUE;
}

static BOOL walk(Swap *s, const char *top, UBYTE what, UBYTE n)
{
    struct Walk *w = (struct Walk *)mem_alloc(sizeof(struct Walk));
    BOOL first = TRUE, ok = TRUE;
    if (!w) return FALSE;
    w->s = s; w->top = top; w->what = what; w->n = n;
    s->stopped = FALSE;
    w->todo = (struct Dir *)mem_alloc(sizeof(struct Dir));
    while (w->todo) {
        w->cur = w->todo;
        w->todo = w->cur->next;
        if (!s->stopped && !w->nomem) {
            BOOL r;
            is_join(w->dir, sizeof(w->dir), top, w->cur->path);
            r = plat_scandir(w->dir, walk_entry, w);
            if (first && !r) ok = FALSE;
            first = FALSE;
        }
        mem_free(w->cur);
    }
    if (w->nomem) ok = FALSE;
    mem_free(w);
    return ok;
}

BOOL swap_collect(Swap *s, const char *dir, UBYTE n) { return walk(s, dir, W_GLOW, n); }

/* by drawer, then by name, so the list reads like the disk */
static int item_cmp(const Item *a, const Item *b)
{
    const char *x = a->path, *y = b->path;
    for (;;) {
        UBYTE p = *x == '/' ? 1 : is_upper((UBYTE)*x), q = *y == '/' ? 1 : is_upper((UBYTE)*y);
        if (p != q) return (int)p - (int)q;
        if (!p) return 0;
        x++; y++;
    }
}

BOOL swap_scan(Swap *s, const char *root)
{
    BOOL ok;
    ULONG gap, i, k;
    swap_free_items(s);
    is_strlcpy(s->root, root, sizeof(s->root));
    ok = walk(s, s->root, W_SCAN, 0);
    for (gap = s->nitem / 2; gap; gap /= 2)
        for (i = gap; i < s->nitem; i++) {
            Item *t = s->item[i];
            for (k = i; k >= gap && item_cmp(s->item[k - gap], t) > 0; k -= gap) s->item[k] = s->item[k - gap];
            s->item[k] = t;
        }
    return ok;
}

/* ---- matching ----------------------------------------------------------- */

/* How many drawers above the icon have the same name in both paths. */
static ULONG same_parents(const char *a, const char *b)
{
    ULONG i = strlen(a), k = strlen(b), n = 0;
    while (i && k && is_upper((UBYTE)a[i - 1]) == is_upper((UBYTE)b[k - 1])) {
        i--; k--;
        if (a[i] == '/' || a[i] == ':') n++;
    }
    return n;
}

static Coll *find_name(Swap *s, const char *name, ULONG hash, UBYTE type, const char *path)
{
    Coll *best = NULL, *c;
    ULONG score, bs = 0;
    for (c = s->bucket[hash & 255]; c; c = c->next) {
        if (c->hash != hash || c->type != type || is_stricmp(c->name, name)) continue;
        if (best && c->dir != best->dir) break;            /* the first collection wins */
        score = path ? same_parents(c->path, path) + 1 : 1;
        if (score > bs) { bs = score; best = c; }
    }
    return best;
}

/* The user's own default first, then what the collection has. */
Coll *swap_generic(Swap *s, UBYTE type)
{
    Coll *c = NULL;
    if (!type || type > ICT_TRASH) return NULL;
    if (s->def[type].path) return &s->def[type];
    if (type == ICT_DISK) c = find_name(s, "def_harddisk.info", is_hash("def_harddisk.info"), type, NULL);
    return c ? c : find_name(s, defname[type], is_hash(defname[type]), type, NULL);
}

static void make_buckets(Swap *s)
{
    ULONG i;
    memset(s->bucket, 0, sizeof(s->bucket));
    for (i = s->ncoll; i-- > 0; ) {                        /* backwards: keeps the order */
        Coll *c = s->coll[i];
        c->next = s->bucket[c->hash & 255];
        s->bucket[c->hash & 255] = c;
    }
}

void swap_match(Swap *s, UBYTE generic)
{
    ULONG i;
    UBYTE t;
    Coll *gen[ICT_TRASH + 1];
    make_buckets(s);
    for (t = 0; t <= ICT_TRASH; t++) gen[t] = swap_generic(s, t);
    for (i = 0; i < s->nitem; i++) {
        Item *it = s->item[i];
        Coll *was;
        if (it->coll && !it->coll->path) { it->coll = NULL; it->how = HOW_NONE; it->tick = 0; }   /* a default that was cleared */
        was = it->coll;
        if (it->done || it->how == HOW_PICKED) continue;      /* the user's choice stays */
        it->how = HOW_NONE;
        it->coll = find_name(s, it->name, it->hash, it->type, it->path);
        if (it->coll) it->how = HOW_NAME;
        else if ((generic & it->kind) && gen[it->type]) { it->coll = gen[it->type]; it->how = HOW_GENERIC; }
        if (it->coll != was) it->tick = it->coll && it->fmt == FMT_OLD;         /* NewIcons have colours: ask first */
    }
}

BOOL swap_clear_default(Swap *s, UBYTE type)
{
    if (s->def[type].path && !plat_delete(s->defpath[type])) return FALSE;
    load_default(s, type);
    return TRUE;
}

LONG swap_fill_defaults(Swap *s, const char *dir)
{
    Swap *f = (Swap *)mem_alloc(sizeof(Swap));
    LONG n = -1;
    UBYTE t;
    ULONG i;
    if (!f) return -1;
    f->progress = s->progress;
    f->ud = s->ud;
    if (swap_collect(f, dir, 0)) {
        n = 0;
        for (t = 1; t <= ICT_TRASH && !f->stopped; t++) {
            Coll *c = NULL;
            if (s->def[t].path) continue;
            for (i = 0; i < f->ncoll; i++) {
                if (t == ICT_DISK && !is_stricmp(f->coll[i]->name, "def_harddisk.info")) { c = f->coll[i]; break; }
                if (!c && !is_stricmp(f->coll[i]->name, defname[t])) c = f->coll[i];
            }
            if (!c) continue;
            if (!swap_set_default(s, t, c)) { n = -1; break; }
            n++;
        }
    }
    swap_free(f);
    mem_free(f);
    return n;
}

/* ---- replace and undo ------------------------------------------------------ */
static void pl(UBYTE *p, ULONG v) { p[0] = (UBYTE)(v >> 24); p[1] = (UBYTE)(v >> 16); p[2] = (UBYTE)(v >> 8); p[3] = (UBYTE)v; }
static ULONG gl(const UBYTE *p) { return ((ULONG)p[0] << 24) | ((ULONG)p[1] << 16) | ((ULONG)p[2] << 8) | p[3]; }

static void undo_name(char *buf, const char *root, ULONG n)
{
    char f[32];
    snprintf(f, sizeof(f), "IconSwapGlow.undo%lu", (unsigned long)n);
    is_join(buf, IS_PATHLEN, root, f);
}

static BOOL write_record(PFile *f, const char *path, const UBYTE *old, ULONG len, ULONG newcrc)
{
    UBYTE h[6];
    ULONG l = strlen(path), crc;
    BOOL ok;
    h[0] = (UBYTE)(l >> 8); h[1] = (UBYTE)l;
    crc = is_crc32(0, h, 2);
    ok = pf_write(f, h, 2) && pf_write(f, path, l);
    crc = is_crc32(crc, path, l);
    pl(h, len);
    crc = is_crc32(crc, h, 4);
    ok = ok && pf_write(f, h, 4) && pf_write(f, old, len);
    crc = is_crc32(crc, old, len);
    pl(h, newcrc);
    crc = is_crc32(crc, h, 4);
    ok = ok && pf_write(f, h, 4);
    pl(h, crc);
    return ok && pf_write(f, h, 4);
}

static void why(char *err, ULONG size, const char *path, const char *text)
{
    char e[100];
    if (err[0]) return;                                  /* keep the first */
    if (!text) { plat_error(e, sizeof(e)); text = e; }
    snprintf(err, size, "%s: %s", path, text);
}

/* The new file, checked by reading its parts back out of it. */
static UBYTE *make_new(const Icon *old, const Icon *pic, const Icon *planar, ULONG *len)
{
    Icon chk, made;
    ULONG l;
    UBYTE *n, *m = NULL;
    /* a GlowIcon with only a dot for older systems must not cost the icon
     * the planar picture it has */
    if (!planar && !icon_has_planar(pic)) {
        if (icon_has_planar(old)) planar = old;
        else if ((m = icon_make_planar(pic, &l)) != NULL && icon_parse(&made, m, l)) planar = &made;
    }
    n = icon_swap(old, pic, planar, len);
    mem_free(m);
    if (!n) return NULL;
    if (icon_parse(&chk, n, *len) && chk.type == old->type && chk.fmt == pic->fmt &&
        icon_piccrc(&chk) == icon_piccrc(pic) && chk.deftool.len == old->deftool.len &&
        chk.drawer.len == old->drawer.len && chk.drawer2.len == old->drawer2.len) return n;
    mem_free(n);
    return NULL;
}

/* Write and read back; puts the old file back if that fails. */
static BOOL store(const char *path, const UBYTE *d, ULONG len, const UBYTE *old, ULONG oldlen)
{
    UBYTE *back = NULL;
    ULONG n = 0;
    BOOL ok = plat_save(path, d, len);
    if (ok) {
        back = plat_load(path, &n);
        ok = back && n == len && !memcmp(back, d, len);
        mem_free(back);
    }
    if (!ok) plat_save(path, old, oldlen);
    return ok;
}

ULONG swap_apply(Swap *s, UBYTE kinds, ULONG *failed, char *err, ULONG errsize)
{
    char *path = (char *)mem_alloc(IS_PATHLEN), *undo = (char *)mem_alloc(IS_PATHLEN);
    ULONG i, n = 0, done = 0, srclen = 0;
    UBYTE *src = NULL;
    Coll *srcof = NULL;
    PFile *f = NULL;
    *failed = 0; err[0] = 0;
    s->stopped = FALSE;
    if (!path || !undo) goto out;
    do undo_name(undo, s->root, ++n); while (plat_exists(undo));
    for (i = 0; i < s->nitem; i++) {
        Item *t = s->item[i];
        Icon oi, pi;
        UBYTE *old = NULL, *new = NULL;
        ULONG oldlen, newlen;
        BOOL ok = FALSE;
        if (!t->tick || (!t->coll && !s->planar) || t->done || !(t->kind & kinds)) continue;
        if (s->progress && !s->progress(s->ud, t->path, done)) { s->stopped = TRUE; break; }
        if (t->coll && srcof != t->coll) {
            mem_free(src);
            src = plat_load(t->coll->path, &srclen);
            srcof = src ? t->coll : NULL;
        }
        is_join(path, IS_PATHLEN, s->root, t->path);
        old = plat_load(path, &oldlen);
        if (!old) why(err, errsize, t->path, NULL);
        else if (t->coll && !src) why(err, errsize, t->coll->path, NULL);
        else if (!icon_parse(&oi, old, oldlen) || oi.type != t->type || (t->coll && !icon_parse(&pi, src, srclen)) ||
                 (new = s->planar ? make_new(&oi, &oi, t->coll ? &pi : NULL, &newlen) : make_new(&oi, &pi, NULL, &newlen)) == NULL) why(err, errsize, t->path, GS(MSG_ERR_ICON));
        else {
            if (!f) {
                f = pf_append(undo);
                if (f && !pf_write(f, "ISU1", 4)) { pf_close(f); f = NULL; }
            } else f = pf_append(undo);
            /* closed every time: what is in it must be on the disk before
             * the icon changes */
            if (!f) { why(err, errsize, undo, NULL); mem_free(old); mem_free(new); (*failed)++; break; }
            ok = write_record(f, t->path, old, oldlen, is_crc32(0, new, newlen));
            if (!pf_close(f)) ok = FALSE;
            if (!ok) { why(err, errsize, undo, NULL); mem_free(old); mem_free(new); (*failed)++; break; }
            ok = store(path, new, newlen, old, oldlen);
            if (!ok) why(err, errsize, t->path, NULL);
        }
        mem_free(old);
        mem_free(new);
        if (ok) { t->done = 1; t->tick = 0; done++; }
        else (*failed)++;
    }
out:
    mem_free(src);
    mem_free(path);
    mem_free(undo);
    return done;
}

LONG swap_add_planar(Swap *s, const char *root, const char *old, ULONG *failed, char *err, ULONG errsize)
{
    Swap *f = (Swap *)mem_alloc(sizeof(Swap));
    LONG n = -1;
    ULONG i;
    *failed = 0; err[0] = 0;
    s->stopped = FALSE;
    if (!f) { plat_error(err, errsize); return -1; }
    f->progress = s->progress;
    f->ud = s->ud;
    f->planar = TRUE;
    is_strlcpy(f->root, root, sizeof(f->root));
    if (old && !walk(f, old, W_PLANAR, 0)) why(err, errsize, old, NULL);
    else if (!f->stopped && !walk(f, f->root, W_DOTS, 0)) why(err, errsize, root, NULL);
    else if (!f->stopped) {
        make_buckets(f);
        for (i = 0; i < f->nitem; i++) {
            Item *t = f->item[i];
            t->coll = find_name(f, t->name, t->hash, t->type, t->path);
            t->tick = 1;
        }
        n = (LONG)swap_apply(f, 0xFF, failed, err, errsize);
    }
    s->stopped = f->stopped;
    swap_free(f);
    mem_free(f);
    return n;
}

BOOL swap_can_undo(const char *root)
{
    char *u = (char *)mem_alloc(IS_PATHLEN);
    BOOL yes = FALSE;
    if (u && root[0]) { undo_name(u, root, 1); yes = plat_exists(u); }
    mem_free(u);
    return yes;
}

LONG swap_undo(Swap *s, const char *root, ULONG *failed, char *err, ULONG errsize)
{
    char *path = (char *)mem_alloc(IS_PATHLEN), *undo = (char *)mem_alloc(IS_PATHLEN), *rel = (char *)mem_alloc(IS_PATHLEN);
    ULONG n = 0, len = 0, pos = 4, crc, l, size;
    UBYTE *d = NULL;
    LONG done = -1;
    *failed = 0; err[0] = 0;
    if (!path || !undo || !rel) goto out;
    do undo_name(undo, root, ++n); while (plat_exists(undo));
    if (n == 1) goto out;
    undo_name(undo, root, n - 1);
    d = plat_load(undo, &len);
    if (!d) { why(err, errsize, undo, NULL); (*failed)++; done = 0; goto out; }
    done = 0;
    if (len < 4 || memcmp(d, "ISU1", 4)) { why(err, errsize, undo, GS(MSG_ERR_UNDO)); (*failed)++; goto out; }
    /* A last record that was cut off (crash, disk full) belongs to an icon
     * that was not touched yet. */
    while (pos + 2 <= len) {
        Icon oi, ci;
        const UBYTE *old;
        UBYTE *cur, *mix = NULL;
        ULONG curlen, mixlen;
        BOOL ok;
        l = ((ULONG)d[pos] << 8) | d[pos + 1];
        if (!l || l >= IS_PATHLEN || pos + 2 + l + 4 > len) break;
        size = gl(d + pos + 2 + l);
        if (size > ICON_MAX || pos + 2 + l + 4 + size + 8 > len) break;
        crc = is_crc32(0, d + pos, 2 + l + 4 + size + 4);
        old = d + pos + 2 + l + 4;
        if (crc != gl(old + size + 4)) break;
        memcpy(rel, d + pos + 2, l); rel[l] = 0;
        is_join(path, IS_PATHLEN, root, rel);
        if (s->progress) s->progress(s->ud, rel, (ULONG)done);
        cur = plat_load(path, &curlen);
        if (!cur) { why(err, errsize, rel, NULL); ok = FALSE; }       /* deleted since: leave it */
        else {
            /* moved or edited since?  Then only the picture goes back. */
            if (is_crc32(0, cur, curlen) != gl(old + size) && !(curlen == size && !memcmp(cur, old, size)) &&
                icon_parse(&ci, cur, curlen) && icon_parse(&oi, old, size) && oi.type == ci.type)
                mix = make_new(&ci, &oi, &oi, &mixlen);
            ok = mix ? store(path, mix, mixlen, cur, curlen) : store(path, old, size, cur, curlen);
            if (!ok) why(err, errsize, rel, NULL);
        }
        mem_free(cur);
        mem_free(mix);
        if (ok) done++; else (*failed)++;
        pos += 2 + l + 4 + size + 8;
    }
    if (!*failed) plat_delete(undo);
out:
    mem_free(d);
    mem_free(path); mem_free(undo); mem_free(rel);
    return done;
}

/* ---- a pack: GlowIcons only -------------------------------------------------- */
static BOOL one_entry(void *ud, const char *name, BOOL isdir) { (void)name; (void)isdir; *(BOOL *)ud = TRUE; return FALSE; }

/* Make the drawers of a file's path, from position `from` on.  last: the
 * drawer of the file before, which mostly is the same one. */
static BOOL make_dirs(char *path, ULONG from, char *last)
{
    ULONG i, l = strlen(path);
    while (l && path[l - 1] != '/') l--;
    if (l <= from || (strlen(last) == l && !memcmp(last, path, l))) return TRUE;
    for (i = from; path[i]; i++)
        if (path[i] == '/') {
            BOOL ok;
            path[i] = 0;
            ok = plat_mkdir(path);
            path[i] = '/';
            if (!ok) return FALSE;
        }
    memcpy(last, path, l);
    last[l] = 0;
    return TRUE;
}

static BOOL export_one(const char *src, UBYTE type, char *dst, ULONG from, char *last, char *err, ULONG errsize)
{
    Icon ic;
    ULONG len, outlen;
    UBYTE *d = plat_load(src, &len), *out = NULL;
    BOOL ok = FALSE;
    if (d && icon_parse(&ic, d, len) && (out = icon_export(&ic, type, &outlen)) != NULL) {
        ok = make_dirs(dst, from, last) && plat_save(dst, out, outlen);
        if (!ok) why(err, errsize, dst, NULL);
    } else why(err, errsize, src, d ? GS(MSG_ERR_ICON) : NULL);
    mem_free(out);
    mem_free(d);
    return ok;
}

/* The same name with the same picture goes in once.  But when the name has
 * several pictures all of them do: then the drawer says which one is right. */
static BOOL wanted(Swap *f, const Coll *c)
{
    const Coll *o;
    BOOL before = TRUE, twice = FALSE;
    for (o = f->bucket[c->hash & 255]; o; o = o->next) {
        if (o == c) { before = FALSE; continue; }
        if (o->hash != c->hash || o->type != c->type || is_stricmp(o->name, c->name)) continue;
        if (o->crc != c->crc) return TRUE;
        if (before) twice = TRUE;
    }
    return !twice;
}

LONG swap_export(Swap *s, const char *from, char *to, ULONG tosize, ULONG *failed, char *err, ULONG errsize)
{
    Swap *f = (Swap *)mem_alloc(sizeof(Swap));
    char *dst = (char *)mem_alloc(IS_PATHLEN), *last = (char *)mem_alloc(IS_PATHLEN);
    BOOL used = FALSE;
    LONG n = -1;
    ULONG i, top, start;
    UBYTE t;
    *failed = 0;
    err[0] = 0;
    s->stopped = FALSE;
    if (!f || !dst || !last) goto out;
    f->progress = s->progress;
    f->ud = s->ud;
    if (!swap_collect(f, from, 0)) { why(err, errsize, from, NULL); goto out; }
    if (f->stopped) { s->stopped = TRUE; goto out; }
    if (!f->ncoll) { is_strlcpy(err, GS(MSG_NO_GLOW), errsize); goto out; }
    if (plat_exists(to)) {
        if (!plat_scandir(to, one_entry, &used)) { why(err, errsize, to, NULL); goto out; }
        for (i = 1; used; i++) {                            /* never into something that is there */
            char name[24];
            if (i == 1) strcpy(name, "IconPack"); else snprintf(name, sizeof(name), "IconPack%lu", (unsigned long)i);
            is_join(dst, IS_PATHLEN, to, name);
            if (!plat_exists(dst)) { is_strlcpy(to, dst, tosize); break; }
        }
    }
    if (!plat_mkdir(to)) { why(err, errsize, to, NULL); goto out; }
    n = 0;
    start = strlen(to) + 1;
    for (t = 1; t <= ICT_TRASH; t++) {
        if (!s->def[t].path) continue;
        is_join(dst, IS_PATHLEN, to, defname[t]);
        if (export_one(s->def[t].path, t, dst, start, last, err, errsize)) n++; else (*failed)++;
    }
    top = strlen(from);
    make_buckets(f);
    for (i = 0; i < f->ncoll; i++) {
        Coll *c = f->coll[i];
        const char *rel = c->path + top;
        if (*rel == '/') rel++;
        for (t = 1; t <= ICT_TRASH; t++)                    /* the user's default replaces it */
            if (s->def[t].path && (!is_stricmp(c->name, defname[t]) ||
                (t == ICT_DISK && !is_stricmp(c->name, "def_harddisk.info")))) break;
        if (t <= ICT_TRASH || !wanted(f, c)) continue;
        if (strlen(to) + strlen(rel) + 2 > IS_PATHLEN) { (*failed)++; continue; }
        is_join(dst, IS_PATHLEN, to, rel);
        if (export_one(c->path, c->type, dst, start, last, err, errsize)) n++; else (*failed)++;
        if (s->progress && !s->progress(s->ud, rel, (ULONG)n)) { s->stopped = TRUE; break; }
    }
out:
    if (n < 0 && !err[0] && !s->stopped) plat_error(err, errsize);
    if (f) { swap_free(f); mem_free(f); }
    mem_free(last);
    mem_free(dst);
    return n;
}
