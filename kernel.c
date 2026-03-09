#include "kernel.h"
#include <windows.h> 

void *os_alloc(size_t size) {
    return VirtualAlloc(NULL, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
}

void os_free(void *ptr, size_t size) {
    (void)size; 
    VirtualFree(ptr, 0, MEM_RELEASE);
}

void os_advise_free(void *ptr, size_t size) {
    VirtualAlloc(ptr, size, MEM_RESET, PAGE_READWRITE);
}