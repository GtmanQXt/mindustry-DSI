/*
 * Mindustry DSi - world logic: the processors' interpreter (LExecutor),
 * memory cells, messages, switches and the logic displays' pictures.
 *
 * A processor's code is a list of instructions whose arguments are names
 * (LogicProc.names): variables, numbers, "strings", @constants and the
 * names of its links (message1, display1...). The links are the logic
 * blocks in its range, found by themselves (see README).
 * Original project: https://github.com/Anuken/Mindustry (GPLv3).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "world.h"

#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E 2.71828182845904523536
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *const logic_op_names[LOP_COUNT] = {
    "noop", "set", "op", "jump", "end", "stop", "wait", "read", "write", "print", "printflush",
    "draw", "drawflush", "getlink", "control", "sensor", "packcolor",
};
const char *const logic_math_names[LMATH_COUNT] = {
    "add", "sub", "mul", "div", "idiv", "mod", "pow", "equal", "notEqual", "land", "lessThan",
    "lessThanEq", "greaterThan", "greaterThanEq", "strictEqual", "shl", "shr", "or", "and", "xor",
    "not", "max", "min", "angle", "len", "abs", "log", "log10", "floor", "ceil", "sqrt", "rand",
    "sin", "cos", "tan", "asin", "acos", "atan",
};
const char *const logic_cond_names[LCOND_COUNT] = {
    "equal", "notEqual", "lessThan", "lessThanEq", "greaterThan", "greaterThanEq", "strictEqual", "always",
};
const char *const logic_draw_names[LDRAW_COUNT] = {
    "clear", "color", "col", "stroke", "line", "rect", "lineRect", "poly", "linePoly", "triangle",
};
const char *const logic_control_names[LCTRL_COUNT] = { "enabled", "config", "color" };

const char *const *logic_subs(int op, int *count) {
    switch (op) {
        case LOP_OP:      *count = LMATH_COUNT; return logic_math_names;
        case LOP_JUMP:    *count = LCOND_COUNT; return logic_cond_names;
        case LOP_DRAW:    *count = LDRAW_COUNT; return logic_draw_names;
        case LOP_CONTROL: *count = LCTRL_COUNT; return logic_control_names;
        default:          *count = 0; return 0;
    }
}

static const char *const draw_labels[LDRAW_COUNT][6] = {
    { "r", "g", "b" }, { "r", "g", "b", "a" }, { "color" }, { "width" },
    { "x", "y", "x2", "y2" }, { "x", "y", "width", "height" }, { "x", "y", "width", "height" },
    { "x", "y", "sides", "radius", "rotation" }, { "x", "y", "sides", "radius", "rotation" },
    { "x", "y", "x2", "y2", "x3", "y3" },
};

int logic_arg_count(int op, int sub) {
    switch (op) {
        case LOP_SET: case LOP_GETLINK: return 2;
        case LOP_OP: return sub == LMATH_NOT || (sub >= LMATH_ABS && sub != LMATH_RAND) || sub == LMATH_RAND ? 2 : 3;
        case LOP_JUMP: return sub == LCOND_ALWAYS ? 1 : 3;
        case LOP_WAIT: case LOP_PRINT: case LOP_PRINTFLUSH: case LOP_DRAWFLUSH: return 1;
        case LOP_READ: case LOP_WRITE: case LOP_SENSOR: return 3;
        case LOP_DRAW: {
            int n = 0;
            while (n < 6 && sub < LDRAW_COUNT && draw_labels[sub][n]) n++;
            return n;
        }
        case LOP_CONTROL: return 2;
        case LOP_PACKCOLOR: return 5;
        default: return 0;
    }
}

const char *logic_arg_label(int op, int sub, int arg) {
    static const char *const two[] = { "result", "value" };
    switch (op) {
        case LOP_SET: return two[arg & 1];
        case LOP_OP: return arg == 0 ? "result" : arg == 1 ? "a" : "b";
        case LOP_JUMP: return arg == 0 ? "linea" : arg == 1 ? "x" : "y";
        case LOP_WAIT: return "segundos";
        case LOP_READ: return arg == 0 ? "result" : arg == 1 ? "celda" : "pos";
        case LOP_WRITE: return arg == 0 ? "valor" : arg == 1 ? "celda" : "pos";
        case LOP_PRINT: return "texto";
        case LOP_PRINTFLUSH: return "mensaje";
        case LOP_DRAW: return sub < LDRAW_COUNT && arg < 6 && draw_labels[sub][arg] ? draw_labels[sub][arg] : "";
        case LOP_DRAWFLUSH: return "pantalla";
        case LOP_GETLINK: return arg == 0 ? "result" : "indice";
        case LOP_CONTROL: return arg == 0 ? "bloque" : "valor";
        case LOP_SENSOR: return arg == 0 ? "result" : arg == 1 ? "bloque" : "propiedad";
        case LOP_PACKCOLOR: return arg == 0 ? "result" : arg == 1 ? "r" : arg == 2 ? "g" : arg == 3 ? "b" : "a";
        default: return "";
    }
}

/* ---- blocks ---- */

int block_is_processor(int b) {
    return b == BLOCK_MICRO_PROCESSOR || b == BLOCK_LOGIC_PROCESSOR || b == BLOCK_HYPER_PROCESSOR;
}
int block_is_display(int b) {
    return b == BLOCK_LOGIC_DISPLAY || b == BLOCK_LARGE_LOGIC_DISPLAY || b == BLOCK_TILE_LOGIC_DISPLAY;
}
static int is_memory(int b) { return b == BLOCK_MEMORY_CELL || b == BLOCK_MEMORY_BANK; }

/* LogicDisplay.displaySize */
int logic_display_size(int b) {
    return b == BLOCK_LOGIC_DISPLAY ? 80 : b == BLOCK_LARGE_LOGIC_DISPLAY ? 176 : b == BLOCK_TILE_LOGIC_DISPLAY ? 32 : 0;
}

/* LogicBlock.range (tiles x 2, for the half tiles of even blocks) and
 * instructionsPerTick */
