/*
 * The touch editor of processors and messages: see logicview.h.
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "logicview.h"
#include "techview.h"   /* TEXT_* */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the instruction list */
#define LIST_ROW0   1
#define NOTE_ROW    19
#define BUTTON_ROW  21
#define EXIT_ROW    23
/* the buttons under the list: label, first column */
static const struct { const char *label; int col; } list_buttons[] = {
    { "Editar", 0 }, { "Nueva", 7 }, { "Borrar", 13 }, { "Sube", 20 }, { "Baja", 25 },
};
enum { BTN_EDIT, BTN_NEW, BTN_DELETE, BTN_UP, BTN_DOWN, LIST_BUTTONS };

/* the instruction's fields */
#define FIELD_ROW0  2
#define PREVIEW_ROW 13
/* pickers: 2 columns of 16 */
#define PICK_ROW0   2
#define PICK_COLS   2
#define PICK_W      16
/* the keyboard's suggestions: 3 columns of 10 */
#define SUGG_COLS   3
#define SUGG_W      10
/* keyboard */
#define KB_TEXT_ROW 1
#define KB_SUGG_ROW 6
#define KB_SUGG     12
#define KB_ROW0     11
#define KB_SPECIAL_ROW 19
static const char *const kb_keys[2][4] = {
    { "1234567890", "qwertyuiop", "asdfghjkl\"", "zxcvbnm.-@" },
    { "!?#/&*()+=", "QWERTYUIOP", "ASDFGHJKL'", "ZXCVBNM,_:" },
};
static const struct { const char *label; int col; } kb_special[] = {
    { "Mayus", 1 }, { "Espacio", 7 }, { "Borrar", 15 }, { "Linea", 22 }, { "OK", 28 },
};
enum { SPECIAL_SHIFT, SPECIAL_SPACE, SPECIAL_BACK, SPECIAL_LINE, SPECIAL_OK, KB_SPECIALS };

static const char *const sense_tokens[] = {
    "@health", "@maxHealth", "@enabled", "@totalItems", "@x", "@y", "@size", "@memoryCapacity", "@color",
};
static const char *const common_tokens[] = { "@counter", "@time", "@this", "true", "false", "null" };

static LogicProc *proc(const LogicView *v, World *w) {
    return v->is_message ? 0 : world_logic_proc(w, v->x, v->y, 0);
}

int logicview_open(LogicView *v, World *w, int x, int y) {
    const Tile *t = world_tile(w, x, y);
    if (!t) return 0;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    memset(v, 0, sizeof(*v));
    v->x = ox;
    v->y = oy;
    if (t->block == BLOCK_MESSAGE) {
        char *m = world_message(w, ox, oy, 1);
        if (!m) return 0;
        v->is_message = 1;
        v->mode = LV_MESSAGE;
        snprintf(v->text, sizeof(v->text), "%s", m);
        v->len = (int)strlen(v->text);
        v->key_row = 1;
    } else if (block_is_processor(t->block)) {
        LogicProc *p = world_logic_proc(w, ox, oy, 1);
        if (!p) return 0;
        v->mode = LV_LIST;
        v->sel = 0;
    } else {
        return 0;
    }
    v->open = 1;
    return 1;
}

/* ---- jumps follow the instructions they point at ---- */

static int jump_target(const LogicProc *p, const LogicInstr *in) {
    if (in->op != LOP_JUMP || !in->a[0]) return -1;
    const char *s = p->names[in->a[0] - 1];
    char *end;
    long n = strtol(s, &end, 10);
    return end != s && !*end ? (int)n : -1;
}

static void set_jump(LogicProc *p, LogicInstr *in, int target) {
    char buf[12];
    snprintf(buf, sizeof(buf), "%d", target < 0 ? 0 : target);
    int n = logic_name(p, buf);
    if (n) in->a[0] = (uint8_t)n;
}

