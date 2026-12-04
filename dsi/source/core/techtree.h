/*
 * Mindustry DSi - where each node of the tech tree goes on screen.
 *
 * The original's ResearchDialog.treeLayout(): the core in the middle, the
 * first half of its children laid out upwards and the rest downwards, each
 * half with BranchTreeLayout (the Walker / Buchheim tidy tree algorithm of
 * abego TreeLayout). Nodes are 3 cells square (the original's 60 px) with
 * a gap of 1 cell (its 20 px) between nodes and between levels.
 * Original project: https://github.com/Anuken/Mindustry (GPLv3).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_TECHTREE_H
#define MDSI_TECHTREE_H

#include <stdint.h>
#include "content.h"

#define TECH_NODE_CELLS 3     /* a node is 3 x 3 cells of 8 px */
#define TECH_GAP_CELLS  1

typedef struct {
    uint8_t block;     /* BlockId; BLOCK_CORE for the root */
    int8_t parent;     /* index of the parent node, -1 for the root */
    int16_t x, y;      /* centre cell, relative to the core's; y grows downwards */
} TechLayoutNode;

/* Fill `out` with the TECH_NODE_COUNT nodes of the tree, in tech_order. */
void tech_layout(TechLayoutNode out[TECH_NODE_COUNT]);

#endif
