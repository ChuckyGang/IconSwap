/* draw.c - see draw.h. */
#ifdef ICONSWAPGLOW_HOST
#include "amiga_compat.h"
#endif
#include "iconswapglow.h"
#include "draw.h"
#include "version.h"

#ifndef ICONSWAPGLOW_HOST
extern struct GfxBase *GfxBase;
#define HAVE_WCP (GfxBase->LibNode.lib_Version >= 40)
#else
#define HAVE_WCP 1
#endif

Env *env_open(void)
{
    Env *e = (Env *)mem_alloc(sizeof(Env));
    LONG i;
    if (!e) return NULL;
    for (i = 0; i < 4096; i++) e->pens[i] = -1;
    e->scr = LockPubScreen(NULL);
    if (!e->scr) { mem_free(e); return NULL; }
    e->dri = GetScreenDrawInfo(e->scr);
    e->vi = GetVisualInfoA(e->scr, NULL);
    if (!e->dri || !e->vi) { env_close(e); return NULL; }
    e->pen = e->dri->dri_Pens;
    e->fh = e->scr->Font->ta_YSize;
    e->base = e->scr->RastPort.Font ? e->scr->RastPort.Font->tf_Baseline : e->fh - 2;
    e->cw = e->scr->RastPort.Font ? e->scr->RastPort.Font->tf_XSize : 8;
    if (!e->cw) e->cw = 8;
    e->bl = e->scr->WBorLeft;
    e->bt = (UWORD)(e->scr->WBorTop + e->fh + 1);
    e->br = e->scr->WBorRight;
    e->bb = e->scr->WBorBottom;
    return e;
}

void env_close(Env *e)
{
    LONG i;
    if (!e) return;
    for (i = 0; i < 4096; i++) if (e->pens[i] >= 0) ReleasePen(e->scr->ViewPort.ColorMap, e->pens[i]);
    if (e->vi) FreeVisualInfo(e->vi);
    if (e->dri) FreeScreenDrawInfo(e->scr, e->dri);
    UnlockPubScreen(NULL, e->scr);
    mem_free(e);
}

struct Gadget *mk(Env *e, struct Gadget *prev, ULONG kind, const char *label, UWORD id, ULONG flags,
                  LONG x, LONG y, LONG w, LONG h, ULONG t1, IPTR d1, ULONG t2, IPTR d2, ULONG t3, IPTR d3)
{
    struct NewGadget ng;
    struct TagItem t[4];
    if (!prev) return NULL;
    memset(&ng, 0, sizeof(ng));
    ng.ng_VisualInfo = e->vi;
    ng.ng_TextAttr = e->scr->Font;
    ng.ng_LeftEdge = (WORD)x; ng.ng_TopEdge = (WORD)y; ng.ng_Width = (WORD)w; ng.ng_Height = (WORD)h;
    ng.ng_GadgetText = (UBYTE *)label;
    ng.ng_GadgetID = id;
    ng.ng_Flags = flags;
    t[0].ti_Tag = t1 ? t1 : TAG_IGNORE; t[0].ti_Data = d1;
    t[1].ti_Tag = t2 ? t2 : TAG_IGNORE; t[1].ti_Data = d2;
    t[2].ti_Tag = t3 ? t3 : TAG_IGNORE; t[2].ti_Data = d3;
    t[3].ti_Tag = TAG_DONE; t[3].ti_Data = 0;
    return CreateGadgetA(kind, prev, &ng, t);
}

struct Gadget *mk_scroller(Env *e, struct Gadget *prev, UWORD id, LONG x, LONG y, LONG h)
{
    struct NewGadget ng;
    struct TagItem t[5];
    if (!prev) return NULL;
    memset(&ng, 0, sizeof(ng));
    ng.ng_VisualInfo = e->vi;
    ng.ng_TextAttr = e->scr->Font;
    ng.ng_LeftEdge = (WORD)x; ng.ng_TopEdge = (WORD)y; ng.ng_Width = SCROLLW; ng.ng_Height = (WORD)h;
    ng.ng_GadgetID = id;
    t[0].ti_Tag = PGA_Freedom;  t[0].ti_Data = LORIENT_VERT;
    t[1].ti_Tag = GTSC_Arrows;  t[1].ti_Data = 8;
    t[2].ti_Tag = GA_RelVerify; t[2].ti_Data = TRUE;
    t[3].ti_Tag = GA_Immediate; t[3].ti_Data = TRUE;
    t[4].ti_Tag = TAG_DONE;     t[4].ti_Data = 0;
    return CreateGadgetA(SCROLLER_KIND, prev, &ng, t);
}

