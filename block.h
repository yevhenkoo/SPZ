#ifndef BLOCK_H
#define BLOCK_H

#include "allocator_impl.h"

typedef struct block_header {
    size_t size_and_flags; 
    size_t prev_size;
    size_t offset;         
} block_header;

#define FLAG_BUSY  0x1
#define FLAG_FIRST 0x2
#define FLAG_LAST  0x4
#define FLAGS_MASK 0x7

static inline size_t block_size(block_header *block) {
    return block->size_and_flags & ~FLAGS_MASK;
}

static inline bool block_is_busy(block_header *block) {
    return (block->size_and_flags & FLAG_BUSY) != 0;
}

static inline void block_set_busy(block_header *block, bool busy) {
    if (busy) block->size_and_flags |= FLAG_BUSY;
    else      block->size_and_flags &= ~FLAG_BUSY;
}

static inline void block_set_size(block_header *block, size_t size) {
    block->size_and_flags = size | (block->size_and_flags & FLAGS_MASK);
}

static inline void *block_to_payload(block_header *block) {
    return (void *)((char *)block + sizeof(block_header));
}

static inline block_header *payload_to_block(void *payload) {
    return (block_header *)((char *)payload - sizeof(block_header));
}

static inline block_header *block_next(block_header *block) {
    return (block_header *)((char *)block + block_size(block));
}

static inline block_header *block_prev(block_header *block) {
    if (block->size_and_flags & FLAG_FIRST) return NULL;
    return (block_header *)((char *)block - block->prev_size);
}
#endif // BLOCK_H