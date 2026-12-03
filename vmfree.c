#include "vm.h"
#include "vmlib.h"
#include <inttypes.h>
#include <stdlib.h>
#include <stdio.h>
void vmfree(void *ptr)
{
	if(heap_start == NULL || heap_size == 0 || ptr == NULL){
		fprintf(stderr, "free: invalid pointer\n");
		return;
	}
	size_t *cur = (size_t*)ptr;
	while((int)((unsigned long)*cur & 0x2) == 0 && cur != heap_start){
		cur = (size_t*)((unsigned long)*cur & ~0x2);
		cur = (size_t*)((char*)cur - (unsigned long)*(cur - 8));
	}
}
