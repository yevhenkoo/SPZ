#include "allocator.h"
#include "block.h"
#include "kernel.h"
#include "tree.h"
#include <stdio.h>
#include <string.h>

static void *first_arena = NULL;

static size_t align_to_page(size_t size) {
#if PAGE_SIZE > 0
    return (size + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
#else
    return size;
#endif
}

static void block_split(block_header *block, size_t needed_size) {
    size_t total_size = block_size(block);
    if (total_size >= needed_size + sizeof(block_header) + MIN_BLOCK_SIZE) {
        block_header *next_block = (block_header *)((char *)block + needed_size);

        next_block->size_and_flags = 0; 
        block_set_size(next_block, total_size - needed_size);
        block_set_busy(next_block, false);
        next_block->prev_size = needed_size;
        next_block->offset = block->offset + needed_size;
        
        size_t orig_flags = block->size_and_flags & FLAGS_MASK;
        
        block_set_size(block, needed_size);
        block->size_and_flags = (block->size_and_flags & ~FLAGS_MASK) | (orig_flags & ~FLAG_LAST);
        next_block->size_and_flags |= (orig_flags & FLAG_LAST);
        
        if (!(next_block->size_and_flags & FLAG_LAST)) {
            block_next(next_block)->prev_size = block_size(next_block);
        }

        tree_insert(next_block);
    }
}

static block_header *block_merge(block_header *block) {
    if (!(block->size_and_flags & FLAG_LAST)) {
        block_header *next = block_next(block);
        if (!block_is_busy(next)) {
            tree_remove(next);
            size_t next_flags = next->size_and_flags & FLAGS_MASK;
            block_set_size(block, block_size(block) + block_size(next));
            block->size_and_flags = (block->size_and_flags & ~FLAG_LAST) | (next_flags & FLAG_LAST);
        }
    }
    
    if (!(block->size_and_flags & FLAG_FIRST)) {
        block_header *prev = block_prev(block);
        if (!block_is_busy(prev)) {
            tree_remove(prev);
            size_t block_flags = block->size_and_flags & FLAGS_MASK;
            block_set_size(prev, block_size(prev) + block_size(block));
            prev->size_and_flags = (prev->size_and_flags & ~FLAG_LAST) | (block_flags & FLAG_LAST);
            block = prev;
        }
    }
    
    if (!(block->size_and_flags & FLAG_LAST)) {
        block_next(block)->prev_size = block_size(block);
    }
    return block;
}

static void create_new_arena(size_t size) {
    void *arena = os_alloc(size);
    if (!arena) return;
    
    block_header *initial = (block_header *)arena;
    block_set_size(initial, size);
    initial->size_and_flags |= FLAG_FIRST | FLAG_LAST;
    block_set_busy(initial, false);
    initial->prev_size = 0;
    initial->offset = 0;
    
    if (!first_arena) first_arena = arena;
    tree_insert(initial); 
}

void *mem_alloc(size_t size) {
    if (size == 0) return NULL;
    size_t needed_size = ALIGN(size) + sizeof(block_header);
    if (needed_size < MIN_BLOCK_SIZE) needed_size = MIN_BLOCK_SIZE;

    if (!first_arena) create_new_arena(DEFAULT_ARENA_SIZE);

    block_header *best_block = tree_find_best_fit(needed_size);
    
    if (!best_block) {

        size_t arena_size = (needed_size > DEFAULT_ARENA_SIZE) ? needed_size : DEFAULT_ARENA_SIZE;
        arena_size = align_to_page(arena_size);
        
        create_new_arena(arena_size);
        best_block = tree_find_best_fit(needed_size);
        if (!best_block) return NULL;
    }

    tree_remove(best_block);
    block_set_busy(best_block, true);
    block_split(best_block, needed_size);
    
    return block_to_payload(best_block);
}

void mem_free(void *ptr) {
    if (!ptr) return;
    block_header *block = payload_to_block(ptr);
    block_set_busy(block, false);
    
    block = block_merge(block);

    bool is_first = (block->size_and_flags & FLAG_FIRST);
    bool is_last  = (block->size_and_flags & FLAG_LAST);
    
    if (is_first && is_last) {
        size_t total_arena_size = block_size(block);
        if ((void*)block == first_arena) {
            first_arena = NULL;
        }
        os_free(block, total_arena_size); 
        return; 
    }

    tree_insert(block);

#if PAGE_SIZE > 0
    if (block_size(block) >= PAGE_SIZE) {
        
        size_t metadata_size = sizeof(block_header) + sizeof(rb_node);
        
        size_t page_offset = (PAGE_SIZE - (block->offset % PAGE_SIZE)) % PAGE_SIZE;

        if (page_offset < metadata_size) {
            page_offset += PAGE_SIZE;
        }
        
        if (block_size(block) > page_offset) {
            size_t available_for_pages = block_size(block) - page_offset;
            size_t pages_size = (available_for_pages / PAGE_SIZE) * PAGE_SIZE;
            
            if (pages_size > 0) {
                void *page_start = (char *)block + page_offset;
                os_advise_free(page_start, pages_size);
            }
        }
    }
#endif
}

void *mem_realloc(void *ptr, size_t size) {
    if (!ptr) return mem_alloc(size);
    if (size == 0) { mem_free(ptr); return NULL; }

    block_header *block = payload_to_block(ptr);
    size_t needed_size = ALIGN(size) + sizeof(block_header);
    if (needed_size < MIN_BLOCK_SIZE) needed_size = MIN_BLOCK_SIZE;
    size_t current_size = block_size(block);

    bool is_first = (block->size_and_flags & FLAG_FIRST);
    bool is_last  = (block->size_and_flags & FLAG_LAST);
    bool is_large_standalone = (is_first && is_last && current_size > DEFAULT_ARENA_SIZE);

    if (is_large_standalone) {
        if (needed_size <= current_size) {

            if (needed_size >= current_size / 2 && needed_size > DEFAULT_ARENA_SIZE) {
                return ptr; 
            }
        }

    } else {
        
        if (current_size >= needed_size) {
            block_split(block, needed_size);
            return ptr;
        }

        if (!is_last) {
            block_header *next = block_next(block);
            if (!block_is_busy(next) && (current_size + block_size(next)) >= needed_size) {
                tree_remove(next);
                size_t next_flags = next->size_and_flags & FLAGS_MASK;
                block_set_size(block, current_size + block_size(next));
                block->size_and_flags = (block->size_and_flags & ~FLAG_LAST) | (next_flags & FLAG_LAST);
                
                if (!(block->size_and_flags & FLAG_LAST)) {
                    block_next(block)->prev_size = block_size(block);
                }
                block_split(block, needed_size);
                return ptr;
            }
        }
    }


    void *new_ptr = mem_alloc(size);
    if (new_ptr) {
        size_t payload_current = current_size - sizeof(block_header);
        memcpy(new_ptr, ptr, (size < payload_current) ? size : payload_current);
        mem_free(ptr);
    }
    return new_ptr;
}

void mem_show(void) {
    printf("\n=================================================================\n");
    printf("                     MEMORY DUMP (mem_show)                      \n");
    printf("=================================================================\n");
    if (!first_arena) {
        printf(" Allocator is empty. No active arenas (all memory returned to OS).\n");
        printf("=================================================================\n");
        return;
    }

    block_header *curr = (block_header *)first_arena;
    int block_num = 1;
    size_t total_free = 0, total_busy = 0;

    while (curr) {
        bool is_busy = block_is_busy(curr);
        size_t size = block_size(curr);
        bool is_first = (curr->size_and_flags & FLAG_FIRST) != 0;
        bool is_last  = (curr->size_and_flags & FLAG_LAST) != 0;

        printf(" [%2d] Address: %p | Size: %8zu bytes | %s | %s%s\n",
               block_num++, (void*)curr, size,
               is_busy ? "[BUSY]" : "[FREE]",
               is_first ? "FIRST " : "",
               is_last  ? "LAST" : "");

        if (is_busy) total_busy += size;
        else         total_free += size;

        if (is_last) break;
        curr = block_next(curr); 
    }
    printf("-----------------------------------------------------------------\n");
    printf(" Total busy: %zu bytes | Total free: %zu bytes\n", total_busy, total_free);
    printf("=================================================================\n\n");
}