#ifndef DRAW_H
#define DRAW_H
/*
 * draw.h - what the windows have in common: the screen, pens, icon
 * pictures, a list that draws its own rows.  Include it after "iconswapglow.h".
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <graphics/gfxbase.h>
#include <graphics/rastport.h>
#include <graphics/text.h>
#include <libraries/gadtools.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/gadtools.h>
#include "gt_compat.h"
#include "locale_support.h"

#define PAD 4
#define SCROLLW 18

typedef struct {
    struct Screen   *scr;
    struct DrawInfo *dri;
    UWORD           *pen;
    APTR             vi;
    UWORD            fh, cw, base, bl, bt, br, bb;      /* font, window borders */
    WORD             pens[4096];                         /* by 4 bits of r, g, b; -1 = not asked */
} Env;

Env  *env_open(void);
void  env_close(Env *e);

struct Gadget *mk(Env *e, struct Gadget *prev, ULONG kind, const char *label, UWORD id, ULONG flags,
                  LONG x, LONG y, LONG w, LONG h, ULONG t1, IPTR d1, ULONG t2, IPTR d2, ULONG t3, IPTR d3);
struct Gadget *mk_scroller(Env *e, struct Gadget *prev, UWORD id, LONG x, LONG y, LONG h);
struct Window *win_open(Env *e, const char *title, LONG w, LONG h, struct Gadget *gl);
void  gad_set(struct Gadget *g, struct Window *w, ULONG tag, IPTR data);
BOOL  gad_checked(struct Gadget *g, struct Window *w);
const char *gad_string(struct Gadget *g);
LONG  ask(struct Window *w, const char *body, const char *gadgets);

LONG  textw(Env *e, const char *s);
void  box(Env *e, struct RastPort *rp, LONG x, LONG y, LONG w, LONG h);    /* a recessed frame */
void  fill(struct RastPort *rp, LONG pen, LONG x, LONG y, LONG w, LONG h);
/* Text from x, not wider than w.  tail: when it does not fit, show the end. */
void  text(Env *e, struct RastPort *rp, LONG pen, LONG x, LONG y, LONG w, const char *s, BOOL tail);
/* The picture in the middle of an area of background colour. */
void  draw_pic(Env *e, struct RastPort *rp, const Pic *p, LONG x, LONG y, LONG w, LONG h);
Pic  *load_pic(const char *path);

typedef struct {                         /* rows the owner draws */
    Env *e;
    struct Window *w;
    struct Gadget *scroll;
    LONG  x, y, width, rowh, vis, top, total, cols;     /* cols: things in a row */
    void (*row)(void *ud, LONG i, LONG x, LONG y);      /* i >= total: erase */
    void *ud;
} List_;
void  list_draw(List_ *l);
void  list_update(List_ *l);             /* after top or total changed */
void  list_show(List_ *l, LONG i);       /* make thing i visible, then draw */
LONG  list_at(List_ *l, LONG mx, LONG my);             /* which thing, -1 = none */

/* pick.c.  Both FALSE when cancelled. */
BOOL  pick_dir(Env *e, const char *title, char *path, ULONG size);
Coll *pick_icon(Env *e, Swap *s, UBYTE kind, BOOL defbtn);   /* defbtn: with "Make default" */
/* The default icons.  Returns 0 = done, DEF_FILL, or the type (ICT_...) to
 * choose a picture for: the caller does that and opens it again. */
#define DEF_FILL 100
LONG  default_icons(Env *e, Swap *s, const char *note);

#endif
