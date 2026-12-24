#ifndef VERSION_H
#define VERSION_H

#define ICONSWAP_VERNUM   "0.1"
#define ICONSWAP_VERDATE  "24.12.2026"      /* dd.mm.yyyy, update with VERNUM */
#define ICONSWAP_VERSION  "V" ICONSWAP_VERNUM
#define ICONSWAP_VERTITLE "IconSwap " ICONSWAP_VERSION
/* AmigaOS "Version" command string; defined in main.c (kept alive there). */
#define ICONSWAP_VERSTRING "$VER: IconSwap " ICONSWAP_VERNUM " (" ICONSWAP_VERDATE ")"

/* Defined in build.c, recompiled on every build (see Makefile). */
extern const char IconSwap_BuildStamp[];

#endif
