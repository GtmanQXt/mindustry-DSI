/*
 * The touch editor of processors and messages (LogicDialog and
 * MessageBlock's text field in the original), on the bottom screen's text
 * console: a list of the instructions, a picker for the instruction and
 * its keyword, and an on-screen keyboard for the arguments (mlog tokens:
 * names, numbers, "strings", @properties).
 *
 * Platform independent (the preview and the tests drive it too): main.c
 * passes the buttons as LV_KEY_* and the touched text cell, and prints the
 * 32x24 text it gives back.
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_LOGICVIEW_H
#define MDSI_LOGICVIEW_H

#include <stdint.h>
#include "world.h"

enum {
    LV_KEY_A = 1 << 0, LV_KEY_B = 1 << 1, LV_KEY_X = 1 << 2, LV_KEY_Y = 1 << 3,
    LV_KEY_UP = 1 << 4, LV_KEY_DOWN = 1 << 5, LV_KEY_LEFT = 1 << 6, LV_KEY_RIGHT = 1 << 7,
    LV_KEY_L = 1 << 8, LV_KEY_R = 1 << 9, LV_KEY_START = 1 << 10, LV_KEY_TOUCH = 1 << 11,
};

enum { LV_LIST = 0, LV_INSTR, LV_PICK_OP, LV_PICK_SUB, LV_KEYBOARD, LV_MESSAGE };

#define LV_LIST_ROWS 17
#define LV_TEXT_MAX  (LOGIC_MESSAGE_LEN - 1)

typedef struct {
    int open, mode;
    int x, y;                 /* the block's origin */
    int is_message;
    int sel, scroll;          /* the chosen instruction, the first one shown */
    int field;                /* LV_INSTR: 0 = instruction, 1 = keyword, 2.. = arguments */
    int pick;                 /* pickers: the chosen entry */
    int key_row, key_col;     /* keyboard: the key under the cursor */
    int shift;
    char text[LOGIC_MESSAGE_LEN];   /* the text being typed */
    int len;
    int changed;              /* the code changed: logic_code_changed on closing */
    const char *note;         /* a line of help or an error */
} LogicView;

/* open the editor of the processor or message at (x, y); 0 if it is
 * neither (or no slot is free) */
int logicview_open(LogicView *v, World *w, int x, int y);
/* one frame of input: `keys` are LV_KEY_* pressed this frame (LV_KEY_TOUCH
 * with the touched text cell); returns 0 once the editor closed */
int logicview_input(LogicView *v, World *w, int keys, int col, int row);
/* the screen: 24 rows of 32 characters and their TEXT_* colours */
void logicview_draw(const LogicView *v, World *w, char text[24][32], uint8_t color[24][32]);

#endif
