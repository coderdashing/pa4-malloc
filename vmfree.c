#include "vm.h"
#include "vmlib.h"
#include <inttypes.h>
#include <stdlib.h>
#include <stdio.h>
void vmfree(void *ptr)
{
	//checks if heap pointer does not exist or heap is empty or parameter is null or parameter is out of bounds
	if(heap_start == NULL || heap_size == 0 || ptr == NULL || ptr < heap_start || ptr >(char*) heap_start + heap_size){
		fprintf(stderr, "free: invalid pointer\n");
		return;
	}
	size_t *cur = (size_t*)((char*)ptr-8);
	while((int)((unsigned long)*cur & 0x2) == 0 && cur != heap_start){
		
		*(size_t*)cur = (*(size_t*)cur & ~0x1);
		*(size_t*)((char*)cur+(*(size_t*)cur & ~0xF) - 8) = *(size_t*)cur; 
		cur = (size_t*)((char*)cur - *(size_t*)((char*)cur - 8));
		
	}
	cur = (size_t*)((char*)ptr-8);
	while((int)((unsigned long)*cur & 0x2) == 0 && cur != (char*)heap_start+heap_size){
		
		*(size_t*)cur = (*(size_t*)cur & ~0x1);
		*(size_t*)((char*)cur+(*(size_t*)cur & ~0xF) - 8) = *(size_t*)cur; 
		cur = (size_t*)((char*)cur + *(size_t*)((char*)cur - 8));
	}	
}
