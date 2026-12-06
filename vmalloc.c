#include "vm.h"
#include "vmlib.h"
#include <inttypes.h>
#include <stdlib.h>
#define SMALL_CUTOFF 128

// TODO fix#3: Two doubly linked free lists (small < 128B, large >= 128B)
size_t *small_head = NULL;
size_t *large_head = NULL;

static int seg_inited = 0;

void* align_me16(void* ptr) {
	// TODO: Implement align_me16 in this function body
	unsigned long i = (unsigned long)(uintptr_t)ptr;
	return (void*)(uintptr_t)(((i + 15) & ~(uintptr_t)0xF));
}

static size_t **bin_head_for(size_t blk_size) {
	if (blk_size < SMALL_CUTOFF) {
		return &small_head;
	}
	return &large_head;
}

static size_t *get_prev(size_t *hdr) {
	return *(size_t **)((char *)hdr + 8);
}

static void set_prev(size_t *hdr, size_t *prev_hdr) {
	*(size_t **)((char *)hdr + 8) = prev_hdr;
}

static size_t *get_next(size_t *hdr) {
	return *(size_t **)((char *)hdr + 16);
}

static void set_next(size_t *hdr, size_t *next_hdr) {
	*(size_t **)((char *)hdr + 16) = next_hdr;
}

static void insert_free(size_t *hdr) {
	size_t sz = (*hdr) & ~(size_t)0xF;
	size_t **head_ptr = bin_head_for(sz);
	size_t *old_head = *head_ptr;

	set_prev(hdr, NULL);
	set_next(hdr, old_head);
	if (old_head != NULL) {
		set_prev(old_head, hdr);
	}
	*head_ptr = hdr;
}

static void remove_free(size_t *hdr) {
	size_t sz = (*hdr) & ~(size_t)0xF;
	size_t **head_ptr = bin_head_for(sz);
	size_t *prev_hdr = get_prev(hdr);
	size_t *next_hdr = get_next(hdr);

	if (prev_hdr != NULL) {
		set_next(prev_hdr, next_hdr);
	} else {
		if (*head_ptr == hdr) {
			*head_ptr = next_hdr;
		}
	}

	if (next_hdr != NULL) {
		set_prev(next_hdr, prev_hdr);
	}

	set_prev(hdr, NULL);
	set_next(hdr, NULL);
}

static size_t *find_fit(size_t *head, size_t needed) {
	size_t *cur = head;
	while (cur != NULL) {
		size_t sz = (*cur) & ~(size_t)0xF;
		if (((*cur) & 0x1) == 0 && sz >= needed) {
			return cur;
		}
		cur = get_next(cur);
	}
	return NULL;
}

// TODO fix#0: Heap memory is not guaranteed zeroed on start; initialize one free block
// over the heap instead of relying on *heap_start == 0.
static void init_heap_once(void) {
	if (seg_inited == 0 && heap_start != NULL && heap_size >= 32) {
		small_head = NULL;
		large_head = NULL;
		seg_inited = 1;

		size_t total = heap_size & ~(size_t)0xF;
		if (total >= 32) {
			*(size_t *)heap_start = total;
			*(size_t *)((char *)heap_start + total - 8) = total;
			insert_free((size_t *)heap_start);
		}
	}
}

void *vmalloc(size_t size)
{
	/*if(heap_start == NULL || size == 0 ||heap_size < 16 || (size_t) size > (size_t)(heap_size-16))
		return NULL;
    uintptr_t minspace = (uintptr_t)align_me16((void*)(uintptr_t)(size+16));
	if(heap_size < minspace)
		return NULL;
	if(*(size_t*)heap_start == 0)
		*(size_t*)heap_start = heap_size;
	size_t *start = (size_t *)heap_start;
	unsigned long counter = 0;
	size_t nxt;
	while(counter <= (unsigned long)heap_size-minspace && (((*(size_t*)start & 0x1) == 0x1) || ((*(size_t*)start & ~0xF) < minspace))){
		nxt = *(size_t*)(start) & ~0xF;	
		start = (size_t *)((char*)start + nxt);
		
		counter += (unsigned long)nxt;
	}

	if(counter <= (unsigned long) heap_size-minspace){
		unsigned long old = *(size_t*)start & ~0xF;

		*(size_t*)start = (size_t)minspace | 0x1;
		//masking with 1 bit at end
		if(start != heap_start && ((*(size_t*)((char*)start - (*(size_t*)((char*)start - 8)& ~0xF)) & 0x1) != 0x1))
			*(size_t*)start = *(size_t*)start | 0x2;
		//masking with 0x2
//		*(size_t*)((char*)start + minspace-8) = (size_t)(minspace);
		if(old  - minspace >= minspace){
			size_t alloc = (old - minspace) & ~0xF;
			*(size_t*)((char*)start + minspace) = alloc | 0x2;
			*(size_t*)((char*)start + old - 8) = alloc | 0x2;
		}
		return (void*)((char*)start+8);//intiially past the header
	}
	return NULL;*/
	if (size == 0 || heap_start == NULL || heap_size < 32) {
		return NULL;
	}
	if (size > SIZE_MAX - 16 - 15) {
		return NULL;
	}

	init_heap_once();

	size_t minspace = (size_t)(uintptr_t)align_me16((void *)(uintptr_t)(size + 16));
	if (minspace < 32) {
		minspace = 32;
	}
	if (minspace > heap_size) {
		return NULL;
	}

	// TODO fix#3: Check small bin first for small blocks, falling back to large bin if needed.
	size_t *start = NULL;
	if (minspace < SMALL_CUTOFF) {
		start = find_fit(small_head, minspace);
		if (start == NULL) {
			start = find_fit(large_head, minspace);
		}
	} else {
		start = find_fit(large_head, minspace);
	}

	// TODO fix#0: Only allocate if a valid free block large enough for `minspace` was found.
	if (start != NULL && ((*start) & 0x1) == 0 && (((*start) & ~(size_t)0xF) >= minspace)) {
		size_t old = (*start) & ~(size_t)0xF;
		remove_free(start);

		// TODO fix#1: Only split if leftover can hold a 32-byte free block; write full size_t
		// words (not char bytes), use `|` for flags, and insert remainder into its bin.
		if (old >= minspace + 32) {
			size_t rem = (old - minspace) & ~(size_t)0xF;
			*(size_t *)start = minspace | 0x1;
			*(size_t *)((char *)start + minspace - 8) = minspace | 0x1;

			size_t *rem_hdr = (size_t *)((char *)start + minspace);
			*rem_hdr = rem;
			*(size_t *)((char *)rem_hdr + rem - 8) = rem;
			insert_free(rem_hdr);
		} else {
			*(size_t *)start = old | 0x1;
			*(size_t *)((char *)start + old - 8) = old | 0x1;
		}

		// TODO fix#1: Return pointer after 8-byte header to user payload.
		return (void *)((char *)start + 8);
	}
	return NULL;
}
