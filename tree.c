#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>


#define MASK_SIZE ~(0x7) 


typedef struct block_header {
    size_t size_flags; 
    size_t prev_size;  
} block_header;


typedef enum { RB_BLACK, RB_RED } rb_color;


typedef struct rb_node {
    struct rb_node *left;
    struct rb_node *right;
    struct rb_node *parent;
    struct rb_node *list_next; 
    struct rb_node *list_prev; 
    rb_color color;
} rb_node;


rb_node *free_tree_root = NULL;


static inline size_t get_size(block_header *h) { 
    return h->size_flags & MASK_SIZE; 
}

static inline rb_node* block_to_node(block_header *block) {
    return (rb_node*)((uint8_t*)block + sizeof(block_header));
}

static inline block_header* node_to_block(rb_node *node) {
    return (block_header*)((uint8_t*)node - sizeof(block_header));
}

static inline size_t node_size(rb_node *node) {
    return get_size(node_to_block(node));
}



static void left_rotate(rb_node *x) {
    if (!x || !x->right) return;
    rb_node *y = x->right;
    
    x->right = y->left;
    if (y->left != NULL) y->left->parent = x;
    
    y->parent = x->parent;
    if (x->parent == NULL) free_tree_root = y;
    else if (x == x->parent->left) x->parent->left = y;
    else x->parent->right = y;
    
    y->left = x;
    x->parent = y;
}

static void right_rotate(rb_node *x) {
    if (!x || !x->left) return;
    rb_node *y = x->left;
    
    x->left = y->right;
    if (y->right != NULL) y->right->parent = x;
    
    y->parent = x->parent;
    if (x->parent == NULL) free_tree_root = y;
    else if (x == x->parent->right) x->parent->right = y;
    else x->parent->left = y;
    
    y->right = x;
    x->parent = y;
}



static void insert_fixup(rb_node *z) {
    while (z && z->parent != NULL && z->parent->color == RB_RED) {
        if (z->parent == z->parent->parent->left) {
            rb_node *y = z->parent->parent->right; 
            if (y != NULL && y->color == RB_RED) {
                z->parent->color = RB_BLACK;
                y->color = RB_BLACK;
                z->parent->parent->color = RB_RED;
                z = z->parent->parent;
            } else {
                if (z == z->parent->right) {
                    z = z->parent;
                    left_rotate(z);
                }
                z->parent->color = RB_BLACK;
                z->parent->parent->color = RB_RED;
                right_rotate(z->parent->parent);
            }
        } else { 
            rb_node *y = z->parent->parent->left; 
            if (y != NULL && y->color == RB_RED) {
                z->parent->color = RB_BLACK;
                y->color = RB_BLACK;
                z->parent->parent->color = RB_RED;
                z = z->parent->parent;
            } else {
                if (z == z->parent->left) {
                    z = z->parent;
                    right_rotate(z);
                }
                z->parent->color = RB_BLACK;
                z->parent->parent->color = RB_RED;
                left_rotate(z->parent->parent);
            }
        }
    }
    if (free_tree_root) free_tree_root->color = RB_BLACK;
}

void tree_insert(block_header *block) {
    rb_node *new_node = block_to_node(block);
    new_node->left = new_node->right = new_node->parent = NULL;
    new_node->list_next = new_node->list_prev = NULL;
    new_node->color = RB_RED; 

    size_t insert_size = get_size(block);
    rb_node *y = NULL;
    rb_node *x = free_tree_root;


    while (x != NULL) {
        y = x;
        size_t x_size = node_size(x);
        
        if (insert_size == x_size) {
            
            new_node->list_next = x->list_next;
            if (x->list_next) x->list_next->list_prev = new_node;
            x->list_next = new_node;
            new_node->list_prev = x;
            return; 
        } else if (insert_size < x_size) {
            x = x->left;
        } else {
            x = x->right;
        }
    }

    new_node->parent = y;
    if (y == NULL) free_tree_root = new_node;
    else if (insert_size < node_size(y)) y->left = new_node;
    else y->right = new_node;

    insert_fixup(new_node); 
}


static void rb_transplant(rb_node *u, rb_node *v) {
    if (u->parent == NULL) free_tree_root = v;
    else if (u == u->parent->left) u->parent->left = v;
    else u->parent->right = v;
    if (v != NULL) v->parent = u->parent;
}

