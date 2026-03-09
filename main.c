#include "allocator.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define HISTORY_SIZE 100
#define TEST_ITERATIONS 10000

typedef struct {
    void *ptr;
    size_t size;
    unsigned char checksum;
} alloc_record;

unsigned char calc_checksum(void *ptr, size_t size) {
    unsigned char sum = 0;
    unsigned char *bytes = (unsigned char *)ptr;
    for (size_t i = 0; i < size; i++) sum ^= bytes[i];
    return sum;
}


void run_visual_demo() {
    printf(" START OF VISUAL ALLOCATOR DEMONSTRATION \n");
    mem_show(); 

    printf("\n--- STEP 1: Allocating three blocks (A=100, B=250, C=100 bytes) ---\n");
    void *a = mem_alloc(100);
    void *b = mem_alloc(250);
    void *c = mem_alloc(100);
    printf("Pointers received: A = %p, B = %p, C = %p\n", a, b, c);
    mem_show(); 

    printf("\n--- STEP 2: Freeing middle block B (mem_free demonstration) ---\n");
    mem_free(b);
    mem_show(); 

    printf("\n--- STEP 3: Allocating block D=80 (SPLITTING demonstration) ---\n");
    printf("Allocator should find free block B in O(log n) time and cut a piece from it.\n");
    void *d = mem_alloc(80);
    printf("Pointer received: D = %p (should match former B)\n", d);
    mem_show(); 

    printf("\n--- STEP 4: Shrinking block C to 50 (REALLOC in-place demonstration) ---\n");
    c = mem_realloc(c, 50);
    printf("Pointer C after realloc: %p\n", c);
    mem_show();

    printf("\n--- STEP 5: Freeing all blocks (MERGING and returning to OS demonstration) ---\n");
    printf("Freeing A, C, and D. Free neighbors will merge. Since the arena becomes completely free, it will be returned to the OS.\n");
    mem_free(a);
    mem_free(c);
    mem_free(d);
    mem_show(); 
}


void run_stress_test() {
    printf("\n>>> START OF AUTOMATED STRESS TEST (10,000 iterations) <<<\n");
    srand(time(NULL));
    alloc_record history[HISTORY_SIZE] = {0};

    for (int i = 0; i < TEST_ITERATIONS; i++) {
        int idx = rand() % HISTORY_SIZE;
        int action = rand() % 3;

        if (action == 0 || history[idx].ptr == NULL) {
            if (history[idx].ptr != NULL) mem_free(history[idx].ptr);
            size_t size = (rand() % 4096) + 1;
            history[idx].ptr = mem_alloc(size);
            if (history[idx].ptr) {
                history[idx].size = size;
                memset(history[idx].ptr, (unsigned char)(rand() % 256), size);
                history[idx].checksum = calc_checksum(history[idx].ptr, size);
            }
        } else if (action == 1) {
            if (history[idx].ptr) {
                if (calc_checksum(history[idx].ptr, history[idx].size) != history[idx].checksum) {
                    printf("ERROR: Checksum mismatch before free at index %d!\n", idx);
                    exit(1);
                }
                mem_free(history[idx].ptr);
                history[idx].ptr = NULL;
            }
        } else {
            if (history[idx].ptr) {
                if (calc_checksum(history[idx].ptr, history[idx].size) != history[idx].checksum) {
                    printf("ERROR: Checksum mismatch before realloc at index %d!\n", idx);
                    exit(1);
                }
                size_t new_size = (rand() % 8192) + 1;
                void *new_ptr = mem_realloc(history[idx].ptr, new_size);
                if (new_ptr) {
                    history[idx].ptr = new_ptr;
                    history[idx].size = new_size;
                    memset(history[idx].ptr, (unsigned char)(rand() % 256), new_size);
                    history[idx].checksum = calc_checksum(history[idx].ptr, new_size);
                }
            }
        }
    }
    

    for (int i = 0; i < HISTORY_SIZE; i++) {
        if (history[i].ptr) mem_free(history[i].ptr);
    }

    printf("Stress test completed successfully! No memory corruption detected.\n");
    mem_show();
}

int main() {
    run_visual_demo();
    run_stress_test();
    return 0;
}