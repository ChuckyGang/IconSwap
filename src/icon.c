/*
 * icon.c - one .info file.
 *
 * Layout: DiskObject (78 bytes), DrawerData, Image + planes, second Image +
 * planes, default tool, tooltypes, tool window, 6 bytes more DrawerData
 * (OS 2 and later), and for GlowIcons (OS 3.5) an IFF "FORM ICON" at the
 * end.  NewIcons keep their picture in tooltypes, IM1= and IM2=.
 *
 * All offsets come from the file, so everything is checked against its
 * length.  Bytes are read one at a time: any alignment, any byte order.
 */
#include "iconswapglow.h"

#define DO_SIZE   78
#define DO_GAD_W  12
#define DO_GAD_H  14
#define DO_GAD_FLAGS 16
#define DO_IMAGE1 22
#define DO_IMAGE2 26
#define DO_USERDATA 44
#define DO_TYPE   48
#define DO_DEFTOOL 50
#define DO_TOOLTYPES 54
#define DO_DRAWER 66
#define DO_TOOLWIN 70

static ULONG rw(const UBYTE *p) { return ((ULONG)p[0] << 8) | p[1]; }
static ULONG rl(const UBYTE *p) { return ((ULONG)p[0] << 24) | ((ULONG)p[1] << 16) | ((ULONG)p[2] << 8) | p[3]; }
static void wl(UBYTE *p, ULONG v) { p[0] = (UBYTE)(v >> 24); p[1] = (UBYTE)(v >> 16); p[2] = (UBYTE)(v >> 8); p[3] = (UBYTE)v; }

static BOOL is_form(const Icon *ic, ULONG o)
{
    return o + 12 <= ic->len && !memcmp(ic->d + o, "FORM", 4) && !memcmp(ic->d + o + 8, "ICON", 4);
}

static BOOL take(Icon *ic, ULONG *pos, Part *p, ULONG len)
{
    if (len > ic->len - *pos) return FALSE;
    p->off = *pos; p->len = len;
    *pos += len;
    return TRUE;
}

static BOOL take_image(Icon *ic, ULONG *pos, Part *p)
{
    const UBYTE *im = ic->d + *pos;
    ULONG w, h, dep, bytes = 0;
    if (ic->len - *pos < 20) return FALSE;
    w = rw(im + 4); h = rw(im + 6); dep = rw(im + 8);
    if (w > 2048 || h > 2048 || dep > 8) return FALSE;
    if (rl(im + 10)) bytes = ((w + 15) >> 4) * 2 * h * dep;
    return take(ic, pos, p, 20 + bytes);
}

static BOOL take_string(Icon *ic, ULONG *pos, Part *p)
{
    ULONG l;
    if (ic->len - *pos < 4) return FALSE;
    l = rl(ic->d + *pos);
    if (l > ic->len - *pos - 4) return FALSE;
    return take(ic, pos, p, 4 + l);
}

/* The next tooltype; start with *pos = 0. */
static const char *next_tool(const Icon *ic, ULONG *pos, ULONG *len)
{
    const UBYTE *d = ic->d + ic->tools.off;
    ULONG l;
    if (!ic->tools.len) return NULL;
    if (!*pos) *pos = 4;
    if (*pos + 4 > ic->tools.len) return NULL;
    l = rl(d + *pos);
    *len = l;
    *pos += 4 + l;
    return (const char *)d + *pos - l;
}

