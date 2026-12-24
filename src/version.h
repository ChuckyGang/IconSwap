#ifndef VERSION_H
#define VERSION_H

#define ICONSWAPGLOW_VERNUM   "0.4"
#define ICONSWAPGLOW_VERDATE  "25.12.2026"      /* dd.mm.yyyy, update with VERNUM */
#define ICONSWAPGLOW_VERSION  "V" ICONSWAPGLOW_VERNUM
#define ICONSWAPGLOW_VERTITLE "IconSwapGlow " ICONSWAPGLOW_VERSION
/* AmigaOS "Version" command string; defined in main.c (kept alive there). */
#define ICONSWAPGLOW_VERSTRING "$VER: IconSwapGlow " ICONSWAPGLOW_VERNUM " (" ICONSWAPGLOW_VERDATE ")"

/* Defined in build.c, recompiled on every build (see Makefile). */
extern const char IconSwapGlow_BuildStamp[];

#endif