/* instructions from `at` on moved by `delta` (an insert or a delete) */
static void shift_jumps(LogicProc *p, int at, int delta) {
    for (int i = 0; i < p->count; i++) {
        int t = jump_target(p, &p->code[i]);
        if (t < 0) continue;
        if (delta < 0 && t == at) continue;          /* the deleted one: now the next */
        if (t >= at + (delta < 0)) set_jump(p, &p->code[i], t + delta);
    }
}

static void swap_jumps(LogicProc *p, int a, int b) {
    for (int i = 0; i < p->count; i++) {
        int t = jump_target(p, &p->code[i]);
        if (t == a) set_jump(p, &p->code[i], b);
        else if (t == b) set_jump(p, &p->code[i], a);
    }
}

/* ---- list ---- */

static void list_scroll(LogicView *v) {
    if (v->sel < v->scroll) v->scroll = v->sel;
    if (v->sel >= v->scroll + LV_LIST_ROWS) v->scroll = v->sel - LV_LIST_ROWS + 1;
}

static void start_pick(LogicView *v, int mode, int current) {
    v->mode = mode;
    v->pick = current;
}

static void list_action(LogicView *v, World *w, int button) {
    LogicProc *p = proc(v, w);
    if (!p) return;
    switch (button) {
        case BTN_EDIT:
            if (v->sel >= p->count) { list_action(v, w, BTN_NEW); return; }
            v->mode = LV_INSTR;
            v->field = 0;
            break;
        case BTN_NEW: {
            if (p->count >= LOGIC_CODE) { v->note = "Maximo 64 instrucciones"; return; }
            int at = v->sel < p->count ? v->sel + 1 : p->count;
            if (!p->count) at = 0;
            memmove(&p->code[at + 1], &p->code[at], sizeof(LogicInstr) * (size_t)(p->count - at));
            memset(&p->code[at], 0, sizeof(LogicInstr));
            p->count++;
            shift_jumps(p, at, 1);
            v->sel = at;
            v->changed = 1;
            v->field = 0;
            start_pick(v, LV_PICK_OP, LOP_SET);
            break;
        }
        case BTN_DELETE:
            if (v->sel >= p->count) return;
            shift_jumps(p, v->sel, -1);
            memmove(&p->code[v->sel], &p->code[v->sel + 1], sizeof(LogicInstr) * (size_t)(p->count - v->sel - 1));
            p->count--;
            v->changed = 1;
            break;
        case BTN_UP: case BTN_DOWN: {
            int other = v->sel + (button == BTN_UP ? -1 : 1);
            if (v->sel >= p->count || other < 0 || other >= p->count) return;
            LogicInstr tmp = p->code[v->sel];
            p->code[v->sel] = p->code[other];
            p->code[other] = tmp;
            swap_jumps(p, v->sel, other);
            v->sel = other;
            v->changed = 1;
            break;
        }
    }
    list_scroll(v);
}

static int close_view(LogicView *v, World *w) {
    LogicProc *p = proc(v, w);
    if (p && v->changed) logic_code_changed(w, p);
    v->open = 0;
    return 0;
}

static int list_input(LogicView *v, World *w, int keys, int col, int row) {
    LogicProc *p = proc(v, w);
    if (!p) return close_view(v, w);
    int last = p->count < LOGIC_CODE ? p->count : p->count - 1;   /* the "new" row */
    v->note = 0;
    if (keys & LV_KEY_UP && v->sel > 0) v->sel--;
    if (keys & LV_KEY_DOWN && v->sel < last) v->sel++;
    if (keys & LV_KEY_LEFT) v->sel = v->sel > LV_LIST_ROWS ? v->sel - LV_LIST_ROWS : 0;
    if (keys & LV_KEY_RIGHT) v->sel = v->sel + LV_LIST_ROWS < last ? v->sel + LV_LIST_ROWS : last;
    list_scroll(v);
    if (keys & LV_KEY_A) list_action(v, w, BTN_EDIT);
    else if (keys & LV_KEY_X) list_action(v, w, BTN_NEW);
    else if (keys & LV_KEY_Y) list_action(v, w, BTN_DELETE);
    else if (keys & LV_KEY_L) list_action(v, w, BTN_UP);
    else if (keys & LV_KEY_R) list_action(v, w, BTN_DOWN);
    else if (keys & (LV_KEY_B | LV_KEY_START)) return close_view(v, w);
    if (keys & LV_KEY_TOUCH) {
        if (row >= LIST_ROW0 && row < LIST_ROW0 + LV_LIST_ROWS) {
            int i = v->scroll + row - LIST_ROW0;
            if (i <= last) {
                if (i == v->sel || i == p->count) { v->sel = i; list_action(v, w, BTN_EDIT); }
                else v->sel = i;
            }
        } else if (row == BUTTON_ROW) {
            for (int b = 0; b < LIST_BUTTONS; b++)
                if (col >= list_buttons[b].col && col < list_buttons[b].col + (int)strlen(list_buttons[b].label))
                    list_action(v, w, b);
        } else if (row == EXIT_ROW && col < 5) {
            return close_view(v, w);
        }
    }
    return 1;
}

