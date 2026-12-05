/*
 * Mindustry DSi - the tech tree screen (see techview.h).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "techview.h"
#include "gfx.h"
#include "../core/sector.h"

#include <stdio.h>
#include <string.h>

#define HALF (TECH_NODE_CELLS / 2)   /* a node covers cells x - HALF .. x + HALF - 1 */

void techview_init(TechView *v) {
    memset(v, 0, sizeof(*v));
    tech_layout(v->nodes);
    /* the whole tree (every node) centred on the plane */
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    for (int i = 0; i < TECH_NODE_COUNT; i++) {
        if (v->nodes[i].x < x0) x0 = v->nodes[i].x;
        if (v->nodes[i].x > x1) x1 = v->nodes[i].x;
        if (v->nodes[i].y < y0) y0 = v->nodes[i].y;
        if (v->nodes[i].y > y1) y1 = v->nodes[i].y;
    }
    v->origin_x = TECHVIEW_PLANE / 2 - (x0 + x1) / 2;
    v->origin_y = TECHVIEW_PLANE / 2 - (y0 + y1) / 2;
}

static void mark(TechView *v, int x, int y, int mask, int lit) {
    if (x < 0 || y < 0 || x >= TECHVIEW_PLANE || y >= TECHVIEW_PLANE) return;
    if (lit) v->lit[y][x] |= (uint8_t)mask;
    else v->gray[y][x] |= (uint8_t)mask;
}

/* the 2x2 pixels around a cell corner */
static void dot(TechView *v, int gx, int gy, int lit) {
    mark(v, gx - 1, gy - 1, LINE_DOT_BR, lit);
    mark(v, gx, gy - 1, LINE_DOT_BL, lit);
    mark(v, gx - 1, gy, LINE_DOT_TR, lit);
    mark(v, gx, gy, LINE_DOT_TL, lit);
}

/* a straight run of line between two cell corners on the same row or
 * column: one pixel on each side of the cell edges it follows */
static void segment(TechView *v, int x0, int y0, int x1, int y1, int lit) {
    int dx = (x1 > x0) - (x1 < x0), dy = (y1 > y0) - (y1 < y0);
    int x = x0, y = y0;
    for (; x != x1 || y != y1; x += dx, y += dy) {
        dot(v, x, y, lit);
        if (dx) {
            int c = dx > 0 ? x : x - 1;
            mark(v, c, y - 1, LINE_EDGE_B, lit);
            mark(v, c, y, LINE_EDGE_T, lit);
        } else {
            int r = dy > 0 ? y : y - 1;
            mark(v, x - 1, r, LINE_EDGE_R, lit);
            mark(v, x, r, LINE_EDGE_L, lit);
        }
    }
    dot(v, x, y, lit);
}

void techview_update(TechView *v, const World *w) {
    memset(v->gray, 0, sizeof(v->gray));
    memset(v->lit, 0, sizeof(v->lit));
    v->min_x = v->min_y = TECHVIEW_PLANE;
    v->max_x = v->max_y = 0;
    for (int i = 0; i < TECH_NODE_COUNT; i++) {
        v->visible[i] = (uint8_t)world_research_visible(w, v->nodes[i].content);
        if (!v->visible[i]) continue;
        int x, y;
        techview_node_cell(v, i, &x, &y);
        if (x - HALF < v->min_x) v->min_x = x - HALF;
        if (y - HALF < v->min_y) v->min_y = y - HALF;
        if (x + HALF - 1 > v->max_x) v->max_x = x + HALF - 1;
        if (y + HALF - 1 > v->max_y) v->max_y = y + HALF - 1;
    }
    /* View.drawChildren(): from each node to each visible child, across at
     * the parent's height and then up or down; accent when both are
     * researched (and drawn over the gray ones) */
    for (int i = 1; i < TECH_NODE_COUNT; i++) {
        if (!v->visible[i]) continue;
        int p = v->nodes[i].parent, px, py, cx, cy;
        techview_node_cell(v, p, &px, &py);
        techview_node_cell(v, i, &cx, &cy);
        int lit = world_tech_unlocked(w, v->nodes[i].content) && world_tech_unlocked(w, v->nodes[p].content);
        segment(v, px, py, cx, py, lit);
        segment(v, cx, py, cx, cy, lit);
    }
}

