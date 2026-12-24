# Host (Linux) IconSwapGlow: the CLI (plain gcc) and the window (needs libsdl2-dev).
CORE = util icon swap clib cli build
CORESRC = $(addprefix ../src/,$(addsuffix .c,$(CORE)))
SRCS = $(CORESRC) plat_host.c amiga_shim.c host_rdargs.c host_locale.c host_main.c
CFLAGS = -O2 -g -Wall -Wno-pointer-sign -Wno-format -Wno-format-security -Wno-stringop-truncation \
         -Wno-builtin-declaration-mismatch \
         -DICONSWAPGLOW_HOST=1 -I . -I inc -I ../src
STRINGS_H = ../src/iconswapglow_strings.h
all: iconswapglow

iconswapglow: $(SRCS) $(wildcard ../src/*.h) $(STRINGS_H) amiga_compat.h
	gcc $(CFLAGS) -o iconswapglow $(SRCS)

# Linux window: the Amiga GUI source (../src/gui.c) on the Intuition /
# GadTools layer over SDL2 in gui/.  With arguments it is the CLI.
GSRCS  = $(CORESRC) ../src/gui.c ../src/draw.c ../src/pick.c plat_host.c amiga_shim.c host_rdargs.c host_locale.c \
         host_main.c gui/host_gui.c gui/host_gadtools.c gui/host_req.c gui/host_guimain.c
GHDRS  = $(wildcard gui/*.h) $(wildcard ../src/*.h) $(STRINGS_H)
SDL_CFLAGS := $(shell sdl2-config --cflags 2>/dev/null)
SDL_LIBS   := $(shell sdl2-config --libs 2>/dev/null)
GOBJ   = gobj
GOBJS  = $(addprefix $(GOBJ)/,$(notdir $(GSRCS:.c=.o)))
GFLAGS = -O2 -g -Wall -Wno-pointer-sign -Wno-format -Wno-format-security \
         -Wno-stringop-truncation -Wno-unused-function -Wno-builtin-declaration-mismatch \
         -Werror=pointer-to-int-cast -Werror=int-to-pointer-cast \
         -DICONSWAPGLOW_HOST=1 -DICONSWAPGLOW_HOST_GUI=1 -I gui -I gui/inc -I ../src $(SDL_CFLAGS)
vpath %.c ../src gui .

$(STRINGS_H): ../catalogs/IconSwapGlow.cd ../support/gencat.py
	python3 ../support/gencat.py header ../catalogs/IconSwapGlow.cd $(STRINGS_H)

gui: iconswapglow-gui
iconswapglow-gui: $(GOBJS)
	gcc -o $@ $(GOBJS) $(SDL_LIBS)
$(GOBJ)/%.o: %.c $(GHDRS) | $(GOBJ)
	@echo "  CC $<"; gcc $(GFLAGS) -c -o $@ $<
$(GOBJ):
	mkdir -p $(GOBJ)

clean:
	rm -f iconswapglow iconswapglow-gui
	rm -rf $(GOBJ)

.PHONY: all gui clean