/* ---- one instruction ---- */

static int field_count(const LogicInstr *in) {
    return 2 + logic_arg_count(in->op, in->sub);
}

static int has_sub(const LogicInstr *in) {
    int n;
    return logic_subs(in->op, &n) != 0;
}

static void start_keyboard(LogicView *v, const LogicProc *p, const LogicInstr *in) {
    int arg = v->field - 2;
    v->mode = LV_KEYBOARD;
    v->text[0] = 0;
    if (in->a[arg]) snprintf(v->text, LOGIC_NAME_LEN, "%s", p->names[in->a[arg] - 1]);
    v->len = (int)strlen(v->text);
    v->key_row = 1;
    v->key_col = 0;
    v->shift = 0;
}

static void field_action(LogicView *v, World *w) {
    LogicProc *p = proc(v, w);
    LogicInstr *in = &p->code[v->sel];
    if (v->field == 0) start_pick(v, LV_PICK_OP, in->op);
    else if (v->field == 1) start_pick(v, LV_PICK_SUB, in->sub);
    else start_keyboard(v, p, in);
}

static int instr_input(LogicView *v, World *w, int keys, int col, int row) {
    LogicProc *p = proc(v, w);
    if (!p || v->sel >= p->count) { v->mode = LV_LIST; return 1; }
    LogicInstr *in = &p->code[v->sel];
    int n = field_count(in);
    v->note = 0;
    int dir = keys & LV_KEY_UP ? -1 : keys & LV_KEY_DOWN ? 1 : 0;
    for (int f = v->field + dir; dir && f >= 0 && f < n; f += dir)
        if (f != 1 || has_sub(in)) { v->field = f; break; }
    if (keys & LV_KEY_A) field_action(v, w);
    if (keys & LV_KEY_X && v->field >= 2 && in->a[v->field - 2]) {   /* clear the argument */
        in->a[v->field - 2] = 0;
        v->changed = 1;
    }
    if (keys & (LV_KEY_B | LV_KEY_START)) v->mode = LV_LIST;
    if (keys & LV_KEY_TOUCH) {
        int f = row - FIELD_ROW0;
        if (f >= 0 && f < n && (f != 1 || has_sub(in))) {
            if (f == v->field) field_action(v, w);
            else v->field = f;
        } else if (row == EXIT_ROW && col < 5) {
            v->mode = LV_LIST;
        }
    }
    return 1;
}

/* ---- pickers ---- */

static const char *const *pick_names(const LogicView *v, World *w, int *count) {
    if (v->mode == LV_PICK_OP) { *count = LOP_COUNT; return logic_op_names; }
    LogicProc *p = proc(v, w);
    return logic_subs(p->code[v->sel].op, count);
}

