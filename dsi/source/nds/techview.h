/*
 * Mindustry DSi - the tech tree screen (the original's ResearchDialog) on
 * the bottom screen: what each cell of the tree shows, the info box of the
 * chosen node and moving between nodes. No hardware access here, so the
 * host preview draws the same screen.
 * Original project: https://github.com/Anuken/Mindustry (GPLv3).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_TECHVIEW_H
#define MDSI_TECHVIEW_H

#include "techtree.h"
#include "world.h"

/* The tree lies on a TECHVIEW_W x TECHVIEW_H-cell grid. Node positions
 * are cell corners: a node covers the 4x4 cells around its position, and
 * lines run along cell edges. The whole tree is bigger than the DS's
 * largest background (64x64 cells, 512x512 px, wrapping around), so
 * main.c draws the 64x64 cells around the view into it, and again as the
 * view moves on. */
#define TECHVIEW_W     128
#define TECHVIEW_H     96
#define TECHVIEW_PLANE 64

typedef struct {
    TechLayoutNode nodes[TECH_NODE_COUNT];
    uint8_t visible[TECH_NODE_COUNT];
    int origin_x, origin_y;                /* the core's centre on the grid */
    int min_x, min_y, max_x, max_y;        /* cells covered by visible nodes, on the grid */
    /* line masks (LINE_* of gfx.h) of each grid cell */
    uint8_t gray[TECHVIEW_H][TECHVIEW_W], lit[TECHVIEW_H][TECHVIEW_W];
} TechView;

/* Lay out the tree (once) and work out what is visible (after research). */
void techview_init(TechView *v);
void techview_update(TechView *v, const World *w);

/* The node covering a grid cell, or -1; `part` (0..15) is which of its
 * 4x4 cells. */
int techview_node_at(const TechView *v, int px, int py, int *part);
/* Grid position (cell corner) of a node's centre. */
void techview_node_cell(const TechView *v, int node, int *px, int *py);
/* FRAME_* of a node: researched (accent), can spend (gray), can't (red);
 * and NODE_ICON_* for its icon. */
int techview_node_kind(const World *w, TechContent c);
int techview_node_icon(const World *w, TechContent c);
const char *techview_name(TechContent c);
/* The nearest visible node from `from` in a direction (0 right, 1 up,
 * 2 left, 3 down), or `from` if there is none. */
int techview_next(const TechView *v, int from, int dir);

/* The info box (ResearchDialog.rebuild()): the name, then what is still
 * missing or "Completado", then the research button. */
enum { TEXT_WHITE = 0, TEXT_LIGHT, TEXT_GRAY, TEXT_RED, TEXT_ACCENT };
typedef struct {
    char name[32];       /* item or block name, progress... */
    char amount[28];     /* "have / need" after the name */
    uint8_t name_color, amount_color;
    uint8_t item;        /* ItemId with an icon before the name, or 0 */
} TechLine;
#define TECH_INFO_LINES 5
typedef struct {
    TechLine lines[TECH_INFO_LINES];
    int count;
    int button;          /* -1 no research button, 0 disabled, 1 enabled */
    int width, height;   /* box size in cells, borders included */
    int button_row;      /* first row of the button inside the box */
} TechInfo;
void techview_info(const World *w, TechContent c, TechInfo *info);
/* the research button: Icon.ok and the label */
#define TECH_RESEARCH_LABEL "\x81 Investigar"
/* labels of the bottom button and the items box */
#define TECH_BACK_LABEL "\x80 Atras"
#define TECH_ITEMS_LABEL "Recursos totales"
/* ItemsDisplay: the items in the core, a box in the top left corner with
 * a header that folds it (collapsed: header only) */
typedef struct {
    int count;
    uint8_t item[ITEM_COUNT];
    char amount[ITEM_COUNT][8];
    int amount_w;                /* width of the amounts column */
    int width, height;           /* box, borders included */
} TechItems;
void techview_items(const World *w, int collapsed, TechItems *out);

/* The screen, in cells: the back button at the bottom (addCloseButton),
 * the items box in the top left corner. */
#define TECH_BACK_COL 9
#define TECH_BACK_W   14
#define TECH_BACK_ROW 21
/* Where the info box goes for a node, the view scrolled by (scx, scy)
 * cells: its top left corner at the node's top right one, like the
 * original's infoTable, kept inside the screen. 0 if the node is off it. */
int techview_box_place(const TechView *v, int node, int scx, int scy, const TechInfo *info, int *col, int *row);
/* Scroll (cells) that shows a node and its info box whole, the node below
 * row `top` (the items box): the original pans the view when the box goes
 * off the screen. */
void techview_focus(const TechView *v, int node, const TechInfo *info, int top, int *scx, int *scy);
/* UI.formatAmount */
void techview_amount(char *out, int n, int amount);

#endif
