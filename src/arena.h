/*
 * arena.h 
 *
 * Scratchspace memory implementation
 * --------------------------------
 *
 * see arena.c for details
 *
 */
#ifndef ARENA_H
#define ARENA_H

#include "common.h"

void  arena_init(void);
void  arena_teardown(void);
void  arena_reset(void);
void* arena_alloc(size_t size);


#endif // ARENA_H