static void pick_choose(LogicView *v, World *w) {
    LogicProc *p = proc(v, w);
    LogicInstr *in = &p->code[v->sel];
    int count;
    pick_names(v, w, &count);
    if (v->pick < 0 || v->pick >= count) return;
    if (v->mode == LV_PICK_OP) {
        if (in->op != v->pick) {
            in->op = (uint8_t)v->pick;
            in->sub = in->op == LOP_JUMP ? LCOND_ALWAYS : 0;
            memset(in->a, 0, sizeof(in->a));
            v->changed = 1;
        }
        v->field = has_sub(in) ? 1 : 2;
        if (v->field >= field_count(in)) v->field = 0;
    } else {
        if (in->sub != v->pick) {
            int before = logic_arg_count(in->op, in->sub);
            in->sub = (uint8_t)v->pick;
            for (int a = logic_arg_count(in->op, in->sub); a < before && a < 6; a++) in->a[a] = 0;
            v->changed = 1;
        }
        v->field = field_count(in) > 2 ? 2 : 1;
    }
    v->mode = LV_INSTR;
}

static int pick_input(LogicView *v, World *w, int keys, int col, int row) {
    int count;
    pick_names(v, w, &count);
    if (keys & LV_KEY_LEFT && v->pick > 0) v->pick--;
    if (keys & LV_KEY_RIGHT && v->pick < count - 1) v->pick++;
    if (keys & LV_KEY_UP && v->pick >= PICK_COLS) v->pick -= PICK_COLS;
    if (keys & LV_KEY_DOWN && v->pick + PICK_COLS < count) v->pick += PICK_COLS;
    if (keys & LV_KEY_A) { pick_choose(v, w); return 1; }
    if (keys & LV_KEY_B) { v->mode = LV_INSTR; return 1; }
    if (keys & LV_KEY_TOUCH) {
        int r = row - PICK_ROW0, c = col / PICK_W;
        if (r >= 0 && c < PICK_COLS && r * PICK_COLS + c < count) {
            v->pick = r * PICK_COLS + c;
            pick_choose(v, w);
        } else if (row == EXIT_ROW && col < 8) {
            v->mode = LV_INSTR;
        }
    }
    return 1;
}

/* ---- keyboard ---- */

static int text_max(const LogicView *v) {
    return v->is_message ? LV_TEXT_MAX : LOGIC_NAME_LEN - 1;
}

/* the suggestions under the text: the processor's names, then common
 * tokens (the sensor's properties for its property) */
static int suggestions(const LogicView *v, World *w, const char *out[KB_SUGG]) {
    int n = 0;
    if (v->is_message) return 0;
    LogicProc *p = proc(v, w);
    const LogicInstr *in = &p->code[v->sel];
    if (in->op == LOP_SENSOR && v->field - 2 == 2) {
        for (unsigned k = 0; k < sizeof(sense_tokens) / sizeof(sense_tokens[0]) && n < KB_SUGG; k++)
            out[n++] = sense_tokens[k];
        return n;
    }
    for (int i = 0; i < LOGIC_NAMES && n < KB_SUGG - 3; i++) {
        const char *nm = p->names[i];
        if (!nm[0] || (nm[0] >= '0' && nm[0] <= '9') || (nm[0] == '-' && nm[1]) || nm[0] == '.') continue;   /* numbers */
        int dup = 0;
        for (int k = 0; k < n; k++) dup |= !strcmp(out[k], p->names[i]);
        if (!dup) out[n++] = p->names[i];
    }
    for (unsigned k = 0; k < sizeof(common_tokens) / sizeof(common_tokens[0]) && n < KB_SUGG; k++) {
        int dup = 0;
        for (int j = 0; j < n; j++) dup |= !strcmp(out[j], common_tokens[k]);
        if (!dup) out[n++] = common_tokens[k];
    }
    return n;
}

static void type_char(LogicView *v, char c) {
    if (v->len >= text_max(v)) return;
    if (!v->is_message && (c == ' ' || c == '\n') && v->text[0] != '"') return;   /* tokens have no spaces */
    v->text[v->len++] = c;
    v->text[v->len] = 0;
}

