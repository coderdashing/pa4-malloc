#include "vm.h"
#include "vmlib.h"
#include <inttypes.h>
#include <stdlib.h>
#include <stdio.h>
void vmfree(void *ptr)
{
	if(heap_start == NULL || heap_size == 0 || ptr == NULL || ptr < heap_start || ptr > heap_start + heap_size){
		fprintf(stderr, "free: invalid pointer\n");
		return;
	}
	size_t *cur = (size_t*)ptr;
	while((int)((unsigned long)*cur & 0x2) == 0 && cur != heap_start){
		
		cur = (size_t*)(*(size_t*)cur & ~0x1);
		((char*)cur+(*(size_t*)cur & ~0xF) - 8) = *(size_t*)cur; 
		cur = (size_t*)((char*)cur - *(size_t*)(cur - 8));
	}
}
