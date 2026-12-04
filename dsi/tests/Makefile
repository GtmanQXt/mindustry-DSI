# Host (PC) build of the platform-independent code, for testing.
#   make -C dsi/tests            build and run the core tests
#   make -C dsi/tests preview    render a top-screen preview to preview.ppm
CC      ?= cc
CFLAGS  := -std=c11 -Wall -Wextra -Werror -O2 -g -I../source/core -I../source/nds
CORE    := ../source/core/world.c ../source/core/content.c ../source/core/combat.c ../source/core/trig.c ../source/core/save.c
HEADERS := $(wildcard ../source/core/*.h ../source/nds/*.h)

.PHONY: run preview clean
run: test_core
	./test_core

preview: preview_tool
	./preview_tool

test_core: test_core.c $(CORE) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ test_core.c $(CORE)

preview_tool: preview.c ../source/nds/gfx.c ../source/nds/sprites.c ../source/nds/font.c $(CORE) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ preview.c ../source/nds/gfx.c ../source/nds/sprites.c ../source/nds/font.c $(CORE)

clean:
	rm -f test_save.sav preview_blocks.ppm preview_top.ppm preview_bottom.ppm preview_bottom.txt preview_title_*.ppm preview_title_*.txt preview_options_* test_core preview_tool preview.ppm