static int keyboard_done(LogicView *v, World *w) {
    if (v->is_message) {
        char *m = world_message(w, v->x, v->y, 1);
        if (m) snprintf(m, LOGIC_MESSAGE_LEN, "%s", v->text);
        v->open = 0;
        return 0;
    }
    LogicProc *p = proc(v, w);
    LogicInstr *in = &p->code[v->sel];
    int arg = v->field - 2, n = 0;
    if (v->len) {
        n = logic_name(p, v->text);
        if (!n) { v->note = "Sin sitio para mas nombres"; return 1; }
    }
    in->a[arg] = (uint8_t)n;
    v->changed = 1;
    v->mode = LV_INSTR;
    return 1;
}

static int keyboard_cancel(LogicView *v) {
    if (v->is_message) { v->open = 0; return 0; }
    v->mode = LV_INSTR;
    return 1;
}

static int press_special(LogicView *v, World *w, int s) {
    switch (s) {
        case SPECIAL_SHIFT: v->shift ^= 1; break;
        case SPECIAL_SPACE: type_char(v, ' '); break;
        case SPECIAL_BACK: if (v->len) v->text[--v->len] = 0; break;
        case SPECIAL_LINE: if (v->is_message) type_char(v, '\n'); break;
        case SPECIAL_OK: return keyboard_done(v, w);
    }
    return 1;
}

static int keyboard_input(LogicView *v, World *w, int keys, int col, int row) {
    v->note = 0;
    int specials = KB_SPECIALS;
    if (keys & LV_KEY_UP && v->key_row > 0) v->key_row--;
    if (keys & LV_KEY_DOWN && v->key_row < 4) v->key_row++;
    int width = v->key_row == 4 ? specials : 10;
    if (keys & LV_KEY_LEFT) v->key_col = (v->key_col + width - 1) % width;
    if (keys & LV_KEY_RIGHT) v->key_col = (v->key_col + 1) % width;
    if (v->key_col >= width) v->key_col = width - 1;
    if (keys & LV_KEY_Y && v->len) v->text[--v->len] = 0;
    if (keys & LV_KEY_X) v->shift ^= 1;
    if (keys & LV_KEY_START) return keyboard_done(v, w);
    if (keys & LV_KEY_B) return keyboard_cancel(v);
    if (keys & LV_KEY_A) {
        if (v->key_row < 4) type_char(v, kb_keys[v->shift][v->key_row][v->key_col]);
        else return press_special(v, w, v->key_col);
    }
    if (keys & LV_KEY_TOUCH) {
        int r = row - KB_ROW0;
        if (r >= 0 && r < 8 && !(r & 1) && col >= 1 && col < 31) {
            v->key_row = r / 2;
            v->key_col = (col - 1) / 3;
            type_char(v, kb_keys[v->shift][v->key_row][v->key_col]);
        } else if (row == KB_SPECIAL_ROW) {
            for (int s = 0; s < specials; s++)
                if (col >= kb_special[s].col - 1 && col <= kb_special[s].col + (int)strlen(kb_special[s].label)) {
                    v->key_row = 4;
                    v->key_col = s;
                    return press_special(v, w, s);
                }
        } else if (row >= KB_SUGG_ROW && row < KB_SUGG_ROW + KB_SUGG / SUGG_COLS && col >= 1) {
            const char *sugg[KB_SUGG];
            int n = suggestions(v, w, sugg), i = (row - KB_SUGG_ROW) * SUGG_COLS + (col - 1) / SUGG_W;
            if ((col - 1) / SUGG_W < SUGG_COLS && i < n) {
                snprintf(v->text, LOGIC_NAME_LEN, "%s", sugg[i]);
                v->len = (int)strlen(v->text);
            }
        } else if (row == EXIT_ROW && col < 8) {
            return keyboard_cancel(v);
        }
    }
    return 1;
}

int logicview_input(LogicView *v, World *w, int keys, int col, int row) {
    if (!v->open) return 0;
    switch (v->mode) {
        case LV_LIST: return list_input(v, w, keys, col, row);
        case LV_INSTR: return instr_input(v, w, keys, col, row);
        case LV_PICK_OP: case LV_PICK_SUB: return pick_input(v, w, keys, col, row);
        default: return keyboard_input(v, w, keys, col, row);
    }
}