struct Window *win_open(Env *e, const char *title, LONG w, LONG h, struct Gadget *gl)
{
    struct TagItem t[10];
    struct Window *win;
    LONG i = 0;
    t[i].ti_Tag = WA_Left;      t[i++].ti_Data = (ULONG)(e->scr->Width > w ? (e->scr->Width - w) / 2 : 0);
    t[i].ti_Tag = WA_Top;       t[i++].ti_Data = (ULONG)(e->scr->Height > h ? (e->scr->Height - h) / 2 : 0);
    t[i].ti_Tag = WA_Width;     t[i++].ti_Data = (ULONG)w;
    t[i].ti_Tag = WA_Height;    t[i++].ti_Data = (ULONG)h;
    t[i].ti_Tag = WA_Title;     t[i++].ti_Data = (IPTR)title;
    t[i].ti_Tag = WA_Gadgets;   t[i++].ti_Data = (IPTR)gl;
    t[i].ti_Tag = WA_PubScreen; t[i++].ti_Data = (IPTR)e->scr;
    t[i].ti_Tag = WA_IDCMP;     t[i++].ti_Data = IDCMP_CLOSEWINDOW | IDCMP_GADGETUP | IDCMP_GADGETDOWN |
                                                 IDCMP_MOUSEMOVE | IDCMP_MOUSEBUTTONS | IDCMP_RAWKEY |
                                                 IDCMP_VANILLAKEY | IDCMP_REFRESHWINDOW;
    t[i].ti_Tag = WA_Flags;     t[i++].ti_Data = WFLG_DRAGBAR | WFLG_DEPTHGADGET | WFLG_CLOSEGADGET |
                                                 WFLG_ACTIVATE | WFLG_SMART_REFRESH | WFLG_RMBTRAP;
    t[i].ti_Tag = TAG_DONE;     t[i].ti_Data = 0;
    win = OpenWindowTagList(NULL, t);
    if (win) GT_RefreshWindow(win, NULL);
    return win;
}

void gad_set(struct Gadget *g, struct Window *w, ULONG tag, IPTR data)
{
    struct TagItem t[2];
    t[0].ti_Tag = tag; t[0].ti_Data = data;
    t[1].ti_Tag = TAG_DONE; t[1].ti_Data = 0;
    if (g) GT_SetGadgetAttrsA(g, w, NULL, t);
}

/* Not GTCB_Checked: reading attributes back needs gadtools V39. */
BOOL gad_checked(struct Gadget *g, struct Window *w) { (void)w; return (g->Flags & GFLG_SELECTED) != 0; }
const char *gad_string(struct Gadget *g) { return (const char *)((struct StringInfo *)g->SpecialInfo)->Buffer; }

LONG ask(struct Window *w, const char *body, const char *gadgets)
{
    struct EasyStruct es;
    es.es_StructSize   = sizeof(es);
    es.es_Flags        = 0;
    es.es_Title        = (UBYTE *)ICONSWAPGLOW_VERTITLE;
    es.es_TextFormat   = (UBYTE *)body;
    es.es_GadgetFormat = (UBYTE *)gadgets;
    return EasyRequestArgs(w, &es, NULL, NULL);
}

/* ---- drawing ---------------------------------------------------------- */
LONG textw(Env *e, const char *s) { return TextLength(&e->scr->RastPort, (CONST_STRPTR)s, strlen(s)); }

void fill(struct RastPort *rp, LONG pen, LONG x, LONG y, LONG w, LONG h)
{
    if (w < 1 || h < 1) return;
    SetAPen(rp, pen);
    RectFill(rp, x, y, x + w - 1, y + h - 1);
}

void box(Env *e, struct RastPort *rp, LONG x, LONG y, LONG w, LONG h)
{
    LONG x1 = x + w - 1, y1 = y + h - 1;
    SetAPen(rp, e->pen[SHADOWPEN]);
    Move(rp, x, y1); Draw(rp, x, y); Draw(rp, x1 - 1, y);
    Move(rp, x + 1, y1 - 1); Draw(rp, x + 1, y + 1);
    SetAPen(rp, e->pen[SHINEPEN]);
    Move(rp, x1, y); Draw(rp, x1, y1); Draw(rp, x + 1, y1);
    Move(rp, x1 - 1, y + 1); Draw(rp, x1 - 1, y1 - 1);
}

void text(Env *e, struct RastPort *rp, LONG pen, LONG x, LONG y, LONG w, const char *s, BOOL tail)
{
    ULONG len = strlen(s);
    while (len && TextLength(rp, (CONST_STRPTR)s, len) > w) { len--; if (tail) s++; }
    if (!len) return;
    SetAPen(rp, pen);
    SetDrMd(rp, JAM1);
    Move(rp, x, y + e->base);
    Text(rp, (CONST_STRPTR)s, len);
}