BOOL icon_parse(Icon *ic, const UBYTE *d, ULONG len)
{
    ULONG pos = DO_SIZE, i, n, l;
    const char *t;
    memset(ic, 0, sizeof(*ic));
    ic->d = d; ic->len = len;
    if (len < DO_SIZE || d[0] != 0xE3 || d[1] != 0x10) return FALSE;
    ic->type = d[DO_TYPE];
    if (rl(d + DO_DRAWER) && !take(ic, &pos, &ic->drawer, 56)) return FALSE;
    if (rl(d + DO_IMAGE1) && !take_image(ic, &pos, &ic->img1)) return FALSE;
    if (rl(d + DO_IMAGE2) && !take_image(ic, &pos, &ic->img2)) return FALSE;
    if (rl(d + DO_DEFTOOL) && !take_string(ic, &pos, &ic->deftool)) return FALSE;
    if (rl(d + DO_TOOLTYPES)) {
        ULONG start = pos;
        if (len - pos < 4) return FALSE;
        n = rl(d + pos);
        if (n < 4 || (n & 3) || n > 4 * 4096UL) return FALSE;
        n = n / 4 - 1;
        pos += 4;
        for (i = 0; i < n; i++) {
            Part p;
            if (!take_string(ic, &pos, &p)) return FALSE;
        }
        ic->tools.off = start; ic->tools.len = pos - start;
    }
    /* seldom used, and some icons have rubbish in the pointer: only taken
     * when a proper string is there */
    if (rl(d + DO_TOOLWIN) && len - pos >= 5 && !is_form(ic, pos)) {
        l = rl(d + pos);
        if (l && l <= 256 && l <= len - pos - 4 && !d[pos + 3 + l]) take(ic, &pos, &ic->toolwin, 4 + l);
    }
    if (ic->drawer.len && d[DO_USERDATA + 3] == 1 && len - pos >= 6 && !is_form(ic, pos))
        take(ic, &pos, &ic->drawer2, 6);
    for (i = pos; i + 12 <= len; i++)
        if (is_form(ic, i)) {
            l = rl(d + i + 4);
            if (l > len - i - 8) l = len - i - 8;
            ic->form.off = i; ic->form.len = l + 8;
            break;
        }
    /* some have a FORM ICON with no picture in it: those are old icons */
    for (i = ic->form.off + 12, n = ic->form.off + ic->form.len; i + 8 <= n; i += 8 + l + (l & 1)) {
        l = rl(d + i + 4);
        if (l > n - i - 8) break;
        if (!memcmp(d + i, "IMAG", 4)) { ic->fmt = FMT_GLOW; break; }
        if (!memcmp(d + i, "ARGB", 4)) ic->fmt = FMT_TRUECOL;
    }
    if (ic->fmt == FMT_OLD) {
        pos = 0;
        while ((t = next_tool(ic, &pos, &l)) != NULL)
            if (l > 4 && !memcmp(t, "IM1=", 4)) ic->fmt = FMT_NEWICON;
    }
    return TRUE;
}

/* ---- decoding ------------------------------------------------------------- */
typedef struct { const UBYTE *p, *end; ULONG acc; int n; } Bits;

static int getbits(Bits *b, int n)
{
    while (b->n < n) {
        if (b->p >= b->end) return -1;
        b->acc = (b->acc << 8) | *b->p++;
        b->n += 8;
    }
    b->n -= n;
    return (int)((b->acc >> b->n) & ((1UL << n) - 1));
}

/* GlowIcons' packing: 8 bits of control, then items of `depth` bits. */
static BOOL unpack(const UBYTE *src, ULONG len, UBYTE *out, ULONG outlen, int depth, BOOL packed)
{
    Bits b;
    ULONG o = 0;
    int c, v, k;
    if (!packed) {
        if (len < outlen) return FALSE;
        memcpy(out, src, outlen);
        return TRUE;
    }
    b.p = src; b.end = src + len; b.acc = 0; b.n = 0;
    while (o < outlen) {
        c = getbits(&b, 8);
        if (c < 0) return FALSE;
        if (c < 128) {
            for (k = 0; k <= c; k++) {
                v = getbits(&b, depth);
                if (v < 0) return FALSE;
                if (o < outlen) out[o++] = (UBYTE)v;
            }
        } else if (c > 128) {
            v = getbits(&b, depth);
            if (v < 0) return FALSE;
            for (k = 257 - c; k > 0 && o < outlen; k--) out[o++] = (UBYTE)v;
        }
    }
    return TRUE;
}

static Pic *pic_new(ULONG w, ULONG h)
{
    Pic *p;
    if (!w || !h || w > 1024 || h > 1024) return NULL;
    p = (Pic *)mem_alloc(sizeof(Pic));
    if (!p) return NULL;
    p->pix = (UBYTE *)mem_alloc(w * h);
    if (!p->pix) { mem_free(p); return NULL; }
    p->w = (UWORD)w; p->h = (UWORD)h; p->transp = -1;
    return p;
}

void pic_free(Pic *p)
{
    if (!p) return;
    mem_free(p->pix);
    mem_free(p);
}