static int proc_range2(int b) { return b == BLOCK_MICRO_PROCESSOR ? 20 : b == BLOCK_LOGIC_PROCESSOR ? 44 : 84; }
int logic_ipt(int b) { return b == BLOCK_MICRO_PROCESSOR ? 2 : b == BLOCK_LOGIC_PROCESSOR ? 8 : 25; }

/* the name a block has among a processor's links (LogicBlock.getLinkName) */
static const char *link_prefix(int b) {
    switch (b) {
        case BLOCK_MESSAGE: return "message";
        case BLOCK_SWITCH: return "switch";
        case BLOCK_MICRO_PROCESSOR: case BLOCK_LOGIC_PROCESSOR: case BLOCK_HYPER_PROCESSOR: return "processor";
        case BLOCK_MEMORY_CELL: return "cell";
        case BLOCK_MEMORY_BANK: return "bank";
        case BLOCK_LOGIC_DISPLAY: case BLOCK_LARGE_LOGIC_DISPLAY: case BLOCK_TILE_LOGIC_DISPLAY: return "display";
        case BLOCK_ILLUMINATOR: return "illuminator";
        default: return 0;
    }
}

/* ---- slots of World.logic: tile timer = slot + 1, checked against the
 * owner kept with the slot (a slot whose owner is gone is free) ---- */

static Tile *origin_tile(World *w, int x, int y, int *ox, int *oy) {
    Tile *t = world_tile(w, x, y);
    if (!t) return 0;
    world_origin(w, x, y, ox, oy);
    return world_tile(w, *ox, *oy);
}

static int owner_holds(World *w, const LogicOwner *o, int slot, int (*kind)(int)) {
    if (!o->used) return 0;
    Tile *t = world_tile(w, o->x, o->y);
    return t && t->part == 0 && kind(t->block) && t->timer == slot + 1;
}

static int proc_holds(World *w, int slot) {
    const LogicProc *p = &w->logic.procs[slot];
    if (!p->used) return 0;
    Tile *t = world_tile(w, p->x, p->y);
    return t && t->part == 0 && block_is_processor(t->block) && t->timer == slot + 1;
}

static void resolve_all(World *w, LogicProc *p);

LogicProc *world_logic_proc(World *w, int x, int y, int create) {
    int ox, oy;
    Tile *t = origin_tile(w, x, y, &ox, &oy);
    if (!t || !block_is_processor(t->block)) return 0;
    if (t->timer && t->timer <= LOGIC_PROCS) {
        LogicProc *p = &w->logic.procs[t->timer - 1];
        if (p->used && p->x == ox && p->y == oy) return p;
    }
    if (!create) return 0;
    for (int s = 0; s < LOGIC_PROCS; s++) {
        if (proc_holds(w, s)) continue;
        LogicProc *p = &w->logic.procs[s];
        memset(p, 0, sizeof(*p));
        p->used = 1;
        p->x = (int16_t)ox;
        p->y = (int16_t)oy;
        t->timer = (uint16_t)(s + 1);
        resolve_all(w, p);
        return p;
    }
    return 0;
}

static int is_message(int b) { return b == BLOCK_MESSAGE; }

char *world_message(World *w, int x, int y, int create) {
    int ox, oy;
    Tile *t = origin_tile(w, x, y, &ox, &oy);
    if (!t || t->block != BLOCK_MESSAGE) return 0;
    LogicState *l = &w->logic;
    if (t->timer && t->timer <= LOGIC_MESSAGES && l->msg_owner[t->timer - 1].used &&
        l->msg_owner[t->timer - 1].x == ox && l->msg_owner[t->timer - 1].y == oy)
        return l->messages[t->timer - 1];
    if (!create) return 0;
    for (int s = 0; s < LOGIC_MESSAGES; s++) {
        if (owner_holds(w, &l->msg_owner[s], s, is_message)) continue;
        l->msg_owner[s] = (LogicOwner){ 1, 0, (int16_t)ox, (int16_t)oy };
        memset(l->messages[s], 0, LOGIC_MESSAGE_LEN);
        t->timer = (uint16_t)(s + 1);
        return l->messages[s];
    }
    return 0;
}

/* MemoryBlock.memoryCapacity: a cell 64 values (one slot), a bank 512 (8) */
double *world_memory(World *w, int x, int y, int create, int *capacity) {
    int ox, oy;
    Tile *t = origin_tile(w, x, y, &ox, &oy);
    if (!t || !is_memory(t->block)) return 0;
    int n = t->block == BLOCK_MEMORY_BANK ? 8 : 1;
    if (capacity) *capacity = n * LOGIC_MEM_SLOT;
    LogicState *l = &w->logic;
    if (t->timer && t->timer + n - 1 <= LOGIC_MEM_SLOTS && l->mem_owner[t->timer - 1].used &&
        l->mem_owner[t->timer - 1].x == ox && l->mem_owner[t->timer - 1].y == oy)
        return l->mem[t->timer - 1];
    if (!create) return 0;
    for (int s = 0; s + n <= LOGIC_MEM_SLOTS; s++) {
        int open = 1;
        for (int k = 0; k < n && open; k++) {
            /* a slot is taken by the first slot of a cell or bank holding it */
            for (int f = s + k; f >= 0 && f > s + k - 8 && open; f--)
                if (owner_holds(w, &l->mem_owner[f], f, is_memory)) {
                    Tile *o = world_tile(w, l->mem_owner[f].x, l->mem_owner[f].y);
                    int len = o->block == BLOCK_MEMORY_BANK ? 8 : 1;
                    if (f + len > s + k) open = 0;
                }
        }
        if (!open) continue;
        for (int k = 0; k < n; k++) l->mem_owner[s + k] = (LogicOwner){ 0, 0, 0, 0 };
        l->mem_owner[s] = (LogicOwner){ 1, 0, (int16_t)ox, (int16_t)oy };
        memset(l->mem[s], 0, sizeof(double) * LOGIC_MEM_SLOT * (size_t)n);
        t->timer = (uint16_t)(s + 1);
        return l->mem[s];
    }
    return 0;
}