static UBYTE pen_for(Env *e, const UBYTE *c)
{
    LONG k = ((LONG)(c[0] >> 4) << 8) | ((c[1] >> 4) << 4) | (c[2] >> 4);
    if (e->pens[k] < 0) {
        struct TagItem t[2];
        LONG p;
        t[0].ti_Tag = OBP_Precision; t[0].ti_Data = PRECISION_ICON;
        t[1].ti_Tag = TAG_DONE; t[1].ti_Data = 0;
        p = ObtainBestPenA(e->scr->ViewPort.ColorMap, (ULONG)c[0] * 0x01010101UL, (ULONG)c[1] * 0x01010101UL,
                           (ULONG)c[2] * 0x01010101UL, t);
        if (p < 0) return 1;
        e->pens[k] = (WORD)p;
    }
    return (UBYTE)e->pens[k];
}

void draw_pic(Env *e, struct RastPort *rp, const Pic *p, LONG x, LONG y, LONG w, LONG h)
{
    UBYTE map[256], known[256], *buf;
    LONG pw, ph, sx, sy, dx, dy, i, k;
    fill(rp, e->pen[BACKGROUNDPEN], x, y, w, h);
    if (!p) return;
    pw = p->w < w ? p->w : w; ph = p->h < h ? p->h : h;
    sx = (p->w - pw) / 2; sy = (p->h - ph) / 2;               /* too large: the middle of it */
    dx = x + (w - pw) / 2; dy = y + (h - ph) / 2;
    buf = (UBYTE *)mem_alloc((ULONG)(pw * ph));
    if (!buf) return;
    memset(known, 0, sizeof(known));
    for (k = 0; k < ph; k++) {
        const UBYTE *s = p->pix + (sy + k) * p->w + sx;
        UBYTE *d = buf + k * pw;
        for (i = 0; i < pw; i++) {
            UBYTE c = s[i];
            if (!known[c]) {
                known[c] = 1;
                if (c == p->transp) map[c] = (UBYTE)e->pen[BACKGROUNDPEN];
#ifdef ICONSWAPGLOW_HOST
                else if (p->screenpens && c < 4) map[c] = c;
#else
                else if (p->screenpens) map[c] = c;           /* just what Workbench shows */
#endif
                else if (c >= p->ncol) map[c] = 1;
                else map[c] = pen_for(e, p->pal + 3 * (ULONG)c);
            }
            d[i] = map[c];
        }
    }
    if (HAVE_WCP) WriteChunkyPixels(rp, dx, dy, dx + pw - 1, dy + ph - 1, buf, pw);
    else for (k = 0; k < ph; k++) {                        /* Kickstart 3.0: lines of one colour */
        UBYTE *d = buf + k * pw;
        for (i = 0; i < pw; ) {
            LONG n = i + 1;
            while (n < pw && d[n] == d[i]) n++;
            if (d[i] != (UBYTE)e->pen[BACKGROUNDPEN]) { SetAPen(rp, d[i]); RectFill(rp, dx + i, dy + k, dx + n - 1, dy + k); }
            i = n;
        }
    }
    mem_free(buf);
}

Pic *load_pic(const char *path)
{
    ULONG len;
    Icon ic;
    Pic *p = NULL;
    UBYTE *d = plat_load(path, &len);
    if (d && icon_parse(&ic, d, len)) p = icon_decode(&ic);
    mem_free(d);
    return p;
}

/* ---- the list --------------------------------------------------------- */
void list_draw(List_ *l)
{
    LONG r, c, cw = l->width / l->cols;
    for (r = 0; r < l->vis; r++)
        for (c = 0; c < l->cols; c++)
            l->row(l->ud, (l->top + r) * l->cols + c, l->x + c * cw, l->y + r * l->rowh);
}

static LONG rows(const List_ *l) { return (l->total + l->cols - 1) / l->cols; }

static void clamp(List_ *l)
{
    if (l->top > rows(l) - l->vis) l->top = rows(l) - l->vis;
    if (l->top < 0) l->top = 0;
}

void list_update(List_ *l)
{
    struct TagItem t[4];
    clamp(l);
    t[0].ti_Tag = GTSC_Top;     t[0].ti_Data = (ULONG)l->top;
    t[1].ti_Tag = GTSC_Total;   t[1].ti_Data = (ULONG)rows(l);
    t[2].ti_Tag = GTSC_Visible; t[2].ti_Data = (ULONG)l->vis;
    t[3].ti_Tag = TAG_DONE;     t[3].ti_Data = 0;
    GT_SetGadgetAttrsA(l->scroll, l->w, NULL, t);
    list_draw(l);
}

void list_show(List_ *l, LONG i)
{
    LONG r = i / l->cols;
    if (r < l->top) l->top = r;
    if (r >= l->top + l->vis) l->top = r - l->vis + 1;
    list_update(l);
}

LONG list_at(List_ *l, LONG mx, LONG my)
{
    LONG c, i;
    if (mx < l->x || my < l->y || my >= l->y + l->vis * l->rowh) return -1;
    c = (mx - l->x) / (l->width / l->cols);
    if (mx >= l->x + l->width || c >= l->cols) return -1;
    i = (l->top + (my - l->y) / l->rowh) * l->cols + c;
    return i < l->total ? i : -1;
}
