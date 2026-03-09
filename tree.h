#ifndef TREE_H
#define TREE_H
#include "block.h"

typedef enum { RB_RED, RB_BLACK } rb_color;

typedef struct rb_node {
    struct rb_node *parent;
    struct rb_node *left;
    struct rb_node *right;
    rb_color color;
    struct rb_node *list_next;
    struct rb_node *list_prev;
} rb_node;

extern rb_node *free_tree_root;

static inline rb_node *block_to_node(block_header *block) {
    return (rb_node *)block_to_payload(block);
}

static inline block_header *node_to_block(rb_node *node) {
    return payload_to_block((void *)node);
}

static inline size_t node_size(rb_node *node) {
    return block_size(node_to_block(node));
}

void tree_insert(block_header *block);
void tree_remove(block_header *block);
block_header *tree_find_best_fit(size_t size);

#endif // TREE_H