int world_switch_toggle(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (!t || t->block != BLOCK_SWITCH) return -1;
    t->aux = !t->aux;
    return t->aux;
}

/* ---- the displays' pictures (not saved, as in the original) ---- */

#define LOGIC_DISPLAYS 16
typedef struct { int32_t tile; uint8_t block, version; uint8_t *px; } Display;
static Display displays[LOGIC_DISPLAYS];

static Display *display_of(const World *w, int x, int y, int create) {
    int ox, oy;
    const Tile *t = world_tile_c(w, x, y);
    if (!t || !block_is_display(t->block)) return 0;
    world_origin(w, x, y, &ox, &oy);
    int32_t idx = oy * WORLD_W + ox;
    int res = block_defs[t->block].size * LOGIC_PX_PER_TILE, spare = -1;
    for (int i = 0; i < LOGIC_DISPLAYS; i++) {
        Display *d = &displays[i];
        if (d->px && d->tile == idx && d->block == t->block) return d;
        if (spare < 0 && d->px) {
            const Tile *o = world_tile_c(w, d->tile % WORLD_W, d->tile / WORLD_W);
            if (!o || o->block != d->block || o->part) spare = i;   /* its display is gone */
        }
        if (spare < 0 && !d->px) spare = i;
    }
    if (!create || spare < 0) return 0;
    Display *d = &displays[spare];
    free(d->px);
    d->px = calloc(1, (size_t)(res * res));
    if (!d->px) return 0;
    d->tile = idx;
    d->block = t->block;
    d->version++;
    return d;
}

const uint8_t *logic_display_pixels(const World *w, int x, int y, int *res, int *version) {
    Display *d = display_of(w, x, y, 0);
    if (!d) return 0;
    if (res) *res = block_defs[d->block].size * LOGIC_PX_PER_TILE;
    if (version) *version = d->version;
    return d->px;
}

static uint8_t draw_count[LOGIC_PROCS];

void logic_reset_runtime(World *w) {
    for (int i = 0; i < LOGIC_DISPLAYS; i++) {
        free(displays[i].px);
        displays[i].px = 0;
        displays[i].tile = -1;
    }
    memset(draw_count, 0, sizeof(draw_count));
    if (w)
        for (int i = 0; i < LOGIC_PROCS; i++) w->logic.procs[i].links_gen = 0;   /* links found again */
}

/* draw commands waiting for drawflush, per processor slot */
typedef struct { uint8_t type, color, stroke, pad; int16_t a[6]; } DrawCmd;
static DrawCmd draw_queue[LOGIC_PROCS][LOGIC_DRAW];
static uint8_t draw_color[LOGIC_PROCS] = { [0 ... LOGIC_PROCS - 1] = 0xff }, draw_stroke[LOGIC_PROCS];

static uint8_t rgb332(int r, int g, int b) {
    r = r < 0 ? 0 : r > 255 ? 255 : r;
    g = g < 0 ? 0 : g > 255 ? 255 : g;
    b = b < 0 ? 0 : b > 255 ? 255 : b;
    return (uint8_t)((r >> 5) << 5 | (g >> 5) << 2 | (b >> 6));
}

typedef struct { uint8_t *px; int res; uint8_t c; } Canvas;

static void plot(const Canvas *cv, int x, int y) {
    if (x >= 0 && y >= 0 && x < cv->res && y < cv->res) cv->px[y * cv->res + x] = cv->c;
}

static void fill_rect(const Canvas *cv, int x0, int y0, int x1, int y1) {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) plot(cv, x, y);
}

static void thick_line(const Canvas *cv, int x0, int y0, int x1, int y1, int r) {
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        fill_rect(cv, x0 - r / 2, y0 - r / 2, x0 + (r - 1) / 2, y0 + (r - 1) / 2);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * e;
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}

static int64_t edge(int ax, int ay, int bx, int by, int px, int py) {
    return (int64_t)(bx - ax) * (py - ay) - (int64_t)(by - ay) * (px - ax);
}

static void fill_triangle(const Canvas *cv, int x0, int y0, int x1, int y1, int x2, int y2) {
    int minx = x0 < x1 ? (x0 < x2 ? x0 : x2) : (x1 < x2 ? x1 : x2);
    int maxx = x0 > x1 ? (x0 > x2 ? x0 : x2) : (x1 > x2 ? x1 : x2);
    int miny = y0 < y1 ? (y0 < y2 ? y0 : y2) : (y1 < y2 ? y1 : y2);
    int maxy = y0 > y1 ? (y0 > y2 ? y0 : y2) : (y1 > y2 ? y1 : y2);
    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx >= cv->res) maxx = cv->res - 1;
    if (maxy >= cv->res) maxy = cv->res - 1;
    int64_t area = edge(x0, y0, x1, y1, x2, y2);
    if (!area) { thick_line(cv, x0, y0, x1, y1, 1); thick_line(cv, x1, y1, x2, y2, 1); return; }
    for (int y = miny; y <= maxy; y++)
        for (int x = minx; x <= maxx; x++) {
            int64_t a = edge(x1, y1, x2, y2, x, y), b = edge(x2, y2, x0, y0, x, y), c = edge(x0, y0, x1, y1, x, y);
            if ((area > 0 && a >= 0 && b >= 0 && c >= 0) || (area < 0 && a <= 0 && b <= 0 && c <= 0)) plot(cv, x, y);
        }
}

/* the display's coordinates (displaySize, y up) to the picture's */
static int map_x(int v, int res, int size) { return v * res / size; }
static int map_y(int v, int res, int size) { return res - 1 - v * res / size; }

static void poly_points(const DrawCmd *c, int res, int size, int *px, int *py, int n) {
    for (int i = 0; i < n; i++) {
        double a = (c->a[4] + 360.0 * i / n) * M_PI / 180;
        px[i] = map_x((int)lround(c->a[0] + cos(a) * c->a[3]), res, size);
        py[i] = map_y((int)lround(c->a[1] + sin(a) * c->a[3]), res, size);
    }
}

