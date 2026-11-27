/**
 * CSE 29: Intro to Computer Systems and Software Tools
 * Programming Assignment 4
 *
 * vminit.c
 * This file sets up and tears down the simulated heap used by our memory
 * allocation system. It defines the heap_start and heap_size globals declared
 * in vm.h.
 */

#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>

#include "vm.h"
#include "vmlib.h"

void *heap_start = NULL;
size_t heap_size = 0;

/**
 * Round up heap size to a multiple of the page size.
 */
static size_t get_heap_size(size_t requested_size)
{
    size_t pagesize = getpagesize();
    size_t padsize = requested_size % pagesize;
    padsize = (pagesize - padsize) % pagesize;

    return requested_size + padsize;
}

/**
 * Create the heap: one large region of memory obtained with mmap.
 * Returns 0 on success, or -1 on failure.
 */
int vminit(size_t sz)
{
    if (heap_start) {
        fprintf(stderr, "vminit: error: vminit called more than once.\n");
        return -1;
    }
    if (sz == 0) {
        fprintf(stderr, "vminit: error: invalid size.\n");
        return -1;
    }

    sz = get_heap_size(sz);
    void *ptr = mmap(NULL, sz, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (ptr == MAP_FAILED) {
        fprintf(stderr, "vminit: error: failed to create the heap.\n");
        return -1;
    }

    heap_start = ptr;
    heap_size = sz;
    return 0;
}

/**
 * Release the heap.
 */
void vmdestroy(void)
{
    if (heap_start)
        munmap(heap_start, heap_size);
    heap_start = NULL;
    heap_size = 0;
}
