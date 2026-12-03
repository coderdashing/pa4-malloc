#include "vm.h"
#include "vmlib.h"
#include <inttypes.h>
#include <stdlib.h>

void* align_me16(void* ptr) {
     // TODO: Implement align_me16 in this function body
    unsigned long i = (unsigned long)(uintptr_t)ptr;
    if((int)(i & 0xF) == 0)
        return ptr;
	// MODIFIED
	if((i & 0xF) == 0)
		return (void*)(uintptr_t)i;
    return (void*)(uintptr_t)(((i >> 4)+1) << 4);
    

}

void *vmalloc(size_t size)
{
    unsigned long minspace = (unsigned long)(uintptr_t)align_me16((void*)((uintptr_t)size+16));
	size_t *start = (size_t *)heap_start;
	unsigned long counter = 0;
	unsigned long nxt;
	while(counter < (unsigned long)heap_size && (((unsigned long)(uintptr_t)(start) & 0x1) == 0x1) && (((unsigned long)(uintptr_t)start & ~0xF) > minspace)){
		nxt = (uintptr_t)(start);	
		start = (size_t *)((char*)start + minspace);
		counter += minspace;
	}
	if(counter < (unsigned long) heap_size){
		*start = minspace;
		if(start != heap_start && (((unsigned long)(uintptr_t)((char*)start - 8) & 0x1) == 0x1))
			*start = (size_t)(uintptr_t)((unsigned long)(uintptr_t)start | 0x2);
		*(start + minspace) = (size_t)(minspace);
		return start;
	}
	return NULL;
}
