/* util.c - strings, paths, CRC-32. */
#include "iconswapglow.h"

UBYTE is_upper(UBYTE c)
{
    if (c >= 'a' && c <= 'z') return (UBYTE)(c - 32);
    if (c >= 0xE0 && c <= 0xFE && c != 0xF7) return (UBYTE)(c - 32);
    return c;
}

int is_stricmp(const char *a, const char *b)
{
    for (;;) {
        UBYTE x = is_upper((UBYTE)*a++), y = is_upper((UBYTE)*b++);
        if (x != y) return (int)x - (int)y;
        if (!x) return 0;
    }
}

int is_strnicmp(const char *a, const char *b, ULONG n)
{
    while (n--) {
        UBYTE x = is_upper((UBYTE)*a++), y = is_upper((UBYTE)*b++);
        if (x != y) return (int)x - (int)y;
        if (!x) return 0;
    }
    return 0;
}

void is_strlcpy(char *dst, const char *src, ULONG size)
{
    ULONG i = 0;
    if (!size) return;
    while (src && src[i] && i + 1 < size) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}

void is_strlcat(char *dst, const char *src, ULONG size)
{
    ULONG l = strlen(dst);
    if (l < size) is_strlcpy(dst + l, src, size - l);
}

BOOL is_contains(const char *s, const char *part)
{
    ULONG n = strlen(part);
    if (!n) return TRUE;
    for (; *s; s++) if (!is_strnicmp(s, part, n)) return TRUE;
    return FALSE;
}

void is_trim(char *s)
{
    char *p = s;
    ULONG l;
    while (*p == ' ') p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    l = strlen(s);
    while (l && s[l - 1] == ' ') s[--l] = 0;
}

void is_join(char *buf, ULONG size, const char *base, const char *name)
{
    ULONG l;
    if (buf != base) is_strlcpy(buf, base, size);
    l = strlen(buf);
    if (name && *name) {
        if (l && buf[l - 1] != ':' && buf[l - 1] != '/') is_strlcat(buf, "/", size);
        is_strlcat(buf, name, size);
    }
}

BOOL is_parent(char *path)
{
    ULONG l = strlen(path);
    if (l > 1 && path[l - 1] == '/') path[--l] = 0;
    if (!l || path[l - 1] == ':' || !strcmp(path, "/")) return FALSE;
    while (l && path[l - 1] != '/' && path[l - 1] != ':') l--;
    if (l > 1 && path[l - 1] == '/') l--;             /* "Work:a/b" -> "Work:a", "/a" -> "/" */
    path[l] = 0;
    return l != 0;
}

const char *is_basename(const char *path)
{
    const char *b = path;
    for (; *path; path++) if (*path == '/' || *path == ':') b = path + 1;
    return b;
}

ULONG is_hash(const char *s)
{
    ULONG h = 5381;
    while (*s) h = (h << 5) + h + is_upper((UBYTE)*s++);
    return h;
}

ULONG is_crc32(ULONG crc, const void *buf, ULONG len)
{
    static ULONG tab[256];
    static BOOL ready;
    const UBYTE *p = (const UBYTE *)buf;
    if (!ready) {
        ULONG i, j, c;
        for (i = 0; i < 256; i++) {
            c = i;
            for (j = 0; j < 8; j++) c = (c & 1) ? (0xEDB88320UL ^ (c >> 1)) : (c >> 1);
            tab[i] = c;
        }
        ready = TRUE;
    }
    crc = ~crc;
    while (len--) crc = tab[(crc ^ *p++) & 0xFF] ^ (crc >> 8);
    return ~crc;
}
