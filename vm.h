/**
 * CSE 29: Intro to Computer Systems and Software Tools
 * Programming Assignment 4
 *
 * vm.h
 * This header file defines the *private* interface for our memory allocation
 * system.
 */

#ifndef VM_H
#define VM_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

/* Undefine memory allocation functions in stdlib.h */
#define malloc(x) NULL
#define calloc(x) NULL
#define realloc(x) NULL
#define reallocarray(x) NULL

extern void *heap_start;
extern size_t heap_size;

#endif /* VM_H */
