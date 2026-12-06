/*
 * Mindustry DSi - the information of a block (see infoview.h).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "infoview.h"
#include "techview.h"
#include "descriptions.h"

#include <stdio.h>
#include <string.h>

static InfoText *out_text;

static InfoLine *line(int indent, int color, int item, const char *label, const char *value);

/* a line too long for the screen: the label's words over more lines, the
 * value on its own after them, both a column further in */
static InfoLine *split(int indent, int color, int item, const char *label, const char *value) {
    int width = INFO_W - indent - (item ? 2 : 0), first = 1;
    InfoLine *l = NULL;
    while (*label) {
        int len = (int)strlen(label), fit = len;
        if (len > width) {
            for (fit = width; fit > 0 && label[fit] != ' '; fit--) {}
            if (!fit) fit = width;
        }
        char buf[INFO_W + 1];
        snprintf(buf, sizeof(buf), "%.*s", fit, label);
        l = line(indent, color, first ? item : 0, buf, NULL);
        label += fit;
        while (*label == ' ') label++;
        if (first) {
            indent += 1 + (item ? 2 : 0);
            width = INFO_W - indent;
            first = 0;
        }
    }
    if (value && *value) l = line(indent, TEXT_WHITE, 0, value, NULL);
    return l;
}

static InfoLine *line(int indent, int color, int item, const char *label, const char *value) {
    if (indent + (item ? 2 : 0) + (int)strlen(label) + (value ? (int)strlen(value) : 0) > INFO_W)
        return split(indent, color, item, label, value);
    if (out_text->count >= INFO_MAX_LINES) return NULL;
    InfoLine *l = &out_text->lines[out_text->count++];
    memset(l, 0, sizeof(*l));
    l->indent = (uint8_t)indent;
    l->color = (uint8_t)color;
    l->item = (uint8_t)item;
    snprintf(l->label, sizeof(l->label), "%s", label);
    snprintf(l->value, sizeof(l->value), "%s", value ? value : "");
    return l;
}

static void section(const char *name) { line(0, TEXT_ACCENT, 0, name, NULL); }

/* "Label: value" */
static void stat(const char *label, const char *value) {
    char buf[INFO_W + 1];
    snprintf(buf, sizeof(buf), "%s: ", label);
    line(1, TEXT_LIGHT, 0, buf, value);
}

/* value / div with up to 2 decimals, without trailing zeros
 * (Strings.autoFixed) */
static const char *num(int value, int div) {
    static char bufs[4][16];
    static int next;
    char *b = bufs[next++ & 3];
    int neg = (value < 0) != (div < 0);
    long v = value < 0 ? -(long)value : value, d = div < 0 ? -(long)div : div;
    long hundredths = (v * 100 + d / 2) / d;
    if (hundredths % 100 == 0) snprintf(b, 16, "%s%ld", neg ? "-" : "", hundredths / 100);
    else if (hundredths % 10 == 0) snprintf(b, 16, "%s%ld.%ld", neg ? "-" : "", hundredths / 100, (hundredths / 10) % 10);
    else snprintf(b, 16, "%s%ld.%02ld", neg ? "-" : "", hundredths / 100, hundredths % 100);
    return b;
}

static const char *fmt(const char *format, const char *a) {
    static char bufs[4][INFO_W + 1];
    static int next;
    char *b = bufs[next++ & 3];
    snprintf(b, INFO_W + 1, format, a);
    return b;
}

/* binary degrees -> degrees */
static int degrees(int b) { return (b * 360 + 128) / 256; }

/* the description, wrapped at whole words */
static void wrapped(const char *text, int indent) {
    int width = INFO_W - indent;
    while (*text) {
        while (*text == ' ') text++;
        if (!*text) break;
        int len = 0, fit = 0;
        while (text[len] && len < width) {
            if (text[len] == ' ') fit = len;
            len++;
        }
        if (!text[len] || text[len] == ' ') fit = len;
        else if (!fit) fit = width;
        char buf[INFO_W + 1];
        snprintf(buf, sizeof(buf), "%.*s", fit, text);
        line(indent, TEXT_LIGHT, 0, buf, NULL);
        text += fit;
    }
}

/* an item with its amount: icon, amount, name */
static void item_line(int indent, int item, int amount) {
    char buf[INFO_W + 1];
    if (amount > 0) snprintf(buf, sizeof(buf), "%d %s", amount, item_defs[item].label);
    else snprintf(buf, sizeof(buf), "%s", item_defs[item].label);
    line(indent, TEXT_WHITE, item, buf, NULL);
}

