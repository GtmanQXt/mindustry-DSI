/*
 * Mindustry DSi - the information of a block (the original's
 * ContentInfoDialog with the block's Stats): its description, then
 * "General" (health, size, build time, cost), items, liquids, power and
 * what it does (drills, crafters, turrets and their ammo...). Lines of
 * text for the console of the bottom screen; no hardware access here, so
 * the tests and the host preview use it too.
 * Original project: https://github.com/Anuken/Mindustry (GPLv3).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_INFOVIEW_H
#define MDSI_INFOVIEW_H

#include "content.h"

#define INFO_W         30   /* columns of a line, after the left margin */
#define INFO_MAX_LINES 120

/* A line: `label` in its colour, then `value` in white; `item`: an item
 * icon before them (ItemId, 0 none). `indent`: columns before it all. */
typedef struct {
    char label[INFO_W + 1];
    char value[INFO_W + 1];
    uint8_t color;    /* TEXT_* of techview.h */
    uint8_t item;
    uint8_t indent;
} InfoLine;

typedef struct {
    InfoLine lines[INFO_MAX_LINES];
    int count;
} InfoText;

void infoview_build(BlockId block, InfoText *out);

#endif
