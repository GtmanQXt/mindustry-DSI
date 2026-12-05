/*
 * Mindustry DSi - tech tree layout (see techtree.h): a port of the
 * original's BranchTreeLayout (from abego TreeLayout) for this small tree.
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "techtree.h"

#include <string.h>

#define N TECH_NODE_COUNT
#define MAX_CHILDREN N

typedef struct {
    int parent;
    int children[MAX_CHILDREN], nchildren;
    float prelim, mode, shift, change, x;
    int thread, ancestor, number;
    int level;
} LNode;

static LNode nodes[N];

/* every node has the same size, so the distance between neighbours is fixed */
static const float distance = TECH_NODE_CELLS + TECH_GAP_CELLS;

static int is_leaf(int v) { return nodes[v].nchildren == 0; }
static int next_left(int v) { return is_leaf(v) ? nodes[v].thread : nodes[v].children[0]; }
static int next_right(int v) {
    return is_leaf(v) ? nodes[v].thread : nodes[v].children[nodes[v].nchildren - 1];
}

static int number_of(int v) {
    if (nodes[v].number < 0) {
        LNode *p = &nodes[nodes[v].parent];
        for (int i = 0; i < p->nchildren; i++) nodes[p->children[i]].number = i + 1;
    }
    return nodes[v].number;
}

static int ancestor_of(int v_i_minus, int parent_of_v, int default_ancestor) {
    int a = nodes[v_i_minus].ancestor >= 0 ? nodes[v_i_minus].ancestor : v_i_minus;
    return nodes[a].parent == parent_of_v ? a : default_ancestor;
}

static void move_subtree(int w_minus, int w_plus, float shift) {
    int subtrees = number_of(w_plus) - number_of(w_minus);
    nodes[w_plus].change -= shift / (float)subtrees;
    nodes[w_plus].shift += shift;
    nodes[w_minus].change += shift / (float)subtrees;
    nodes[w_plus].prelim += shift;
    nodes[w_plus].mode += shift;
}

static int apportion(int v, int default_ancestor, int left_sibling, int parent_of_v) {
    if (left_sibling < 0) return default_ancestor;
    int vop = v, vip = v, vim = left_sibling, vom = nodes[parent_of_v].children[0];
    float sip = nodes[vip].mode, sop = nodes[vop].mode, sim = nodes[vim].mode, som = nodes[vom].mode;
    int nr = next_right(vim), nl = next_left(vip);
    while (nr >= 0 && nl >= 0) {
        vim = nr;
        vip = nl;
        vom = next_left(vom);
        vop = next_right(vop);
        nodes[vop].ancestor = v;
        float shift = (nodes[vim].prelim + sim) - (nodes[vip].prelim + sip) + distance;
        if (shift > 0) {
            move_subtree(ancestor_of(vim, parent_of_v, default_ancestor), v, shift);
            sip += shift;
            sop += shift;
        }
        sim += nodes[vim].mode;
        sip += nodes[vip].mode;
        som += nodes[vom].mode;
        sop += nodes[vop].mode;
        nr = next_right(vim);
        nl = next_left(vip);
    }
    if (nr >= 0 && next_right(vop) < 0) {
        nodes[vop].thread = nr;
        nodes[vop].mode += sim - sop;
    }
    if (nl >= 0 && next_left(vom) < 0) {
        nodes[vom].thread = nl;
        nodes[vom].mode += sip - som;
        default_ancestor = v;
    }
    return default_ancestor;
}

static void execute_shifts(int v) {
    float shift = 0, change = 0;
    for (int i = nodes[v].nchildren - 1; i >= 0; i--) {
        LNode *w = &nodes[nodes[v].children[i]];
        change += w->change;
        w->prelim += shift;
        w->mode += shift;
        shift += w->shift + change;
    }
}

static void first_walk(int v, int left_sibling) {
    LNode *n = &nodes[v];
    if (is_leaf(v)) {
        if (left_sibling >= 0) n->prelim = nodes[left_sibling].prelim + distance;
        return;
    }
    int default_ancestor = n->children[0], previous = -1;
    for (int i = 0; i < n->nchildren; i++) {
        int w = n->children[i];
        first_walk(w, previous);
        default_ancestor = apportion(w, default_ancestor, previous, v);
        previous = w;
    }
    execute_shifts(v);
    float midpoint = (nodes[n->children[0]].prelim + nodes[n->children[n->nchildren - 1]].prelim) / 2;
    if (left_sibling >= 0) {
        n->prelim = nodes[left_sibling].prelim + distance;
        n->mode = n->prelim - midpoint;
    } else {
        n->prelim = midpoint;
    }
}

static void second_walk(int v, float m, int level) {
    nodes[v].x = nodes[v].prelim + m;
    nodes[v].level = level;
    for (int i = 0; i < nodes[v].nchildren; i++) second_walk(nodes[v].children[i], m + nodes[v].mode, level + 1);
}

static void reset(void) {
    for (int i = 0; i < N; i++) {
        LNode *n = &nodes[i];
        n->prelim = n->mode = n->shift = n->change = 0;
        n->thread = n->ancestor = n->number = -1;
    }
}

/* lay out the root with only children [from, to) of its own */
static void layout_half(const int *all, int count, int from, int to) {
    reset();
    nodes[0].nchildren = 0;
    for (int i = from; i < to; i++) nodes[0].children[nodes[0].nchildren++] = all[i];
    (void)count;
    if (!nodes[0].nchildren) return;
    first_walk(0, -1);
    second_walk(0, -nodes[0].prelim, 0);
}

static int round_cell(float f) { return f >= 0 ? (int)(f + 0.5f) : -(int)(-f + 0.5f); }

static void store(TechLayoutNode *out, int v, int sign) {
    out[v].x = (int16_t)round_cell(nodes[v].x);
    out[v].y = (int16_t)(sign * nodes[v].level * (TECH_NODE_CELLS + TECH_GAP_CELLS));
    for (int i = 0; i < nodes[v].nchildren; i++) store(out, nodes[v].children[i], sign);
}

void tech_layout(TechLayoutNode out[TECH_NODE_COUNT]) {
    int index[TECH_ITEM + ITEM_COUNT];
    for (int c = 0; c < TECH_ITEM + ITEM_COUNT; c++) index[c] = -1;
    for (int i = 0; i < N; i++) index[tech_order[i]] = i;
    memset(nodes, 0, sizeof(nodes));
    for (int i = 0; i < N; i++) {
        TechContent c = tech_order[i];
        out[i].content = c;
        out[i].parent = (int8_t)(i == 0 ? -1 : index[tech_parent(c)]);
        nodes[i].parent = out[i].parent;
        if (i) {
            LNode *p = &nodes[out[i].parent];
            p->children[p->nchildren++] = i;
        }
    }
    int root_children[MAX_CHILDREN], count = nodes[0].nchildren;
    memcpy(root_children, nodes[0].children, sizeof(root_children));
    int half = (count + 1) / 2;   /* Mathf.ceil(length / 2f) */
    /* first half upwards, the rest downwards */
    layout_half(root_children, count, 0, half);
    for (int i = 0; i < nodes[0].nchildren; i++) store(out, nodes[0].children[i], -1);
    layout_half(root_children, count, half, count);
    for (int i = 0; i < nodes[0].nchildren; i++) store(out, nodes[0].children[i], 1);
    out[0].x = out[0].y = 0;
    nodes[0].nchildren = count;
    memcpy(nodes[0].children, root_children, sizeof(root_children));
}