static Pic *decode_glow(const Icon *ic)
{
    const UBYTE *d = ic->d + ic->form.off, *c, *im;
    ULONG o = 12, l, w = 0, h = 0, imglen, pallen;
    Pic *p;
    while (o + 8 <= ic->form.len) {
        c = d + o; l = rl(c + 4);
        if (l > ic->form.len - o - 8) break;
        if (!memcmp(c, "FACE", 4) && l >= 6) { w = (ULONG)c[8] + 1; h = (ULONG)c[9] + 1; }
        if (!memcmp(c, "IMAG", 4) && l >= 10) {
            im = c + 8;
            if (!(im[2] & 2) || !im[5] || im[5] > 8) return NULL;       /* no palette */
            imglen = rw(im + 6) + 1; pallen = rw(im + 8) + 1;
            if (10 + imglen + pallen > l) return NULL;
            p = pic_new(w, h);
            if (!p) return NULL;
            p->ncol = (UWORD)(im[1] + 1);
            if (im[2] & 1) p->transp = im[0];
            if (unpack(im + 10, imglen, p->pix, w * h, im[5], im[3] == 1) &&
                unpack(im + 10 + imglen, pallen, p->pal, (ULONG)p->ncol * 3, 8, im[4] == 1)) return p;
            pic_free(p);
            return NULL;
        }
        o += 8 + l + (l & 1);
    }
    return NULL;
}

/* NewIcons: 7 bits per character, runs of zero bits, every tooltype line
 * begins on a fresh item. */
static Pic *decode_newicon(const Icon *ic)
{
    ULONG pos = 0, len, i, npix = 0, want, got = 0, npal, depth = 1;
    const char *t;
    BOOL first = TRUE;
    Pic *p = NULL;
    while ((t = next_tool(ic, &pos, &len)) != NULL) {
        ULONG acc = 0;
        int bits = 0;
        BOOL pal;
        if (len < 5 || memcmp(t, "IM1=", 4)) continue;
        while (len && !t[len - 1]) len--;
        i = 4;
        if (first) {
            if (len < 9) return NULL;
            p = pic_new((ULONG)((UBYTE)t[5] - 0x21), (ULONG)((UBYTE)t[6] - 0x21));
            if (!p) return NULL;
            npal = ((ULONG)((UBYTE)t[7] - 0x21) << 6) + (ULONG)((UBYTE)t[8] - 0x21);
            if (!npal || npal > 256) { pic_free(p); return NULL; }
            p->ncol = (UWORD)npal;
            if (t[4] == 'B') p->transp = 0;
            while ((1UL << depth) < npal) depth++;
            i = 9;
            first = FALSE;
        }
        pal = got < (ULONG)p->ncol * 3;
        want = pal ? (ULONG)p->ncol * 3 : (ULONG)p->w * p->h;
        for (; i < len; i++) {
            UBYTE ch = (UBYTE)t[i];
            int run = 1, v = 0, need = pal ? 8 : (int)depth;
            if (ch >= 0xD1) run = ch - 0xD0;
            else if (ch >= 0xA1) v = ch - 0x51;
            else v = ch - 0x20;
            while (run-- > 0) {
                acc = (acc << 7) | (ULONG)(v & 0x7F);
                bits += 7;
                while (bits >= need) {
                    UBYTE x;
                    bits -= need;
                    x = (UBYTE)((acc >> bits) & ((1UL << need) - 1));
                    if (pal) { if (got < want) p->pal[got++] = x; }
                    else if (npix < want) p->pix[npix++] = x;
                }
            }
        }
        if (!pal && npix >= want) break;
    }
    if (p && npix < (ULONG)p->w * p->h) { pic_free(p); p = NULL; }
    return p;
}

/* Workbench's four colours and MagicWB's four, as they are nearly always. */
static const UBYTE oldpal[24] = {
    0xAA, 0xAA, 0xAA, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0x66, 0x88, 0xBB,
    0x7B, 0x7B, 0x7B, 0xAF, 0xAF, 0xAF, 0xAA, 0x90, 0x7C, 0xFF, 0xA9, 0x97 };