static void rasterize(Display *d, const DrawCmd *cmds, int count) {
    int size = logic_display_size(d->block), res = block_defs[d->block].size * LOGIC_PX_PER_TILE;
    for (int i = 0; i < count; i++) {
        const DrawCmd *c = &cmds[i];
        Canvas cv = { d->px, res, c->color };
        int r = c->stroke * res / size;
        if (r < 1) r = 1;
        switch (c->type) {
            case LDRAW_CLEAR:
                memset(d->px, rgb332(c->a[0], c->a[1], c->a[2]), (size_t)(res * res));
                break;
            case LDRAW_LINE:
                thick_line(&cv, map_x(c->a[0], res, size), map_y(c->a[1], res, size), map_x(c->a[2], res, size),
                           map_y(c->a[3], res, size), r);
                break;
            case LDRAW_RECT:
                if (c->a[2] && c->a[3])
                    fill_rect(&cv, map_x(c->a[0], res, size), map_y(c->a[1], res, size),
                              map_x(c->a[0] + c->a[2], res, size) - (c->a[2] > 0),
                              map_y(c->a[1] + c->a[3], res, size) + (c->a[3] > 0));
                break;
            case LDRAW_LINE_RECT: {
                int x0 = map_x(c->a[0], res, size), y0 = map_y(c->a[1], res, size);
                int x1 = map_x(c->a[0] + c->a[2], res, size), y1 = map_y(c->a[1] + c->a[3], res, size);
                thick_line(&cv, x0, y0, x1, y0, r);
                thick_line(&cv, x1, y0, x1, y1, r);
                thick_line(&cv, x1, y1, x0, y1, r);
                thick_line(&cv, x0, y1, x0, y0, r);
                break;
            }
            case LDRAW_POLY: case LDRAW_LINE_POLY: {
                int n = c->a[2] < 3 ? 3 : c->a[2] > 32 ? 32 : c->a[2], px[32], py[32];
                poly_points(c, res, size, px, py, n);
                int cx = map_x(c->a[0], res, size), cy = map_y(c->a[1], res, size);
                for (int k = 0; k < n; k++) {
                    int j = (k + 1) % n;
                    if (c->type == LDRAW_POLY) fill_triangle(&cv, cx, cy, px[k], py[k], px[j], py[j]);
                    else thick_line(&cv, px[k], py[k], px[j], py[j], r);
                }
                break;
            }
            case LDRAW_TRIANGLE:
                fill_triangle(&cv, map_x(c->a[0], res, size), map_y(c->a[1], res, size), map_x(c->a[2], res, size),
                              map_y(c->a[3], res, size), map_x(c->a[4], res, size), map_y(c->a[5], res, size));
                break;
            default: break;
        }
    }
    d->version++;
}

/* ---- names ---- */

static const char *const sense_names[LSENSE_COUNT] = {
    "@health", "@maxHealth", "@enabled", "@totalItems", "@x", "@y", "@size", "@memoryCapacity", "@color",
};
static const char *const dyn_names[] = { "@time", "@tick", "@ipt", "@links", "@thisx", "@thisy" };

static int parse_number(const char *s, double *out) {
    if (!strcmp(s, "true")) { *out = 1; return 1; }
    if (!strcmp(s, "false")) { *out = 0; return 1; }
    if (s[0] == '0' && s[1] == 'x' && s[2]) {
        char *end;
        long v = strtol(s + 2, &end, 16);
        if (*end) return 0;
        *out = (double)v;
        return 1;
    }
    char *end;
    double v = strtod(s, &end);
    if (end == s || *end || !((s[0] >= '0' && s[0] <= '9') || s[0] == '-' || s[0] == '.')) return 0;
    *out = v;
    return 1;
}

static void set_const(LogicProc *p, int i, double num, int32_t obj) {
    p->name_kind[i] = LNAME_CONST;
    p->vals[i].num = num;
    p->vals[i].obj = obj;
}

/* what name i is, and its starting value */
static void resolve_name(World *w, LogicProc *p, int i) {
    const char *s = p->names[i];
    double v;
    p->name_aux[i] = 0;
    p->vals[i].num = 0;
    p->vals[i].obj = LOBJ_NULL;
    if (!s[0]) { p->name_kind[i] = LNAME_FREE; return; }
    if (!strcmp(s, "null")) { set_const(p, i, 0, LOBJ_NULL); return; }
    if (parse_number(s, &v)) { set_const(p, i, v, 0); return; }
    if (s[0] == '"') { set_const(p, i, 0, LOBJ_STRING | i); return; }
    if (s[0] == '@') {
        if (!strcmp(s, "@counter")) { p->name_kind[i] = LNAME_COUNTER; return; }
        if (!strcmp(s, "@this")) { set_const(p, i, 0, LOBJ_BUILDING | (p->y * WORLD_W + p->x)); return; }
        if (!strcmp(s, "@pi")) { set_const(p, i, M_PI, 0); return; }
        if (!strcmp(s, "@e")) { set_const(p, i, M_E, 0); return; }
        if (!strcmp(s, "@degToRad")) { set_const(p, i, M_PI / 180, 0); return; }
        if (!strcmp(s, "@radToDeg")) { set_const(p, i, 180 / M_PI, 0); return; }
        for (unsigned k = 0; k < sizeof(dyn_names) / sizeof(dyn_names[0]); k++)
            if (!strcmp(s, dyn_names[k])) { p->name_kind[i] = LNAME_DYNAMIC; p->name_aux[i] = (uint8_t)k; return; }
        for (int k = 0; k < LSENSE_COUNT; k++)
            if (!strcmp(s, sense_names[k])) { set_const(p, i, 0, LOBJ_SENSE | k); return; }
        for (int k = ITEM_COPPER; k < ITEM_COUNT; k++)
            if (!strcmp(s + 1, item_defs[k].name)) { set_const(p, i, 0, LOBJ_ITEM | k); return; }
        for (int k = 1; k < BLOCK_COUNT; k++)
            if (!strcmp(s + 1, block_defs[k].name)) { set_const(p, i, 0, LOBJ_BLOCK | k); return; }
        set_const(p, i, 0, LOBJ_NULL);   /* an unknown constant: null */
        return;
    }
    /* message1, display2...: one of the links */
    static const char *const prefixes[] = { "message", "switch", "processor", "cell", "bank", "display", "illuminator" };
    for (unsigned k = 0; k < sizeof(prefixes) / sizeof(prefixes[0]); k++) {
        size_t n = strlen(prefixes[k]);
        if (!strncmp(s, prefixes[k], n) && s[n] >= '1' && s[n] <= '9' && atoi(s + n) <= LOGIC_LINKS) {
            const char *d = s + n;
            while (*d >= '0' && *d <= '9') d++;
            if (*d) break;
            p->name_kind[i] = LNAME_LINK;
            p->links_gen = 0;   /* find it among the links */
            return;
        }
    }
    p->name_kind[i] = LNAME_VAR;
    (void)w;
}

