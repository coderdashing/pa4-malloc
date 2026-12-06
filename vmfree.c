#include "vm.h"
#include "vmlib.h"
#include <inttypes.h>
#include <stdlib.h>
#include <stdio.h>
#define SMALL_CUTOFF 128

// TODO fix#3: Share the small/large free-list heads from vmalloc.c.
extern size_t *small_head;
extern size_t *large_head;

static size_t **bin_head_for_f(size_t blk_size) {
	if (blk_size < SMALL_CUTOFF) {
		return &small_head;
	}
	return &large_head;
}

static size_t *get_prev_f(size_t *hdr) {
	return *(size_t **)((char *)hdr + 8);
}

static void set_prev_f(size_t *hdr, size_t *prev_hdr) {
	*(size_t **)((char *)hdr + 8) = prev_hdr;
}

static size_t *get_next_f(size_t *hdr) {
	return *(size_t **)((char *)hdr + 16);
}

static void set_next_f(size_t *hdr, size_t *next_hdr) {
	*(size_t **)((char *)hdr + 16) = next_hdr;
}

static void insert_free_f(size_t *hdr) {
	size_t sz = (*hdr) & ~(size_t)0xF;
	size_t **head_ptr = bin_head_for_f(sz);
	size_t *old_head = *head_ptr;

	set_prev_f(hdr, NULL);
	set_next_f(hdr, old_head);
	if (old_head != NULL) {
		set_prev_f(old_head, hdr);
	}
	*head_ptr = hdr;
}

static void remove_free_f(size_t *hdr) {
	size_t sz = (*hdr) & ~(size_t)0xF;
	size_t **head_ptr = bin_head_for_f(sz);
	size_t *prev_hdr = get_prev_f(hdr);
	size_t *next_hdr = get_next_f(hdr);

	if (prev_hdr != NULL) {
		set_next_f(prev_hdr, next_hdr);
	} else {
		if (*head_ptr == hdr) {
			*head_ptr = next_hdr;
		}
	}

	if (next_hdr != NULL) {
		set_prev_f(next_hdr, prev_hdr);
	}

	set_prev_f(hdr, NULL);
	set_next_f(hdr, NULL);
}void vmfree(void *ptr)
{
	//checks if heap pointer does not exist or heap is empty or parameter is null or parameter is out of bounds
	/*if(heap_start == NULL || heap_size == 0 || ptr == NULL || ptr < heap_start ||(size_t*) ptr >(size_t*)((char*) heap_start + heap_size)){
		fprintf(stderr, "free: invalid pointer\n");
		return;
	}
	size_t *cur = (size_t*)((char*)ptr-8);
	while((int)((unsigned long)*cur & 0x2) == 0 && cur != heap_start){
		
		*(size_t*)cur = (*(size_t*)cur & ~0x1);
		//*(size_t*)((char*)cur+(*(size_t*)cur & ~0xF) - 8) = *(size_t*)cur; 
		cur = (size_t*)((char*)cur -( *(size_t*)((char*)cur - 8) & ~0xF));
		
	}
	cur = (size_t*)((char*)ptr-8);
	while((int)((unsigned long)*cur & 0x1) == 1 && cur !=(size_t*)( (char*)heap_start+heap_size)){
		
		*(size_t*)cur = (*(size_t*)cur & ~0x3);
		//*(size_t*)((char*)cur+(*(size_t*)cur & ~0xF) - 8) = *(size_t*)cur; 
		cur = (size_t*)((char*)cur + (*(size_t*)cur & ~0xF));
	}*/
	// TODO fix#2: Check NULL and heap bounds cleanly using `(char *)` and `>=`.
	if (ptr == NULL || heap_start == NULL || heap_size < 32) {
		fprintf(stderr, "free: invalid pointer\n");
		return;
	}

	char *p = (char *)ptr;
	char *h_start = (char *)heap_start;
	char *h_end = h_start + heap_size;

	if (p < h_start + 8 || p >= h_end) {
		fprintf(stderr, "free: invalid pointer\n");
		return;
	}

	size_t *cur = (size_t *)(p - 8);
	size_t raw = *cur;
	size_t sz = raw & ~(size_t)0xF;

	if (sz < 32 || (char *)cur + sz > h_end) {
		fprintf(stderr, "free: invalid pointer\n");
		return;
	}

	// TODO fix#2: Detect double free when allocated bit (`0x1`) is already 0.
	if ((raw & 0x1) == 0) {
		fprintf(stderr, "free: double free detected\n");
		return;
	}

	// TODO fix#2 & fix#3: Coalesce with free previous/next neighbors, unlink them first,
	// and insert the final merged free block into its small/large bin.
	if ((char *)cur > h_start) {
		size_t prev_footer = *(size_t *)((char *)cur - 8);
		size_t prev_sz = prev_footer & ~(size_t)0xF;
		if ((prev_footer & 0x1) == 0 && prev_sz >= 32 && (char *)cur - prev_sz >= h_start) {
			size_t *prev_hdr = (size_t *)((char *)cur - prev_sz);
			remove_free_f(prev_hdr);
			cur = prev_hdr;
			sz = sz + prev_sz;
		}
	}

	char *next_ptr = (char *)cur + sz;
	if (next_ptr + 32 <= h_end) {
		size_t *next_hdr = (size_t *)next_ptr;
		size_t next_raw = *next_hdr;
		size_t next_sz = next_raw & ~(size_t)0xF;
		if ((next_raw & 0x1) == 0 && next_sz >= 32 && next_ptr + next_sz <= h_end) {
			remove_free_f(next_hdr);
			sz = sz + next_sz;
		}
	}

	*cur = sz;
	*(size_t *)((char *)cur + sz - 8) = sz;
	insert_free_f(cur);
}

