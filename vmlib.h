/**
 * CSE 29: Intro to Computer Systems and Software Tools
 * Programming Assignment 4
 *
 * vmlib.h
 * This header file defines the *public* interface for our memory allocation
 * system.
 */

#ifndef VMLIB_H
#define VMLIB_H

#include <stddef.h>

int vminit(size_t sz);
void vmdestroy(void);

void *vmalloc(size_t size);
void vmfree(void *ptr);

#endif /* VMLIB_H */