static void resolve_all(World *w, LogicProc *p) {
    for (int i = 0; i < LOGIC_NAMES; i++) resolve_name(w, p, i);
    p->links_gen = 0;
}

int logic_name(LogicProc *p, const char *text) {
    char buf[LOGIC_NAME_LEN];
    snprintf(buf, sizeof(buf), "%s", text);
    if (!buf[0]) return 0;
    for (int i = 0; i < LOGIC_NAMES; i++)
        if (p->name_kind[i] != LNAME_FREE && !strcmp(p->names[i], buf)) return i + 1;
    /* names no instruction uses any more are free */
    uint8_t used[LOGIC_NAMES] = { 0 };
    for (int k = 0; k < p->count; k++)
        for (int a = 0; a < 6; a++)
            if (p->code[k].a[a]) used[p->code[k].a[a] - 1] = 1;
    for (int i = 0; i < LOGIC_NAMES; i++)
        if (!used[i] || p->name_kind[i] == LNAME_FREE) {
            memcpy(p->names[i], buf, sizeof(buf));
            p->name_kind[i] = LNAME_VAR;   /* resolved by logic_code_changed */
            return i + 1;
        }
    return 0;
}

void logic_code_changed(World *w, LogicProc *p) {
    /* names no instruction uses are dropped */
    uint8_t used[LOGIC_NAMES] = { 0 };
    for (int k = 0; k < p->count; k++)
        for (int a = 0; a < 6; a++)
            if (p->code[k].a[a]) used[p->code[k].a[a] - 1] = 1;
    for (int i = 0; i < LOGIC_NAMES; i++)
        if (!used[i]) memset(p->names[i], 0, LOGIC_NAME_LEN);
    resolve_all(w, p);
    p->pc = 0;
    p->stopped = 0;
    p->wait_until = 0;
    p->print_len = 0;
    int s = (int)(p - w->logic.procs);
    draw_count[s] = 0;
    draw_color[s] = 0xff;
    draw_stroke[s] = 1;
}

/* ---- links: the logic blocks in range, the nearest first ---- */

static int32_t link_tile[LOGIC_PROCS][LOGIC_LINKS];
static uint8_t link_count[LOGIC_PROCS];

static void rebuild_links(World *w, LogicProc *p) {
    int s = (int)(p - w->logic.procs), b = world_tile(w, p->x, p->y)->block;
    int size = block_defs[b].size, cx2 = p->x * 2 + size, cy2 = p->y * 2 + size, r2 = proc_range2(b);
    int32_t dist[LOGIC_LINKS];
    int n = 0, reach = r2 / 2 + 4;
    for (int y = p->y - reach; y <= p->y + size + reach; y++)
        for (int x = p->x - reach; x <= p->x + size + reach; x++) {
            const Tile *t = world_tile_c(w, x, y);
            if (!t || t->part || !link_prefix(t->block) || (x == p->x && y == p->y)) continue;
            int bs = block_defs[t->block].size, dx = x * 2 + bs - cx2, dy = y * 2 + bs - cy2;
            int32_t d = dx * dx + dy * dy, lim = r2 + bs;
            if (d > lim * lim) continue;
            /* insertion by distance */
            int k = n < LOGIC_LINKS ? n++ : LOGIC_LINKS;
            if (k == LOGIC_LINKS && d >= dist[LOGIC_LINKS - 1]) continue;
            if (k == LOGIC_LINKS) k = LOGIC_LINKS - 1;
            while (k > 0 && dist[k - 1] > d) { dist[k] = dist[k - 1]; link_tile[s][k] = link_tile[s][k - 1]; k--; }
            dist[k] = d;
            link_tile[s][k] = y * WORLD_W + x;
        }
    link_count[s] = (uint8_t)n;
    /* the names: the block's prefix and its number among those links */
    for (int i = 0; i < LOGIC_NAMES; i++) {
        if (p->name_kind[i] != LNAME_LINK) continue;
        p->vals[i].num = 0;
        p->vals[i].obj = LOBJ_NULL;
        int want = 0;
        const char *nm = p->names[i];
        while (*nm && (*nm < '0' || *nm > '9')) nm++;
        want = atoi(nm);
        size_t plen = (size_t)(nm - p->names[i]);
        for (int k = 0, seen = 0; k < n; k++) {
            const Tile *t = &w->tiles[link_tile[s][k]];
            const char *pre = link_prefix(t->block);
            if (strlen(pre) != plen || strncmp(pre, p->names[i], plen)) continue;
            if (++seen == want) { p->vals[i].obj = LOBJ_BUILDING | link_tile[s][k]; break; }
        }
    }
    p->links_gen = world_blocks_gen() + 1;
}

int logic_links(World *w, LogicProc *p, int32_t *tiles, int max) {
    if (p->links_gen != world_blocks_gen() + 1) rebuild_links(w, p);
    int s = (int)(p - w->logic.procs), n = link_count[s] < max ? link_count[s] : max;
    for (int i = 0; i < n; i++) tiles[i] = link_tile[s][i];
    return link_count[s];
}

/* ---- the interpreter ---- */

static LogicValue null_value = { 0, LOBJ_NULL, 0 };

