/* host_main.c - Linux IconSwap command line (the same CLI as on the Amiga). */
#include <stdio.h>
#include "amiga_compat.h"
#include "cli.h"

#ifdef ICONSWAP_HOST_GUI
extern int    host_argc;      /* gui/host_req.c owns them in the window build */
extern char **host_argv;
#else
int    host_argc;
char **host_argv;
#endif

#ifndef ICONSWAP_HOST_GUI
int main(int argc, char **argv)
{
    LONG rc;
    host_argc = argc;
    host_argv = argv;
    rc = cli_run();
    if (rc == CLI_NO_ARGS) {
        printf("IconSwap (host build): give arguments, see IconSwap ?\n");
        return 5;
    }
    return (int)rc;
}
#endif