static void ammo_stats(const BulletType *b) {
    char buf[INFO_W + 1];
    if (b->damage > 0) line(3, TEXT_LIGHT, 0, fmt("%s dano", num(b->damage, 1)), NULL);
    if (b->splash_damage > 0) {
        snprintf(buf, sizeof(buf), "%s dano en area ~ ", num(b->splash_damage, 1));
        line(3, TEXT_LIGHT, 0, buf, fmt("%s bloques", num(b->splash_radius, SUB_PER_TILE)));
    }
    if (b->ammo_multiplier > 1) line(3, TEXT_LIGHT, 0, fmt("%sx multiplicador de municion", num(b->ammo_multiplier, 1)), NULL);
    if (b->reload_percent && b->reload_percent != 100)
        line(3, TEXT_LIGHT, 0, fmt("%sx velocidad de disparo", num(b->reload_percent, 100)), NULL);
    if (b->range_change) line(3, TEXT_LIGHT, 0, fmt("%s bloques de alcance", num(b->range_change, SUB_PER_TILE)), NULL);
    if (b->pierce) line(3, TEXT_LIGHT, 0, b->pierce_cap ? fmt("atraviesa %s unidades", num(b->pierce_cap, 1)) : "atraviesa unidades", NULL);
    if (b->homing) line(3, TEXT_LIGHT, 0, "busca el objetivo", NULL);
    if (b->frag && b->frag_count) {
        snprintf(buf, sizeof(buf), "%d fragmentos de %s dano", b->frag_count, num(bullet_types[b->frag].damage, 1));
        line(3, TEXT_LIGHT, 0, buf, NULL);
    }
    if (b->lightning) {
        snprintf(buf, sizeof(buf), "%d rayos de %d dano", b->lightning, b->lightning_damage);
        line(3, TEXT_LIGHT, 0, buf, NULL);
    }
    if (b->knockback) line(3, TEXT_LIGHT, 0, fmt("%s empuje", num(b->knockback, 100)), NULL);
    if (b->heal) line(3, TEXT_LIGHT, 0, fmt("repara %s%% de los bloques", num(b->heal, 10)), NULL);
}

static void turret_stats(const TurretDef *t) {
    stat("Alcance", fmt("%s bloques", num(t->range, SUB_PER_TILE)));
    if (t->min_range) stat("Alcance minimo", fmt("%s bloques", num(t->min_range, SUB_PER_TILE)));
    if (t->inaccuracy) stat("Imprecision", fmt("%s grados", num(degrees(t->inaccuracy), 1)));
    if (t->kind != TURRET_CONTINUOUS && t->kind != TURRET_TRACTOR && t->reload > 0) {
        int shots = t->shots ? t->shots : 1;
        stat("Cadencia de tiro", fmt("%s/seg", num(60 * shots, t->reload)));
    }
    stat("Apunta al aire", t->targets & HITS_AIR ? "Si" : "No");
    stat("Apunta a tierra", t->targets & HITS_GROUND ? "Si" : "No");
    if (t->power) stat("Uso de energia", fmt("%s/seg", num(t->power * 60, 100)));
    if (t->coolant) {
        char buf[INFO_W + 1];
        snprintf(buf, sizeof(buf), "%s/seg", num(t->coolant, LIQ_UNIT));
        stat("Refrigerante", buf);
    }
    switch (t->kind) {
        case TURRET_LIGHTNING: case TURRET_LASER: case TURRET_POINT: case TURRET_CONTINUOUS:
            stat("Dano", num(t->damage, 1));
            break;
        case TURRET_TRACTOR:
            stat("Dano", fmt("%s/seg", num(t->damage * 60, 100)));
            break;
        case TURRET_LIQUID:
            stat("Municion", "");
            for (int l = LIQUID_WATER; l < LIQUID_COUNT; l++) {
                const BulletType *b = &bullet_types[t->liquid_bullet + l - 1];
                line(2, TEXT_WHITE, 0, liquid_defs[l].label, NULL);
                ammo_stats(b);
            }
            break;
        default:
            stat("Municion", "");
            for (int a = 0; a < TURRET_AMMO_KINDS && t->ammo[a].item != ITEM_NONE; a++) {
                item_line(2, t->ammo[a].item, 0);
                if (t->kind == TURRET_SHRAPNEL) {
                    const ShrapnelType *s = &shrapnel_types[t->ammo[a].bullet];
                    line(3, TEXT_LIGHT, 0, fmt("%s dano", num(s->damage, 1)), NULL);
                    if (s->ammo_multiplier > 1)
                        line(3, TEXT_LIGHT, 0, fmt("%sx multiplicador de municion", num(s->ammo_multiplier, 1)), NULL);
                } else {
                    ammo_stats(&bullet_types[t->ammo[a].bullet]);
                }
            }
            break;
    }
}