static void delete_fixup(rb_node *x, rb_node *x_parent) {
    while (x != free_tree_root && (x == NULL || x->color == RB_BLACK)) {
        bool is_left = (x != NULL) ? (x == x_parent->left) : (x_parent->left == NULL);
        
        if (is_left) {
            rb_node *w = x_parent->right; 
            if (w && w->color == RB_RED) {
                w->color = RB_BLACK;
                x_parent->color = RB_RED;
                left_rotate(x_parent);
                w = x_parent->right;
            }
            if ((!w->left || w->left->color == RB_BLACK) && (!w->right || w->right->color == RB_BLACK)) {
                w->color = RB_RED;
                x = x_parent;
                x_parent = x->parent;
            } else {
                if (!w->right || w->right->color == RB_BLACK) {
                    if (w->left) w->left->color = RB_BLACK;
                    w->color = RB_RED;
                    right_rotate(w);
                    w = x_parent->right;
                }
                w->color = x_parent->color;
                x_parent->color = RB_BLACK;
                if (w->right) w->right->color = RB_BLACK;
                left_rotate(x_parent);
                x = free_tree_root;
            }
        } else { 
            rb_node *w = x_parent->left; 
            if (w && w->color == RB_RED) {
                w->color = RB_BLACK;
                x_parent->color = RB_RED;
                right_rotate(x_parent);
                w = x_parent->left;
            }
            if ((!w->right || w->right->color == RB_BLACK) && (!w->left || w->left->color == RB_BLACK)) {
                w->color = RB_RED;
                x = x_parent;
                x_parent = x->parent;
            } else {
                if (!w->left || w->left->color == RB_BLACK) {
                    if (w->right) w->right->color = RB_BLACK;
                    w->color = RB_RED;
                    left_rotate(w);
                    w = x_parent->left;
                }
                w->color = x_parent->color;
                x_parent->color = RB_BLACK;
                if (w->left) w->left->color = RB_BLACK;
                right_rotate(x_parent);
                x = free_tree_root;
            }
        }
    }
    if (x != NULL) x->color = RB_BLACK;
}

void tree_remove(block_header *block) {
    if (!block) return;
    rb_node *z = block_to_node(block);

    if (z->list_prev != NULL) {
        z->list_prev->list_next = z->list_next;
        if (z->list_next) z->list_next->list_prev = z->list_prev;
        return;
    }

    if (z->list_next != NULL) {
        rb_node *replacement = z->list_next;
        replacement->parent = z->parent;
        replacement->left = z->left;
        replacement->right = z->right;
        replacement->color = z->color; 
        
        if (z->left) z->left->parent = replacement;
        if (z->right) z->right->parent = replacement;
        if (z->parent == NULL) free_tree_root = replacement;
        else if (z == z->parent->left) z->parent->left = replacement;
        else z->parent->right = replacement;
        
        replacement->list_prev = NULL;
        return; 
    }


    rb_node *y = z;
    rb_color y_original_color = y->color;
    rb_node *x = NULL;
    rb_node *x_parent = NULL;

    if (z->left == NULL) {
        x = z->right; 
        x_parent = z->parent;
        rb_transplant(z, z->right);
    } else if (z->right == NULL) {
        x = z->left; 
        x_parent = z->parent;
        rb_transplant(z, z->left);
    } else {
        y = z->right;
        while (y->left != NULL) y = y->left;
        
        y_original_color = y->color;
        x = y->right;
        
        if (y->parent == z) {
            x_parent = y;
        } else {
            x_parent = y->parent;
            rb_transplant(y, y->right);
            y->right = z->right;
            y->right->parent = y;
        }
        
        rb_transplant(z, y);
        y->left = z->left;
        y->left->parent = y;
        y->color = z->color;
    }
    
    if (y_original_color == RB_BLACK) {
        delete_fixup(x, x_parent);
    }
}


block_header* tree_find_best_fit(size_t needed_size) {
    rb_node *curr = free_tree_root;
    rb_node *best = NULL;

    while (curr != NULL) {
        size_t current_size = node_size(curr);
        
        if (current_size == needed_size) {
            return node_to_block(curr); 
        } else if (current_size > needed_size) {
            best = curr;        
            curr = curr->left;  
        } else {
            curr = curr->right; 
        }
    }
    
    return best ? node_to_block(best) : NULL;
}