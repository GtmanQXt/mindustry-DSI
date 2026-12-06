/*
 * Mindustry DSi - world logic (LogicBlock, MemoryBlock, MessageBlock...):
 * the data the processors, memory cells and messages keep in the World.
 * The functions are in world.h (they take a World).
 * Original project: https://github.com/Anuken/Mindustry (GPLv3).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_LOGIC_H
#define MDSI_LOGIC_H

#include <stdint.h>

#define LOGIC_PROCS 24        /* processors on a map */
#define LOGIC_CODE 64         /* instructions of a processor */
#define LOGIC_NAMES 48        /* names (variables, numbers, links...) of a processor */
#define LOGIC_NAME_LEN 20     /* with the final zero (strings too) */
#define LOGIC_PRINT 120       /* text of print before printflush */
#define LOGIC_MEM_SLOTS 32    /* memory: a cell takes a slot, a bank 8 */
#define LOGIC_MEM_SLOT 64
#define LOGIC_MESSAGES 16
#define LOGIC_MESSAGE_LEN 120
#define LOGIC_LINKS 32
#define LOGIC_DRAW 128        /* draw commands before drawflush (LogicDisplay.maxDrawBuffer is 256) */

/* the instructions this port has (LStatements.java) */
typedef enum {
    LOP_NOOP = 0, LOP_SET, LOP_OP, LOP_JUMP, LOP_END, LOP_STOP, LOP_WAIT,
    LOP_READ, LOP_WRITE, LOP_PRINT, LOP_PRINTFLUSH, LOP_DRAW, LOP_DRAWFLUSH,
    LOP_GETLINK, LOP_CONTROL, LOP_SENSOR, LOP_PACKCOLOR,
    LOP_COUNT
} LogicOp;

/* LogicOp.java (the ones with names after "op") */
typedef enum {
    LMATH_ADD = 0, LMATH_SUB, LMATH_MUL, LMATH_DIV, LMATH_IDIV, LMATH_MOD, LMATH_POW,
    LMATH_EQUAL, LMATH_NOT_EQUAL, LMATH_LAND, LMATH_LESS, LMATH_LESS_EQ, LMATH_GREATER,
    LMATH_GREATER_EQ, LMATH_STRICT_EQUAL, LMATH_SHL, LMATH_SHR, LMATH_OR, LMATH_AND,
    LMATH_XOR, LMATH_NOT, LMATH_MAX, LMATH_MIN, LMATH_ANGLE, LMATH_LEN, LMATH_ABS,
    LMATH_LOG, LMATH_LOG10, LMATH_FLOOR, LMATH_CEIL, LMATH_SQRT, LMATH_RAND, LMATH_SIN,
    LMATH_COS, LMATH_TAN, LMATH_ASIN, LMATH_ACOS, LMATH_ATAN,
    LMATH_COUNT
} LogicMath;
/* ConditionOp.java */
typedef enum {
    LCOND_EQUAL = 0, LCOND_NOT_EQUAL, LCOND_LESS, LCOND_LESS_EQ, LCOND_GREATER,
    LCOND_GREATER_EQ, LCOND_STRICT_EQUAL, LCOND_ALWAYS,
    LCOND_COUNT
} LogicCond;
/* GraphicsType */
typedef enum {
    LDRAW_CLEAR = 0, LDRAW_COLOR, LDRAW_COL, LDRAW_STROKE, LDRAW_LINE, LDRAW_RECT,
    LDRAW_LINE_RECT, LDRAW_POLY, LDRAW_LINE_POLY, LDRAW_TRIANGLE,
    LDRAW_COUNT
} LogicDraw;
/* LAccess for control */
typedef enum { LCTRL_ENABLED = 0, LCTRL_CONFIG, LCTRL_COLOR, LCTRL_COUNT } LogicControl;

/* an instruction: its kind, the keyword after it (op, condition, draw or
 * control kind) and up to 6 arguments: names (index + 1, 0 = none) */
typedef struct { uint8_t op, sub, a[6]; } LogicInstr;

/* a value: a number (obj 0), null (LOBJ_NULL) or an object */
typedef struct { double num; int32_t obj, pad; } LogicValue;
#define LOBJ_NULL     (-1)
#define LOBJ_BUILDING (1 << 24)   /* | tile index of the origin */
#define LOBJ_ITEM     (2 << 24)   /* | ItemId */
#define LOBJ_BLOCK    (3 << 24)   /* | BlockId */
#define LOBJ_STRING   (4 << 24)   /* | name index (the text of a "string" name) */
#define LOBJ_SENSE    (5 << 24)   /* | LSENSE_* */
#define LOBJ_KIND(o)  ((o) & 0x7f000000)
#define LOBJ_DATA(o)  ((o) & 0xffffff)
enum { LSENSE_HEALTH = 0, LSENSE_MAX_HEALTH, LSENSE_ENABLED, LSENSE_TOTAL_ITEMS, LSENSE_X, LSENSE_Y,
       LSENSE_SIZE, LSENSE_MEMORY, LSENSE_COLOR, LSENSE_COUNT };

/* what a name is (found when the code changes) */
enum { LNAME_FREE = 0, LNAME_VAR, LNAME_CONST, LNAME_COUNTER, LNAME_LINK, LNAME_DYNAMIC };
enum { LDYN_TIME = 0, LDYN_TICK, LDYN_IPT, LDYN_LINKS, LDYN_THIS_X, LDYN_THIS_Y };

typedef struct {
    uint8_t used, count;  /* instructions */
    uint8_t print_len, stopped;
    int16_t x, y;         /* the processor's origin tile */
    uint16_t pc, acc;     /* next instruction; instructions owed (x100) */
    uint32_t wait_until;  /* tick */
    uint32_t links_gen;   /* world_blocks_gen() of its link list */
    LogicInstr code[LOGIC_CODE];
    char names[LOGIC_NAMES][LOGIC_NAME_LEN];
    uint8_t name_kind[LOGIC_NAMES], name_aux[LOGIC_NAMES];
    LogicValue vals[LOGIC_NAMES];
    char print[LOGIC_PRINT];
} LogicProc;

typedef struct { uint8_t used, pad; int16_t x, y; } LogicOwner;

typedef struct {
    LogicProc procs[LOGIC_PROCS];
    LogicOwner mem_owner[LOGIC_MEM_SLOTS];
    double mem[LOGIC_MEM_SLOTS][LOGIC_MEM_SLOT];
    LogicOwner msg_owner[LOGIC_MESSAGES];
    char messages[LOGIC_MESSAGES][LOGIC_MESSAGE_LEN];
} LogicState;

/* names of the editor */
extern const char *const logic_op_names[LOP_COUNT];
extern const char *const logic_math_names[LMATH_COUNT];
extern const char *const logic_cond_names[LCOND_COUNT];
extern const char *const logic_draw_names[LDRAW_COUNT];
extern const char *const logic_control_names[LCTRL_COUNT];
/* the keywords of an instruction kind (op, cond, draw, control) and how
 * many; NULL if it has none */
const char *const *logic_subs(int op, int *count);
/* how many arguments an instruction takes (with its keyword), and the
 * label of each (for the editor) */
int logic_arg_count(int op, int sub);
const char *logic_arg_label(int op, int sub, int arg);

#endif