void infoview_build(BlockId block, InfoText *out) {
    out_text = out;
    out->count = 0;
    const BlockDef *d = &block_defs[block];
    char buf[INFO_W + 1];

    const char *desc = block_descriptions[block];
    if (desc) {
        section("Objetivo");
        wrapped(desc, 1);
    }

    section("General");
    if (d->health) stat("Vida", num(d->health, 1));
    snprintf(buf, sizeof(buf), "%dx%d", d->size, d->size);
    stat("Tamano", buf);
    stat("Tiempo de construccion", fmt("%s s", num(block_build_time10(block), 600)));
    int any = 0;
    for (int i = ITEM_COPPER; i < ITEM_COUNT; i++) any |= d->cost[i];
    if (any) {
        stat("Coste de construccion", "");
        for (int i = ITEM_COPPER; i < ITEM_COUNT; i++)
            if (d->cost[i]) item_line(2, i, d->cost[i]);
    }

    /* items */
    int capacity = storage_capacity(block);
    if (!capacity && (block == BLOCK_CORE || block == BLOCK_CORE_FOUNDATION || block == BLOCK_CORE_NUCLEUS))
        capacity = core_capacity(block);
    const CrafterDef *c = crafter_def(block);
    const DrillDef *dr = drill_def(block);
    const SeparatorDef *sp = separator_def(block);
    if (!capacity && c) capacity = c->capacity;
    if (!capacity && dr) capacity = dr->capacity ? dr->capacity : DRILL_CAPACITY;
    if (!capacity && sp) capacity = sp->capacity;
    if (capacity) {
        section("Objetos");
        stat("Capacidad de objetos", fmt("%s objetos", num(capacity, 1)));
    }

    /* liquids */
    int lc = liquid_capacity(block);
    if (lc) {
        section("Liquidos");
        stat("Capacidad de liquidos", fmt("%s unidades", num(lc, 1)));
    }

    /* power */
    int use = block_power_use(block), prod = power_production(block), battery = battery_capacity(block);
    if (c && c->power) use = c->power;
    if (dr && dr->power) use = dr->power;
    if (sp && sp->power) use = sp->power;
    if (pump_power(block)) use = pump_power(block);
    const MendDef *m = mend_def(block);
    if (m && m->power) use = m->power;
    const LiquidGeneratorDef *lg = liquid_generator_def(block);
    if (lg) prod = lg->power;
    const NodeDef *n = node_def(block);
    if (use || prod || battery || n) {
        section("Energia");
        if (use) stat("Uso de energia", fmt("%s/seg", num(use * 60, 100)));
        if (prod) stat("Produccion", fmt("%s/seg", num(prod * 60, 100)));
        if (battery) stat("Capacidad", num(battery, 1));
        if (n) {
            stat("Alcance del laser", fmt("%s bloques", num(n->range, 1)));
            stat("Conexiones maximas", num(n->links, 1));
        }
    }

    /* what it does */
    const TurretDef *t = turret_def(block);
    int head = 0;
#define FUNCTION() do { if (!head) { section("Funcion"); head = 1; } } while (0)
    if (dr) {
        FUNCTION();
        stat("Velocidad base", fmt("%s/seg", num(60 * d->size * d->size, dr->drill_time)));
        stat("Extrae", "");
        for (int i = ITEM_COPPER; i < ITEM_COUNT; i++)
            if (item_defs[i].minable && item_defs[i].hardness <= dr->tier) item_line(2, i, 0);
    }
    if (c) {
        FUNCTION();
        stat("Tiempo de produccion", fmt("%s s", num(c->craft_time, 60)));
        stat("Entrada", "");
        for (int k = 0; k < CRAFTER_INPUTS; k++)
            if (c->in_item[k]) item_line(2, c->in_item[k], c->in_amount[k]);
        if (c->in_liquid) {
            snprintf(buf, sizeof(buf), "%s %s/seg", liquid_defs[c->in_liquid].label, num(c->in_rate, LIQ_UNIT));
            line(2, TEXT_WHITE, 0, buf, NULL);
        }
        stat("Salida", "");
        if (c->out_item) item_line(2, c->out_item, c->out_amount);
        if (c->out_liquid) {
            snprintf(buf, sizeof(buf), "%s %s/seg", liquid_defs[c->out_liquid].label, num(c->out_rate, LIQ_UNIT));
            line(2, TEXT_WHITE, 0, buf, NULL);
        }
    }
    if (sp) {
        FUNCTION();
        stat("Tiempo de produccion", fmt("%s s", num(sp->craft_time, 60)));
        stat("Salida", "");
        for (int k = 0; k < 4; k++)
            if (sp->item[k]) item_line(2, sp->item[k], 0);
    }
    if (pump_rate(block)) {
        FUNCTION();
        stat("Bombeo", fmt("%s/seg", num(pump_rate(block), LIQ_UNIT)));
    }
    if (m) {
        FUNCTION();
        stat("Reparacion", fmt("%s%%", num(m->heal_percent, 1)));
        stat("Alcance", fmt("%s bloques", num(m->range, SUB_PER_TILE)));
        stat("Cada", fmt("%s s", num(m->reload, 60)));
    }
    if (block_is_item_bridge(block) || block_is_liquid_bridge(block)) {
        FUNCTION();
        stat("Alcance", fmt("%s bloques", num(bridge_range(block), 1)));
    }
    if (t) {
        FUNCTION();
        turret_stats(t);
    }
#undef FUNCTION
}
