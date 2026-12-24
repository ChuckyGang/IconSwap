/*
 * main.c - IconSwapGlow entry point.
 *
 * Shell with arguments -> command line (cli.c); Shell without arguments or
 * Workbench -> the window (gui.c).  Needs AmigaOS 3.0 (V39: pens).
 * m68k-amiga-elf-gcc, -nostdlib: support/gcc8_c_support.c provides _start.
 */
#include <exec/types.h>
#include <exec/execbase.h>
#include <exec/memory.h>
#include <exec/tasks.h>
#include <dos/dos.h>
#include <dos/dosextens.h>
#include <intuition/intuition.h>
#include <graphics/gfxbase.h>
#include <libraries/gadtools.h>
#include <workbench/startup.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/gadtools.h>

#include "iconswapglow.h"
#include "cli.h"
#include "gui.h"
#include "version.h"
#include "locale_support.h"

/* "Version IconSwapGlow" string, kept alive through a volatile read below. */
const char iconswapglow_ver[] = ICONSWAPGLOW_VERSTRING;

struct ExecBase      *SysBase;
struct DosLibrary    *DOSBase       = NULL;
struct IntuitionBase *IntuitionBase = NULL;
struct GfxBase       *GfxBase       = NULL;
struct Library       *GadToolsBase  = NULL;

/* Set by Bartman's _start on a Workbench launch (support/gcc8_c_support.c). */
struct WBStartup *IconSwapGlow_WBStartup = NULL;

/* Our own stack: Workbench gives 4-8 KB, and paths live on the stack. */
#define OWN_STACK_SIZE (64UL * 1024UL)

static int iconswapglow_main(void);

/* support/gcc8_a_support.s: swap to the given stack, call fn, swap back. */
extern LONG RunOnStack(struct StackSwapStruct *sss, LONG (*fn)(void));
static LONG run_main(void) { return iconswapglow_main(); }

int main(void)
{
    struct StackSwapStruct sss;
    UBYTE *stk;
    int rc;

    SysBase = *((struct ExecBase **)4UL);
    stk = (UBYTE *)AllocMem(OWN_STACK_SIZE, MEMF_PUBLIC);
    if (!stk) return iconswapglow_main();
    sss.stk_Lower   = stk;
    sss.stk_Upper   = (ULONG)(stk + OWN_STACK_SIZE);
    sss.stk_Pointer = (APTR)sss.stk_Upper;
    rc = (int)RunOnStack(&sss, run_main);
    FreeMem(stk, OWN_STACK_SIZE);
    return rc;
}

static int iconswapglow_main(void)
{
    int result = 0;
    { const char *volatile keep = iconswapglow_ver; (void)*keep; }

    DOSBase = (struct DosLibrary *)OpenLibrary("dos.library", 39);
    if (!DOSBase) goto cleanup;
    LocaleOpen();

    {
        struct Process *proc = (struct Process *)FindTask(NULL);
        if (proc->pr_CLI) {
            LONG rc = cli_run();
            if (rc != CLI_NO_ARGS) { result = (int)rc; goto cleanup; }
        }
    }

    IntuitionBase = (struct IntuitionBase *)OpenLibrary("intuition.library", 39);
    GfxBase       = (struct GfxBase *)OpenLibrary("graphics.library", 39);
    GadToolsBase  = OpenLibrary("gadtools.library", 39);
    if (!IntuitionBase || !GfxBase || !GadToolsBase) { result = 20; goto cleanup; }

    result = gui_run();

cleanup:
    LocaleClose();
    if (GadToolsBase)  CloseLibrary(GadToolsBase);
    if (GfxBase)       CloseLibrary((struct Library *)GfxBase);
    if (IntuitionBase) CloseLibrary((struct Library *)IntuitionBase);
    if (DOSBase)       CloseLibrary((struct Library *)DOSBase);
    return result;
}
