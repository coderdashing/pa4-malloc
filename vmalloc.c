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
	if(heap_size < 16 || heap_start == NULL || size == 0 ||(size_t) size > (size_t)(heap_size-16))
		return NULL;
    uintptr_t minspace = (uintptr_t)align_me16((void*)(uintptr_t)(size+16));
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
		if(start != heap_start && ((*(size_t*)((char*)start - (*(size_t*)(start) ~0xF)) & 0x1) != 0x1))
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
	return NULL;
}