static Pic *decode_planes(const Icon *ic)
{
    const UBYTE *im = ic->d + ic->img1.off;
    ULONG w, h, dep, bpr, x, y, b, n;
    Pic *p;
    if (ic->img1.len < 20) return NULL;
    w = rw(im + 4); h = rw(im + 6); dep = rw(im + 8);
    p = pic_new(w, h);
    if (!p) return NULL;
    p->screenpens = TRUE;
    p->ncol = 256;
    for (x = 0; x < 768; x++) p->pal[x] = oldpal[x % 24];
    bpr = ((w + 15) >> 4) * 2;
    for (b = 0, n = 0; b < 8; b++) {
        UBYTE bit = (UBYTE)(1 << b);
        if ((im[14] & bit) && n < dep && ic->img1.len > 20) {
            const UBYTE *pl = im + 20 + n * bpr * h;
            for (y = 0; y < h; y++, pl += bpr)
                for (x = 0; x < w; x++)
                    if (pl[x >> 3] & (0x80 >> (x & 7))) p->pix[y * w + x] |= bit;
            n++;
        } else if (im[15] & bit) {
            for (x = 0; x < w * h; x++) p->pix[x] |= bit;
        }
    }
    return p;
}

Pic *icon_decode(const Icon *ic)
{
    Pic *p = NULL;
    if (ic->fmt == FMT_GLOW) p = decode_glow(ic);
    if (ic->fmt == FMT_NEWICON) p = decode_newicon(ic);
    return p ? p : decode_planes(ic);
}

/* ---- swapping -------------------------------------------------------------- */
static BOOL is_newicon_tool(const char *t, ULONG len)
{
    if (len > 4 && (!memcmp(t, "IM1=", 4) || !memcmp(t, "IM2=", 4))) return TRUE;
    return len > 8 && !memcmp(t, "*** DON'", 8);       /* "*** DON'T EDIT THE FOLLOWING LINES!! ***" */
}

/* The tooltypes of `base` without NewIcon pictures, then the NewIcon
 * picture of `pic`.  out = NULL only counts. */
static ULONG write_tools(const Icon *base, const Icon *pic, UBYTE *out)
{
    ULONG pos, len, n = 0, size = 4, held = 0, heldlen = 0;
    const char *t, *heldt = NULL;
    int k;
    for (k = 0; k < 2; k++) {
        const Icon *ic = k ? pic : base;
        BOOL other = FALSE;                 /* does the icon's own tooltype follow? */
        if (k && pic->fmt != FMT_NEWICON) break;
        pos = 0; held = 0;
        while ((t = next_tool(ic, &pos, &len)) != NULL) {
            BOOL ni = is_newicon_tool(t, len);
            /* the " " line NewIcons put before their warning goes with it */
            if (!ni && len == 2 && t[0] == ' ') { held = 1; heldt = t; heldlen = len; continue; }
            if (held && ni == (k != 0) ) {
                if (out) { wl(out + size, heldlen); memcpy(out + size + 4, heldt, heldlen); }
                size += 4 + heldlen; n++;
            }
            held = 0;
            other = ni;
            if (ni != (k != 0)) continue;
            if (out) { wl(out + size, len); memcpy(out + size + 4, t, len); }
            size += 4 + len; n++;
        }
        if (held && !k && !other) {
            if (out) { wl(out + size, heldlen); memcpy(out + size + 4, heldt, heldlen); }
            size += 4 + heldlen; n++;
        }
    }
    if (out) wl(out, (n + 1) * 4);
    return n ? size : 0;
}

BOOL icon_has_planar(const Icon *ic)
{
    const UBYTE *im = ic->d + ic->img1.off;
    ULONG i;
    if (ic->img1.len <= 20 || (rw(im + 4) <= 8 && rw(im + 6) <= 8)) return FALSE;
    for (i = 20; i < ic->img1.len; i++) if (im[i]) return TRUE;
    return FALSE;
}