void techview_node_cell(const TechView *v, int node, int *px, int *py) {
    *px = v->origin_x + v->nodes[node].x;
    *py = v->origin_y + v->nodes[node].y;
}

int techview_node_at(const TechView *v, int px, int py, int *part) {
    for (int i = 0; i < TECH_NODE_COUNT; i++) {
        if (!v->visible[i]) continue;
        int x, y;
        techview_node_cell(v, i, &x, &y);
        int dx = px - x + HALF, dy = py - y + HALF;   /* 0..3 inside */
        if (dx >= 0 && dy >= 0 && dx < TECH_NODE_CELLS && dy < TECH_NODE_CELLS) {
            if (part) *part = dy * TECH_NODE_CELLS + dx;
            return i;
        }
    }
    return -1;
}

int techview_node_kind(const World *w, TechContent c) {
    if (world_tech_unlocked(w, c)) return FRAME_ACCENT;   /* Tex.buttonOver */
    /* Tex.button if it can be paid, else buttonRed (also when not selectable) */
    return !TECH_IS_PRODUCE(c) && world_research_can_spend(w, (BlockId)c) ? FRAME_GRAY : FRAME_RED;
}

int techview_node_icon(const World *w, TechContent c) {
    if (!world_tech_selectable(w, c)) return NODE_ICON_LOCK;
    return world_tech_unlocked(w, c) ? NODE_ICON_NORMAL : NODE_ICON_GRAY;
}

const char *techview_name(TechContent c) {
    if (c == BLOCK_CORE) return "Nucleo: Shard";
    return tech_label(c);
}

int techview_next(const TechView *v, int from, int dir) {
    static const int fx[4] = { 1, 0, -1, 0 }, fy[4] = { 0, -1, 0, 1 };
    int best = from, best_score = 1 << 30;
    for (int i = 0; i < TECH_NODE_COUNT; i++) {
        if (!v->visible[i] || i == from) continue;
        int dx = v->nodes[i].x - v->nodes[from].x, dy = v->nodes[i].y - v->nodes[from].y;
        int ahead = dx * fx[dir] + dy * fy[dir], side = dx * fy[dir] - dy * fx[dir];
        if (ahead <= 0) continue;
        if (side < 0) side = -side;
        int score = ahead + side * 2;
        if (score < best_score) { best_score = score; best = i; }
    }
    return best;
}

void techview_amount(char *out, int n, int amount) {
    if (amount >= 1000000) snprintf(out, (size_t)n, "%dm", amount / 1000000);
    else if (amount >= 10000) snprintf(out, (size_t)n, "%dk", amount / 1000);
    else snprintf(out, (size_t)n, "%d", amount);
}

static TechLine *add_line(TechInfo *info) {
    TechLine *l = &info->lines[info->count++];
    memset(l, 0, sizeof(*l));
    return l;
}