/* ---- drawing ---- */

typedef struct { char (*text)[32]; uint8_t (*color)[32]; } Screen;

static void put(Screen s, int row, int col, int color, const char *str) {
    for (; *str && col < 32; str++, col++)
        if (row >= 0 && row < 24 && col >= 0) {
            s.text[row][col] = *str == '\n' ? ' ' : *str;
            s.color[row][col] = (uint8_t)color;
        }
}

static const char *block_title(World *w, const LogicView *v) {
    const Tile *t = world_tile(w, v->x, v->y);
    return t ? block_defs[t->block].label : "";
}

static void draw_list(const LogicView *v, World *w, Screen s) {
    LogicProc *p = proc(v, w);
    char buf[48];
    if (!p) return;
    snprintf(buf, sizeof(buf), "%s  %d/%d", block_title(w, v), p->count, LOGIC_CODE);
    put(s, 0, 0, TEXT_ACCENT, buf);
    for (int r = 0; r < LV_LIST_ROWS; r++) {
        int i = v->scroll + r;
        if (i > p->count || i >= LOGIC_CODE) break;
        int chosen = i == v->sel;
        snprintf(buf, sizeof(buf), "%c%2d", chosen ? '>' : ' ', i);
        put(s, LIST_ROW0 + r, 0, chosen ? TEXT_ACCENT : TEXT_GRAY, buf);
        if (i == p->count) {
            put(s, LIST_ROW0 + r, 4, chosen ? TEXT_ACCENT : TEXT_GRAY, "(nueva instruccion)");
            continue;
        }
        logic_instr_text(p, i, buf, 29);
        put(s, LIST_ROW0 + r, 4, chosen ? TEXT_ACCENT : TEXT_WHITE, buf);
    }
    if (v->note) put(s, NOTE_ROW, 0, TEXT_RED, v->note);
    else put(s, NOTE_ROW, 0, TEXT_GRAY, "A editar X nueva Y borrar L/R");
    for (int b = 0; b < LIST_BUTTONS; b++) put(s, BUTTON_ROW, list_buttons[b].col, TEXT_LIGHT, list_buttons[b].label);
    put(s, EXIT_ROW, 0, TEXT_LIGHT, "Salir");
}

static void draw_instr(const LogicView *v, World *w, Screen s) {
    LogicProc *p = proc(v, w);
    char buf[64];
    if (!p || v->sel >= p->count) return;
    const LogicInstr *in = &p->code[v->sel];
    snprintf(buf, sizeof(buf), "Instruccion %d", v->sel);
    put(s, 0, 0, TEXT_ACCENT, buf);
    int nsub, n = field_count(in);
    const char *const *subs = logic_subs(in->op, &nsub);
    for (int f = 0; f < n; f++) {
        int chosen = f == v->field, row = FIELD_ROW0 + f;
        if (f == 1 && !subs) continue;
        if (f == 0) snprintf(buf, sizeof(buf), "%cinstruccion: %s", chosen ? '>' : ' ', logic_op_names[in->op]);
        else if (f == 1) snprintf(buf, sizeof(buf), "%ctipo: %s", chosen ? '>' : ' ', in->sub < nsub ? subs[in->sub] : "?");
        else {
            int a = f - 2;
            snprintf(buf, sizeof(buf), "%c%s: %s", chosen ? '>' : ' ', logic_arg_label(in->op, in->sub, a),
                     in->a[a] ? p->names[in->a[a] - 1] : "_");
        }
        put(s, row, 0, chosen ? TEXT_ACCENT : TEXT_WHITE, buf);
    }
    logic_instr_text(p, v->sel, buf, sizeof(buf));
    put(s, PREVIEW_ROW, 0, TEXT_GRAY, buf);
    if ((int)strlen(buf) > 32) put(s, PREVIEW_ROW + 1, 0, TEXT_GRAY, buf + 32);
    put(s, NOTE_ROW, 0, TEXT_GRAY, "A cambiar X vaciar B volver");
    put(s, EXIT_ROW, 0, TEXT_LIGHT, "Listo");
}

