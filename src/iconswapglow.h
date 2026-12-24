/*
 * iconswapglow.h - everything the parts of IconSwapGlow share.
 *
 *   util.c        strings, paths, CRC
 *   icon.c        one .info file: parse, decode the picture, swap it
 *   swap.c        the collection, the scan, matching, replace and undo
 *   cli.c gui.c   the two front ends
 *   plat_*.c      the operating system (Amiga / Linux)
 */
#ifndef ICONSWAPGLOW_H
#define ICONSWAPGLOW_H

#ifdef ICONSWAPGLOW_HOST
#include "amiga_compat.h"
#else
#include <exec/types.h>
#endif
#include "clib.h"

#define IS_PATHLEN 512
#define IS_NAMELEN 108
#define ICON_MAX   (512UL * 1024UL)      /* larger .info files are left alone */

#ifndef RETURN_OK
#define RETURN_OK    0
#define RETURN_WARN  5
#define RETURN_ERROR 10
#define RETURN_FAIL  20
#endif

/* ---- plat_*.c ----------------------------------------------------------- */
void *mem_alloc(ULONG size);             /* cleared */
void  mem_free(void *p);
void  plat_puts(const char *s);
BOOL  plat_break(void);
/* The whole file in memory (mem_free it), NULL if it cannot be read. */
UBYTE *plat_load(const char *path, ULONG *len);
/* Write a whole file.  An existing file keeps its protection bits and
 * comment, also when it was write protected. */
BOOL  plat_save(const char *path, const UBYTE *data, ULONG len);
typedef struct PFile PFile;
PFile *pf_append(const char *path);      /* create, or go on at the end */
BOOL  pf_write(PFile *f, const void *buf, ULONG len);
BOOL  pf_close(PFile *f);
BOOL  plat_exists(const char *path);
BOOL  plat_delete(const char *path);
void  plat_defdir(char *buf, ULONG size);  /* the drawer with the default icons */
BOOL  plat_mkdir(const char *path);      /* TRUE also if it is there already */
/* Every plain file and directory (links are skipped); FALSE = cannot read. */
typedef BOOL (*ScanFn)(void *ud, const char *name, BOOL isdir);
BOOL  plat_scandir(const char *dir, ScanFn fn, void *ud);
LONG  plat_volumes(char name[][64], LONG max);
void  plat_error(char *buf, ULONG size); /* why the last call failed */

/* ---- util.c --------------------------------------------------------------- */
UBYTE is_upper(UBYTE c);
int   is_stricmp(const char *a, const char *b);
int   is_strnicmp(const char *a, const char *b, ULONG n);
void  is_strlcpy(char *dst, const char *src, ULONG size);
void  is_strlcat(char *dst, const char *src, ULONG size);
BOOL  is_contains(const char *s, const char *part);      /* any case */
void  is_trim(char *s);
void  is_join(char *buf, ULONG size, const char *base, const char *name);
BOOL  is_parent(char *path);                             /* FALSE at the top */
const char *is_basename(const char *path);
ULONG is_hash(const char *s);                            /* any case */
ULONG is_crc32(ULONG crc, const void *buf, ULONG len);

/* ---- icon.c --------------------------------------------------------------- */
#define ICT_DISK    1
#define ICT_DRAWER  2
#define ICT_TOOL    3
#define ICT_PROJECT 4
#define ICT_TRASH   5

/* FMT_TRUECOL: an OS 4 picture (ARGB) and nothing that OS 3 icon libraries
 * in general can show: left alone, and never offered as a new picture. */
enum { FMT_OLD, FMT_NEWICON, FMT_GLOW, FMT_TRUECOL };

/* Where the parts of an .info file are; len 0 = not there. */
typedef struct { ULONG off, len; } Part;
typedef struct {
    const UBYTE *d;
    ULONG len;
    UBYTE type, fmt;
    Part  drawer, img1, img2, deftool, tools, toolwin, drawer2, form;
} Icon;

BOOL icon_parse(Icon *ic, const UBYTE *d, ULONG len);

/* A decoded picture: one byte per pixel into pal (r,g,b). */
typedef struct {
    UWORD w, h, ncol;
    WORD  transp;                        /* colour number, -1 = none */
    BOOL  screenpens;                    /* old icon: 0-3 are the screen's pens */
    UBYTE *pix;
    UBYTE pal[768];
} Pic;
Pic  *icon_decode(const Icon *ic);
void  pic_free(Pic *p);

/* The planar picture is what systems without GlowIcons show.  Many GlowIcons
 * have only a dot there, up to 8x8 pixels. */