void techview_info(const World *w, TechContent c, TechInfo *info) {
    memset(info, 0, sizeof(*info));
    int selectable = world_tech_selectable(w, c);
    TechLine *l = add_line(info);
    if (selectable) {
        snprintf(l->name, sizeof(l->name), "%s", techview_name(c));
    } else {
        snprintf(l->name, sizeof(l->name), "???");
        l->name_color = TEXT_ACCENT;
    }
    info->button = -1;
    if (world_tech_unlocked(w, c)) {
        l = add_line(info);
        snprintf(l->name, sizeof(l->name), "Completado");
        l->name_color = TEXT_ACCENT;
    } else if (!selectable) {
        /* the objectives still to complete, with Icon.cancel */
        l = add_line(info);
        snprintf(l->name, sizeof(l->name), "Requiere:");
        l->name_color = TEXT_LIGHT;
        l = add_line(info);
        if (TECH_IS_PRODUCE(c)) snprintf(l->name, sizeof(l->name), "> Producir %s", techview_name(c));
        else if (tech_tree[c].requires && !world_tech_unlocked(w, tech_tree[c].requires))
            snprintf(l->name, sizeof(l->name), "> Investigar %s", techview_name(tech_tree[c].requires));
        else snprintf(l->name, sizeof(l->name), "> Capturar %s", sector_defs[world_sector_missing(w, c)].label);
        snprintf(l->amount, sizeof(l->amount), " %s", "\x85");
        l->name_color = TEXT_LIGHT;
        l->amount_color = TEXT_RED;
        info->button = 0;
    } else {
        BlockId b = (BlockId)c;
        int pct = world_research_percent(w, b);
        if (pct >= 0) {
            l = add_line(info);
            snprintf(l->name, sizeof(l->name), "%d%% completado", pct);
            l->name_color = TEXT_LIGHT;
        }
        for (int i = ITEM_COPPER; i < ITEM_COUNT && info->count < TECH_INFO_LINES; i++) {
            int left = world_research_left(w, b, (ItemId)i);
            if (!left) continue;   /* finished stacks are skipped */
            int have = (int)w->core_items[i];
            char a[12], d[12];
            techview_amount(a, sizeof(a), have < left ? have : left);
            techview_amount(d, sizeof(d), left);
            l = add_line(info);
            l->item = (uint8_t)i;
            snprintf(l->name, sizeof(l->name), "%s", item_defs[i].label);
            snprintf(l->amount, sizeof(l->amount), " %s / %s", a, d);
            l->name_color = TEXT_LIGHT;
            l->amount_color = have > 0 ? TEXT_LIGHT : TEXT_RED;
        }
        info->button = world_research_can_spend(w, b);
    }
    int inner = (int)strlen(TECH_RESEARCH_LABEL) + 2;
    for (int i = 0; i < info->count; i++) {
        l = &info->lines[i];
        int len = (l->item ? 2 : 0) + (int)strlen(l->name) + (int)strlen(l->amount);
        if (len > inner) inner = len;
    }
    info->width = inner + 2;
    info->button_row = 1 + info->count;
    info->height = 2 + info->count + (info->button >= 0 ? 3 : 0);
}

void techview_items(const World *w, int collapsed, TechItems *out) {
    memset(out, 0, sizeof(*out));
    int name_w = 0;
    for (int i = ITEM_COPPER; i < ITEM_COUNT; i++) {
        if (!w->core_items[i]) continue;
        int k = out->count++;
        out->item[k] = (uint8_t)i;
        techview_amount(out->amount[k], sizeof(out->amount[k]), (int)w->core_items[i]);
        int a = (int)strlen(out->amount[k]), n = (int)strlen(item_defs[i].label);
        if (a > out->amount_w) out->amount_w = a;
        if (n > name_w) name_w = n;
    }
    /* header: label and the fold arrow; rows: amount, icon, name */
    int inner = (int)strlen(TECH_ITEMS_LABEL) + 2, row = out->amount_w + 3 + name_w;
    out->width = 2 + (row > inner ? row : inner);
    out->height = 3 + (collapsed ? 0 : out->count);
}

int techview_box_place(const TechView *v, int node, int scx, int scy, const TechInfo *info, int *col, int *row) {
    int gx, gy;
    techview_node_cell(v, node, &gx, &gy);
    int x = gx - scx, y = gy - scy;   /* the node covers x - 2 .. x + 1 */
    if (x < 1 || x > 31 || y < 1 || y > 23) return 0;
    *col = x + HALF;
    *row = y - HALF;
    if (*col + info->width > 32) *col = 32 - info->width;
    if (*row + info->height > TECH_BACK_ROW) *row = TECH_BACK_ROW - info->height;
    if (*col < 0) *col = 0;
    if (*row < 0) *row = 0;
    return 1;
}

void techview_focus(const TechView *v, int node, const TechInfo *info, int top, int *scx, int *scy) {
    int gx, gy;
    techview_node_cell(v, node, &gx, &gy);
    /* node and box inside: left edge >= 0, box right edge <= 32, top >= 0,
     * box and node above the back button */
    int lo_x = HALF, hi_x = 32 - HALF - info->width;
    int lo_y = HALF + top, hi_y = TECH_BACK_ROW + HALF - info->height;
    if (hi_y > TECH_BACK_ROW - HALF) hi_y = TECH_BACK_ROW - HALF;
    if (hi_x < lo_x) hi_x = lo_x;
    if (hi_y < lo_y) hi_y = lo_y;
    int x = gx - *scx, y = gy - *scy;
    if (x < lo_x) *scx = gx - lo_x;
    if (x > hi_x) *scx = gx - hi_x;
    if (y < lo_y) *scy = gy - lo_y;
    if (y > hi_y) *scy = gy - hi_y;
}