UBYTE *icon_make_planar(const Icon *pic, ULONG *len)
{
    Pic *p = icon_decode(pic);
    ULONG bpr, x, y, k, best, dist;
    UBYTE *d = NULL, *im;
    if (!p) return NULL;
    bpr = ((p->w + 15UL) >> 4) * 2;
    *len = DO_SIZE + 20 + 2 * bpr * p->h;
    d = (UBYTE *)mem_alloc(*len);
    if (d) {
        d[0] = 0xE3; d[1] = 0x10; d[3] = 1; d[DO_TYPE] = ICT_TOOL;
        d[DO_GAD_W] = (UBYTE)(p->w >> 8); d[DO_GAD_W + 1] = (UBYTE)p->w;
        d[DO_GAD_H] = (UBYTE)(p->h >> 8); d[DO_GAD_H + 1] = (UBYTE)p->h;
        d[DO_GAD_FLAGS + 1] = 4;                              /* GADGIMAGE, selected: inverted */
        wl(d + DO_IMAGE1, 1);
        im = d + DO_SIZE;
        memcpy(im + 4, d + DO_GAD_W, 4);
        im[9] = 2; im[13] = 1; im[14] = 3;                    /* depth, data, plane pick */
        for (y = 0; y < p->h; y++)
            for (x = 0; x < p->w; x++) {
                UBYTE c = p->pix[y * p->w + x], *b = im + 20 + y * bpr + (x >> 3);
                const UBYTE *rgb = p->pal + 3 * c;
                if ((WORD)c == p->transp) continue;
                for (k = 0, best = 0, dist = 0xFFFFFFFFUL; k < 4; k++) {
                    LONG r = (LONG)rgb[0] - oldpal[3 * k], g = (LONG)rgb[1] - oldpal[3 * k + 1], l = (LONG)rgb[2] - oldpal[3 * k + 2];
                    ULONG v = (ULONG)(r * r + g * g + l * l);
                    if (v < dist) { dist = v; best = k; }
                }
                if (best & 1) *b |= (UBYTE)(0x80 >> (x & 7));
                if (best & 2) b[bpr * p->h] |= (UBYTE)(0x80 >> (x & 7));
            }
    }
    pic_free(p);
    return d;
}

UBYTE *icon_swap(const Icon *base, const Icon *pic, const Icon *planar, ULONG *plen)
{
    ULONG tools, len, o;
    UBYTE *out;
    if (!planar) planar = pic;
    if (!planar->img1.len) return NULL;
    tools = write_tools(base, pic, NULL);
    len = DO_SIZE + base->drawer.len + planar->img1.len + planar->img2.len + base->deftool.len + tools +
          base->toolwin.len + base->drawer2.len + pic->form.len;
    out = (UBYTE *)mem_alloc(len);
    if (!out) return NULL;
    memcpy(out, base->d, DO_SIZE);
    memcpy(out + DO_GAD_W, planar->d + DO_GAD_W, 6);                    /* width, height, flags */
    memcpy(out + DO_IMAGE1, planar->d + DO_IMAGE1, 8);                  /* both image pointers */
    wl(out + DO_TOOLTYPES, tools ? 1 : 0);
    if (!base->toolwin.len) wl(out + DO_TOOLWIN, 0);
    if (base->drawer.len && !base->drawer2.len) out[DO_USERDATA + 3] = 0;
    o = DO_SIZE;
#define PUT(ic, part) do { memcpy(out + o, (ic)->d + (ic)->part.off, (ic)->part.len); o += (ic)->part.len; } while (0)
    PUT(base, drawer);
    PUT(planar, img1);
    PUT(planar, img2);
    PUT(base, deftool);
    if (tools) { write_tools(base, pic, out + o); o += tools; }
    PUT(base, toolwin);
    PUT(base, drawer2);
    PUT(pic, form);
#undef PUT
    *plen = o;
    return out;
}

UBYTE *icon_export(const Icon *pic, UBYTE type, ULONG *len)
{
    /* struct DrawerData with an ordinary window, then the OS 2 part */
    static const UBYTE win[62] = {
        0,50, 0,30, 1,144, 0,100, 255,255, 0,0,0,0, 2,64,2,127, 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0,
        0,90, 0,40, 127,255, 127,255, 0,1 };
    UBYTE d[DO_SIZE + 62];
    BOOL drawer = type == ICT_DRAWER || type == ICT_DISK || type == ICT_TRASH;
    Icon base;
    memset(d, 0, sizeof(d));
    d[0] = 0xE3; d[1] = 0x10; d[3] = 1;
    d[21] = 1; d[19] = 3;                                    /* gadget: BOOLGADGET, RELVERIFY | IMMEDIATE */
    d[DO_USERDATA + 3] = 1;
    d[DO_TYPE] = type;
    d[58] = d[62] = 0x80;                                     /* no position */
    d[76] = 0x10;                                             /* stack 4096 */
    if (drawer) { wl(d + DO_DRAWER, 1); memcpy(d + DO_SIZE, win, sizeof(win)); }
    if (!icon_parse(&base, d, drawer ? sizeof(d) : DO_SIZE)) return NULL;
    return icon_swap(&base, pic, NULL, len);
}

ULONG icon_piccrc(const Icon *ic)
{
    if (ic->form.len) return is_crc32(0, ic->d + ic->form.off, ic->form.len);
    return is_crc32(0, ic->d + ic->img1.off, ic->img1.len);
}
