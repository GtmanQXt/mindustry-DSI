# Host (PC) build of the platform-independent code, for testing.
#   make -C dsi/tests            build and run the core tests
#   make -C dsi/tests preview    render a top-screen preview to preview.ppm
CC      ?= cc
CFLAGS  := -std=c11 -Wall -Wextra -Werror -O2 -g -I../source/core -I../source/nds
CORE    := ../source/core/world.c ../source/core/content.c ../source/core/combat.c ../source/core/trig.c ../source/core/save.c ../source/core/techtree.c ../source/core/sector.c ../source/core/sector_maps.c ../source/core/logic.c
HEADERS := $(wildcard ../source/core/*.h ../source/nds/*.h)

.PHONY: run preview clean
run: test_core
	./test_core

preview: preview_tool
	./preview_tool

test_core: test_core.c $(CORE) ../source/nds/logicview.c ../source/nds/infoview.c ../source/nds/descriptions.c $(HEADERS)
	$(CC) $(CFLAGS) -o $@ test_core.c $(CORE) ../source/nds/logicview.c ../source/nds/infoview.c ../source/nds/descriptions.c -lm

NDS_HOST := ../source/nds/gfx.c ../source/nds/sprites.c ../source/nds/font.c ../source/nds/techview.c ../source/nds/planetview.c ../source/nds/planet_data.c ../source/nds/edge_stencil.c ../source/nds/logicview.c ../source/nds/descriptions.c ../source/nds/infoview.c ../source/nds/loadview.c
preview_tool: preview.c $(NDS_HOST) $(CORE) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ preview.c $(NDS_HOST) $(CORE) -lm

clean:
	rm -f test_save.sav preview_blocks.ppm preview_top.ppm preview_touch.ppm preview_bottom.ppm preview_bottom.txt preview_title_*.ppm preview_title_*.txt preview_options_* preview_tech_* preview_turrets4.ppm preview_serpulo2.ppm preview_construct.ppm preview_driver.ppm preview_core.ppm preview_thermal.ppm preview_payload.ppm preview_logic.ppm preview_logic_*.txt preview_tier4.ppm preview_tier5.ppm preview_sector*.ppm preview_sectors_* preview_planet*.ppm preview_loading*.ppm test_campaign.cam test_core preview_tool preview.ppm