static LogicValue get(World *w, LogicProc *p, int a) {
    if (!a) return null_value;
    int i = a - 1;
    LogicValue v = p->vals[i];
    switch (p->name_kind[i]) {
        case LNAME_COUNTER: v.num = p->pc; v.obj = 0; break;
        case LNAME_DYNAMIC: {
            int s = (int)(p - w->logic.procs);
            v.obj = 0;
            switch (p->name_aux[i]) {
                case LDYN_TIME: v.num = (double)w->tick * 1000 / 60; break;
                case LDYN_TICK: v.num = w->tick; break;
                case LDYN_IPT: v.num = logic_ipt(world_tile(w, p->x, p->y)->block); break;
                case LDYN_LINKS: v.num = link_count[s]; break;
                case LDYN_THIS_X: v.num = p->x + block_defs[world_tile(w, p->x, p->y)->block].size / 2; break;
                default: v.num = p->y + block_defs[world_tile(w, p->x, p->y)->block].size / 2; break;
            }
            break;
        }
        default: break;
    }
    return v;
}

static double num(World *w, LogicProc *p, int a) {
    LogicValue v = get(w, p, a);
    return v.obj == 0 ? v.num : v.obj == LOBJ_NULL ? 0 : 1;
}

static void put(LogicProc *p, int a, LogicValue v) {
    if (!a) return;
    int i = a - 1;
    if (p->name_kind[i] == LNAME_VAR) p->vals[i] = v;
    else if (p->name_kind[i] == LNAME_COUNTER && v.obj == 0) p->pc = (uint16_t)(v.num < 0 ? 0 : v.num);
}

static void put_num(LogicProc *p, int a, double n) {
    LogicValue v = { isnan(n) || isinf(n) ? 0 : n, 0, 0 };
    put(p, a, v);
}

/* the building a value points at (its origin), NULL if none */
static Tile *building(World *w, LogicValue v, int *x, int *y) {
    if (LOBJ_KIND(v.obj) != LOBJ_BUILDING) return 0;
    int i = LOBJ_DATA(v.obj);
    if (i >= WORLD_W * WORLD_H) return 0;
    *x = i % WORLD_W;
    *y = i / WORLD_W;
    Tile *t = &w->tiles[i];
    return t->block == BLOCK_AIR || t->block == BLOCK_ROCK || t->part ? 0 : t;
}

static int values_equal(LogicValue a, LogicValue b, int strict) {
    if (a.obj == 0 && b.obj == 0) return fabs(a.num - b.num) < 0.000001;
    if (strict) return a.obj == b.obj && (a.obj != 0 || a.num == b.num);
    if (a.obj == 0 || b.obj == 0) {   /* an object as a number: 1, null 0 */
        double x = a.obj == 0 ? a.num : a.obj == LOBJ_NULL ? 0 : 1, y = b.obj == 0 ? b.num : b.obj == LOBJ_NULL ? 0 : 1;
        return fabs(x - y) < 0.000001;
    }
    return a.obj == b.obj;
}

static double math_op(int op, double a, double b, LogicValue va, LogicValue vb, uint32_t *rng) {
    switch (op) {
        case LMATH_ADD: return a + b;
        case LMATH_SUB: return a - b;
        case LMATH_MUL: return a * b;
        case LMATH_DIV: return a / b;
        case LMATH_IDIV: return floor(a / b);
        case LMATH_MOD: return fmod(a, b);
        case LMATH_POW: return pow(a, b);
        case LMATH_EQUAL: return values_equal(va, vb, 0);
        case LMATH_NOT_EQUAL: return !values_equal(va, vb, 0);
        case LMATH_LAND: return a != 0 && b != 0;
        case LMATH_LESS: return a < b;
        case LMATH_LESS_EQ: return a <= b;
        case LMATH_GREATER: return a > b;
        case LMATH_GREATER_EQ: return a >= b;
        case LMATH_STRICT_EQUAL: return values_equal(va, vb, 1);
        case LMATH_SHL: return (double)((int64_t)a << ((int64_t)b & 63));
        case LMATH_SHR: return (double)((int64_t)a >> ((int64_t)b & 63));
        case LMATH_OR: return (double)((int64_t)a | (int64_t)b);
        case LMATH_AND: return (double)((int64_t)a & (int64_t)b);
        case LMATH_XOR: return (double)((int64_t)a ^ (int64_t)b);
        case LMATH_NOT: return (double)(~(int64_t)a);
        case LMATH_MAX: return a > b ? a : b;
        case LMATH_MIN: return a < b ? a : b;
        case LMATH_ANGLE: { double d = atan2(b, a) * 180 / M_PI; return d < 0 ? d + 360 : d; }
        case LMATH_LEN: return sqrt(a * a + b * b);
        case LMATH_ABS: return fabs(a);
        case LMATH_LOG: return log(a);
        case LMATH_LOG10: return log10(a);
        case LMATH_FLOOR: return floor(a);
        case LMATH_CEIL: return ceil(a);
        case LMATH_SQRT: return sqrt(a);
        case LMATH_RAND:
            *rng = *rng * 1664525u + 1013904223u;
            return (*rng >> 8) / 16777216.0 * a;
        case LMATH_SIN: return sin(a * M_PI / 180);
        case LMATH_COS: return cos(a * M_PI / 180);
        case LMATH_TAN: return tan(a * M_PI / 180);
        case LMATH_ASIN: return asin(a) * 180 / M_PI;
        case LMATH_ACOS: return acos(a) * 180 / M_PI;
        case LMATH_ATAN: return atan(a) * 180 / M_PI;
        default: return 0;
    }
}

static void print_append(LogicProc *p, const char *s) {
    while (*s && p->print_len < LOGIC_PRINT - 1) {
        /* "\n" in a string is a new line */
        if (s[0] == '\\' && s[1] == 'n') { p->print[p->print_len++] = '\n'; s += 2; continue; }
        p->print[p->print_len++] = *s++;
    }
    p->print[p->print_len] = 0;
}