BOOL  icon_has_planar(const Icon *ic);
/* An icon file with nothing but a planar picture, in the four Workbench
 * colours, made from the colour picture. */
UBYTE *icon_make_planar(const Icon *pic, ULONG *len);
/* A new .info file: everything of `base` with the picture of `pic`, and the
 * planar picture of `planar` (NULL = that of pic). */
UBYTE *icon_swap(const Icon *base, const Icon *pic, const Icon *planar, ULONG *len);
/* Only the picture and the type: nothing of what the icon was set to. */
UBYTE *icon_export(const Icon *pic, UBYTE type, ULONG *len);
/* Of the picture only: the same picture gives the same number. */
ULONG icon_piccrc(const Icon *ic);

/* ---- swap.c: the pack ---------------------------------------------------- */
struct Swap;
/* All GlowIcons below from, and the user's default icons, into a drawer:
 * `to` if it is new or empty, else a new drawer IconPack in it (then `to`
 * is changed to that).  Returns how many, -1 = nothing done, see err. */
LONG swap_export(struct Swap *s, const char *from, char *to, ULONG tosize, ULONG *failed, char *err, ULONG errsize);

/* ---- swap.c --------------------------------------------------------------- */
#define K_DRAWERS   1
#define K_PROGRAMS  2
#define K_DOCUMENTS 4
#define K_DISKS     8
UBYTE type_kind(UBYTE type);             /* K_..., 0 = none of them */

typedef struct Coll {                    /* a GlowIcon to take a picture from */
    char *path;                          /* full path */
    const char *name;                    /* the file name in it */
    ULONG hash, crc;
    UBYTE type, dir;                     /* dir = which collection */
    struct Coll *next;                   /* same bucket, in the order found */
} Coll;

enum { HOW_NONE, HOW_NAME, HOW_GENERIC, HOW_PICKED };
typedef struct {                         /* an icon that is not a GlowIcon */
    char *path;                          /* relative to the root */
    const char *name;
    ULONG hash;
    UBYTE type, kind, fmt, how, tick, sel, done;
    Coll *coll;                          /* the new picture, NULL = none */
} Item;

struct Block;
typedef struct Swap {
    char  root[IS_PATHLEN];
    Coll  def[ICT_TRASH + 1];            /* the user's default icons, by type; */
    char  defpath[ICT_TRASH + 1][IS_PATHLEN]; /* path NULL = none */
    Coll **coll; ULONG ncoll, acoll;
    Coll *bucket[256];                   /* by name, made by swap_match */
    Item **item; ULONG nitem, aitem;
    ULONG nglow, nbad;                   /* GlowIcons already / unreadable */
    BOOL  stopped;
    BOOL  planar;                        /* swap_apply: only add planar pictures */
    /* called often; FALSE = stop */
    BOOL  (*progress)(void *ud, const char *what, ULONG count);
    void *ud;
    struct Block *cblocks, *iblocks;     /* memory for the names */
} Swap;

void  swap_init(Swap *s);
/* Keep this picture as the default for the type.  FALSE = plat_error(). */
BOOL  swap_set_default(Swap *s, UBYTE type, const Coll *c);
BOOL  swap_clear_default(Swap *s, UBYTE type);           /* swap_match afterwards */
/* Take the missing defaults from the def_ icons below dir.  Returns how
 * many, -1 = cannot read or write. */
LONG  swap_fill_defaults(Swap *s, const char *dir);
void  swap_free(Swap *s);
void  swap_free_items(Swap *s);
void  swap_free_coll(Swap *s);
BOOL  swap_collect(Swap *s, const char *dir, UBYTE n);   /* FALSE = cannot read it */
BOOL  swap_scan(Swap *s, const char *root);
/* Suggest a picture for every icon.  generic: kinds (K_...) that get the
 * general picture when nothing has their name. */
void  swap_match(Swap *s, UBYTE generic);
Coll *swap_generic(Swap *s, UBYTE type);
/* Replace the ticked icons of these kinds.  Returns how many; *failed the
 * rest, err the first reason. */
ULONG swap_apply(Swap *s, UBYTE kinds, ULONG *failed, char *err, ULONG errsize);
/* Give the GlowIcons below root that have only a dot as planar picture a
 * proper one: that of the icon with the same name below old, or one made
 * from the colour picture (also when old is NULL).  -1 = see err. */
LONG  swap_add_planar(Swap *s, const char *root, const char *old, ULONG *failed, char *err, ULONG errsize);
/* Take back the newest replacement below root.  -1 = there is none. */
BOOL  swap_can_undo(const char *root);
LONG  swap_undo(Swap *s, const char *root, ULONG *failed, char *err, ULONG errsize);

#endif