static void draw_pick(const LogicView *v, World *w, Screen s) {
    int count;
    const char *const *names = pick_names(v, w, &count);
    put(s, 0, 0, TEXT_ACCENT, v->mode == LV_PICK_OP ? "Elige la instruccion" : "Elige el tipo");
    for (int i = 0; i < count; i++) {
        int chosen = i == v->pick;
        char buf[16];
        snprintf(buf, sizeof(buf), "%c%.14s", chosen ? '>' : ' ', names[i]);
        put(s, PICK_ROW0 + i / PICK_COLS, (i % PICK_COLS) * PICK_W, chosen ? TEXT_ACCENT : TEXT_WHITE, buf);
    }
    put(s, EXIT_ROW, 0, TEXT_LIGHT, "Cancelar");
}

static void draw_keyboard(const LogicView *v, World *w, Screen s) {
    char buf[40];
    if (v->is_message) {
        put(s, 0, 0, TEXT_ACCENT, "Mensaje");
    } else {
        LogicProc *p = proc(v, w);
        const LogicInstr *in = &p->code[v->sel];
        snprintf(buf, sizeof(buf), "%s %s:", logic_op_names[in->op], logic_arg_label(in->op, in->sub, v->field - 2));
        put(s, 0, 0, TEXT_ACCENT, buf);
    }
    /* the text, wrapped at 30 columns (and at line breaks), with a cursor */
    int row = KB_TEXT_ROW, col = 1;
    for (int i = 0; i <= v->len && row < KB_TEXT_ROW + 5; i++) {
        char c = i == v->len ? '_' : v->text[i];
        if (c == '\n') { row++; col = 1; continue; }
        if (col >= 31) { row++; col = 1; }
        char one[2] = { c, 0 };
        put(s, row, col++, i == v->len ? TEXT_ACCENT : TEXT_WHITE, one);
    }
    const char *sugg[KB_SUGG];
    int n = suggestions(v, w, sugg);
    for (int i = 0; i < n; i++) {
        snprintf(buf, sizeof(buf), "%.9s", sugg[i]);
        put(s, KB_SUGG_ROW + i / SUGG_COLS, 1 + (i % SUGG_COLS) * SUGG_W, TEXT_LIGHT, buf);
    }
    for (int r = 0; r < 4; r++)
        for (int k = 0; k < 10; k++) {
            int chosen = v->key_row == r && v->key_col == k;
            char key[4] = { chosen ? '[' : ' ', kb_keys[v->shift][r][k], chosen ? ']' : ' ', 0 };
            put(s, KB_ROW0 + r * 2, 1 + k * 3, chosen ? TEXT_ACCENT : TEXT_WHITE, key);
        }
    for (int k = 0; k < KB_SPECIALS; k++) {
        if (k == SPECIAL_LINE && !v->is_message) continue;
        int chosen = v->key_row == 4 && v->key_col == k;
        put(s, KB_SPECIAL_ROW, kb_special[k].col, chosen ? TEXT_ACCENT : k == SPECIAL_SHIFT && v->shift ? TEXT_WHITE : TEXT_LIGHT,
            kb_special[k].label);
    }
    if (v->note) put(s, NOTE_ROW + 2, 0, TEXT_RED, v->note);
    else put(s, NOTE_ROW + 2, 0, TEXT_GRAY, "START listo Y borra X mayus");
    put(s, EXIT_ROW, 0, TEXT_LIGHT, "Cancelar");
}

void logicview_draw(const LogicView *v, World *w, char text[24][32], uint8_t color[24][32]) {
    Screen s = { text, color };
    memset(text, ' ', 24 * 32);
    memset(color, TEXT_WHITE, 24 * 32);
    if (!v->open) return;
    switch (v->mode) {
        case LV_LIST: draw_list(v, w, s); break;
        case LV_INSTR: draw_instr(v, w, s); break;
        case LV_PICK_OP: case LV_PICK_SUB: draw_pick(v, w, s); break;
        default: draw_keyboard(v, w, s); break;
    }
}