void logic_value_text(const World *w, const LogicProc *p, LogicValue v, char *out, int size) {
    if (v.obj == 0) {
        if (fabs(v.num - (double)(int64_t)v.num) < 0.00001 && fabs(v.num) < 1e15)
            snprintf(out, (size_t)size, "%lld", (long long)llround(v.num));
        else snprintf(out, (size_t)size, "%g", v.num);
        return;
    }
    switch (LOBJ_KIND(v.obj)) {
        case LOBJ_STRING: {
            const char *s = p->names[LOBJ_DATA(v.obj) % LOGIC_NAMES] + 1;
            int n = (int)strlen(s);
            if (n && s[n - 1] == '"') n--;
            snprintf(out, (size_t)size, "%.*s", n, s);
            return;
        }
        case LOBJ_ITEM: snprintf(out, (size_t)size, "%s", item_defs[LOBJ_DATA(v.obj) % ITEM_COUNT].name); return;
        case LOBJ_BLOCK: snprintf(out, (size_t)size, "%s", block_defs[LOBJ_DATA(v.obj) % BLOCK_COUNT].name); return;
        case LOBJ_BUILDING: {
            int i = LOBJ_DATA(v.obj) % (WORLD_W * WORLD_H);
            snprintf(out, (size_t)size, "%s", block_defs[w->tiles[i].block].name);
            return;
        }
        case LOBJ_SENSE: snprintf(out, (size_t)size, "%s", sense_names[LOBJ_DATA(v.obj) % LSENSE_COUNT] + 1); return;
        default: snprintf(out, (size_t)size, "null"); return;
    }
}

/* SensorI: what a building tells */
static LogicValue sense(World *w, LogicValue target, LogicValue prop) {
    LogicValue r = { 0, LOBJ_NULL, 0 };
    int x, y;
    Tile *t = building(w, target, &x, &y);
    if (!t) return r;
    r.obj = 0;
    int b = t->block;
    if (LOBJ_KIND(prop.obj) == LOBJ_ITEM) {
        r.num = world_block_item(w, x, y, (ItemId)LOBJ_DATA(prop.obj));
        return r;
    }
    if (LOBJ_KIND(prop.obj) != LOBJ_SENSE) { r.obj = LOBJ_NULL; return r; }
    switch (LOBJ_DATA(prop.obj)) {
        case LSENSE_HEALTH: r.num = block_is_core(b) ? world_core_health(w) : t->health; break;
        case LSENSE_MAX_HEALTH: r.num = block_defs[b].health; break;
        case LSENSE_ENABLED: r.num = b == BLOCK_SWITCH ? t->aux : b == BLOCK_ILLUMINATOR ? !t->aux : 1; break;
        case LSENSE_TOTAL_ITEMS: {
            int n = 0;
            for (int i = ITEM_COPPER; i < ITEM_COUNT; i++) n += world_block_item(w, x, y, (ItemId)i);
            r.num = n;
            break;
        }
        case LSENSE_X: r.num = x + (block_defs[b].size - 1) / 2.0; break;
        case LSENSE_Y: r.num = y + (block_defs[b].size - 1) / 2.0; break;
        case LSENSE_SIZE: r.num = block_defs[b].size; break;
        case LSENSE_MEMORY: r.num = is_memory(b) ? (b == BLOCK_MEMORY_BANK ? 512 : 64) : 0; break;
        case LSENSE_COLOR:
            r.num = b == BLOCK_ILLUMINATOR && t->slot_item[3]
                  ? (double)((uint32_t)t->slot_item[0] << 24 | (uint32_t)t->slot_item[1] << 16 | (uint32_t)t->slot_item[2] << 8 | 0xff)
                  : 0;
            break;
        default: break;
    }
    return r;
}

static void unpack_color(double c, int *r, int *g, int *b) {
    uint32_t v = (uint32_t)(int64_t)c;
    *r = (int)(v >> 24 & 255);
    *g = (int)(v >> 16 & 255);
    *b = (int)(v >> 8 & 255);
}

