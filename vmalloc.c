#include "vm.h"
#include "vmlib.h"
#include <inttypes.h>
#include <stdlib.h>

void* align_me16(void* ptr) {
     // TODO: Implement align_me16 in this function body
    unsigned long i = (unsigned long)(uintptr_t)ptr;
    return (void*)(uintptr_t)(((i + 15) & ~(uintptr_t)0xF));
    

}

void *vmalloc(size_t size)
{
	if((int)(uintptr_t)size == 0 || size >= heap_size)
		return NULL;
    uintptr_t minspace = (uintptr_t)align_me16((void*)(uintptr_t)(size+16));
	size_t *start = (size_t *)heap_start;
	unsigned long counter = 0;
	uintptr_t nxt;
	while(counter <= (unsigned long)heap_size && ((*start & 0x1) == 0x1) && ((*start & ~0xF) > minspace)){
		nxt = *(start);	
		//tenp fix for first fit
		start = (size_t *)((char*)start + nxt);
		
		counter += nxt;
	}

	if(counter <= (unsigned long) heap_size){
		unsigned long old = *start;
		*start = (size_t)minspace;
		if(start != heap_start && ((*((char*)start - 8) & 0x1) == 0x1))
			*start = (size_t)(*start | 0x2);
		*((char*)start + minspace-8) = (size_t)(minspace);
		if(old  >= 2 * minspace){

			*((char*)start + minspace) = (size_t)(old - minspace) & 0x2;
			*((char*)start + old - 8) = (size_t)(old - minspace);
		}
		return start;
	}
	return NULL;
}