/* one instruction; returns 0 when the processor must stop for this tick */
static int exec(World *w, LogicProc *p, const LogicInstr *in) {
    int s = (int)(p - w->logic.procs);
    switch (in->op) {
        case LOP_SET: put(p, in->a[0], get(w, p, in->a[1])); break;
        case LOP_OP: {
            LogicValue va = get(w, p, in->a[1]), vb = get(w, p, in->a[2]);
            double a = num(w, p, in->a[1]), b = num(w, p, in->a[2]);
            put_num(p, in->a[0], math_op(in->sub, a, b, va, vb, &w->rng));
            break;
        }
        case LOP_JUMP: {
            int go = in->sub == LCOND_ALWAYS;
            if (!go) {
                LogicValue va = get(w, p, in->a[1]), vb = get(w, p, in->a[2]);
                double a = num(w, p, in->a[1]), b = num(w, p, in->a[2]);
                switch (in->sub) {
                    case LCOND_EQUAL: go = values_equal(va, vb, 0); break;
                    case LCOND_NOT_EQUAL: go = !values_equal(va, vb, 0); break;
                    case LCOND_LESS: go = a < b; break;
                    case LCOND_LESS_EQ: go = a <= b; break;
                    case LCOND_GREATER: go = a > b; break;
                    case LCOND_GREATER_EQ: go = a >= b; break;
                    default: go = values_equal(va, vb, 1); break;
                }
            }
            int target = (int)num(w, p, in->a[0]);
            if (go && target >= 0 && target < p->count) p->pc = (uint16_t)target;
            break;
        }
        case LOP_END: p->pc = 0; break;
        case LOP_STOP: p->stopped = 1; p->pc--; return 0;
        case LOP_WAIT: {
            double sec = num(w, p, in->a[0]);
            if (sec > 0) { p->wait_until = w->tick + (uint32_t)(sec * 60); return 0; }
            break;
        }
        case LOP_READ: case LOP_WRITE: {
            int x, y, cap = 0;
            LogicValue cell = get(w, p, in->a[1]);
            Tile *t = building(w, cell, &x, &y);
            double *mem = t ? world_memory(w, x, y, 1, &cap) : 0;
            int at = (int)num(w, p, in->a[2]);
            if (!mem || at < 0 || at >= cap) { if (in->op == LOP_READ) put(p, in->a[0], null_value); break; }
            if (in->op == LOP_READ) put_num(p, in->a[0], mem[at]);
            else { double v = num(w, p, in->a[0]); mem[at] = isnan(v) || isinf(v) ? 0 : v; }
            break;
        }
        case LOP_PRINT: {
            char buf[64];
            logic_value_text(w, p, get(w, p, in->a[0]), buf, sizeof(buf));
            print_append(p, buf);
            break;
        }
        case LOP_PRINTFLUSH: {
            int x, y;
            Tile *t = building(w, get(w, p, in->a[0]), &x, &y);
            char *m = t && t->block == BLOCK_MESSAGE ? world_message(w, x, y, 1) : 0;
            if (m) snprintf(m, LOGIC_MESSAGE_LEN, "%s", p->print);
            p->print_len = 0;
            p->print[0] = 0;
            break;
        }
        case LOP_DRAW: {
            if (in->sub == LDRAW_COLOR) {
                draw_color[s] = rgb332((int)num(w, p, in->a[0]), (int)num(w, p, in->a[1]), (int)num(w, p, in->a[2]));
                break;
            }
            if (in->sub == LDRAW_COL) {
                int r, g, b;
                unpack_color(num(w, p, in->a[0]), &r, &g, &b);
                draw_color[s] = rgb332(r, g, b);
                break;
            }
            if (in->sub == LDRAW_STROKE) {
                double v = num(w, p, in->a[0]);
                draw_stroke[s] = (uint8_t)(v < 1 ? 1 : v > 64 ? 64 : v);
                break;
            }
            if (draw_count[s] >= LOGIC_DRAW || in->sub >= LDRAW_COUNT) break;
            DrawCmd *c = &draw_queue[s][draw_count[s]++];
            c->type = in->sub;
            c->color = draw_color[s];
            c->stroke = draw_stroke[s] ? draw_stroke[s] : 1;
            for (int k = 0; k < 6; k++) {
                double v = num(w, p, in->a[k]);
                c->a[k] = (int16_t)(v < -9999 ? -9999 : v > 9999 ? 9999 : lround(v));
            }
            break;
        }
        case LOP_DRAWFLUSH: {
            int x, y;
            Tile *t = building(w, get(w, p, in->a[0]), &x, &y);
            Display *d = t && block_is_display(t->block) ? display_of(w, x, y, 1) : 0;
            if (d) rasterize(d, draw_queue[s], draw_count[s]);
            draw_count[s] = 0;
            break;
        }
        case LOP_GETLINK: {
            int i = (int)num(w, p, in->a[1]);
            LogicValue v = null_value;
            if (i >= 0 && i < link_count[s]) v.obj = LOBJ_BUILDING | link_tile[s][i];
            put(p, in->a[0], v);
            break;
        }
        case LOP_CONTROL: {
            int x, y;
            Tile *t = building(w, get(w, p, in->a[0]), &x, &y);
            if (!t) break;
            double v = num(w, p, in->a[1]);
            if (in->sub == LCTRL_ENABLED) {
                if (t->block == BLOCK_SWITCH) t->aux = v != 0;
                else if (t->block == BLOCK_ILLUMINATOR) t->aux = v == 0;
            } else if (t->block == BLOCK_ILLUMINATOR) {
                int r, g, b;
                unpack_color(v, &r, &g, &b);
                t->slot_item[0] = (uint8_t)r;
                t->slot_item[1] = (uint8_t)g;
                t->slot_item[2] = (uint8_t)b;
                t->slot_item[3] = 1;
            }
            break;
        }
        case LOP_SENSOR: put(p, in->a[0], sense(w, get(w, p, in->a[1]), get(w, p, in->a[2]))); break;
        case LOP_PACKCOLOR: {
            uint32_t c = 0;
            for (int k = 0; k < 4; k++) {
                double v = num(w, p, in->a[k + 1]);
                v = v < 0 ? 0 : v > 1 ? 1 : v;
                c = c << 8 | (uint32_t)lround(v * 255);
            }
            put_num(p, in->a[0], (double)c);
            break;
        }
        default: break;
    }
    return 1;
}

void logic_proc_update(World *w, int x, int y, int ipt) {
    LogicProc *p = world_logic_proc(w, x, y, 0);
    if (!p) return;
    if (p->links_gen != world_blocks_gen() + 1) rebuild_links(w, p);
    if (!p->count || p->stopped || w->tick < p->wait_until) return;
    for (int k = 0; k < ipt; k++) {
        if (p->pc >= p->count) p->pc = 0;
        const LogicInstr *in = &p->code[p->pc++];
        if (!exec(w, p, in)) break;
    }
}

void logic_instr_text(const LogicProc *p, int i, char *out, int size) {
    const LogicInstr *in = &p->code[i];
    int len = snprintf(out, (size_t)size, "%s", in->op < LOP_COUNT ? logic_op_names[in->op] : "?");
    int nsub;
    const char *const *subs = logic_subs(in->op, &nsub);
    int n = logic_arg_count(in->op, in->sub);
    for (int a = -1; a < n && len < size; a++) {
        /* the keyword goes first, but after the line of a jump */
        if (a == -1 && in->op == LOP_JUMP) continue;
        if (a == -1 || (a == 1 && in->op == LOP_JUMP)) {
            if (subs && in->sub < nsub) len += snprintf(out + len, (size_t)(size - len), " %s", subs[in->sub]);
            if (a == -1) continue;
        }
        const char *nm = in->a[a] ? p->names[in->a[a] - 1] : "_";
        if (len < size) len += snprintf(out + len, (size_t)(size - len), " %s", nm);
    }
    if (in->op == LOP_JUMP && n == 1 && subs && in->sub < nsub && len < size)   /* jump 3 always */
        snprintf(out + len, (size_t)(size - len), " %s", subs[in->sub]);
}
