/*
 * arena.c 
 *
 * Scratchspace memory implementation
 * --------------------------------
 *
 * Our algorithms require transient storage that can be reclaimed 
 * at the end of a respective processing pass. This file implements 
 * a very simple bump arena allocator with automatic memory management
 * and storage reclamation. 
 *
 * Arenas are allocated via R_alloc(), this ensures that the memory is
 * freed when control returns to R. If we run out of space in the
 * arena, we allocate a new, larger arena and place the new allocation
 * there. Only the last arena is tracked and used by the allocator. This 
 * can end up allocating more memory than strictly nessesary (up to 2-3x
 * more than needed in any processing pass), but that is not a problem in
 * practice considering out minimal processing needs (we are talking about 
 * kilobytes, not megabytes). And of course, all arenas are released when we
 * return to R. 
 *
 */
#include <assert.h>
#include <stdalign.h>

#include "arena.h"

static struct {
  char*  ptr;
  size_t available;
  size_t size;
} arena = { 0 };


void arena_init(void) {
  size_t size = 8192*alignof(max_align_t);

  arena.ptr       = R_alloc(size, 1);
  arena.available = size;
  arena.size      = size;
}

void arena_teardown(void) {
  arena.ptr       = NULL;
  arena.available = 0;
  arena.size      = 0;
}

void arena_reset(void) {
  assert(arena.size != 0);
  arena.available = arena.size;
}

static NOINLINE void arena_grow(size_t min_size) {
  assert(min_size > 0);
  assert(arena.size != 0);

  // compute the new arena size
  size_t size = arena.size;
  do {
    assert(size > 0 && size < SIZE_MAX/2);
    size = size*2;
  } while(size < min_size) ;

  // allocate the new arena 
  arena.ptr       = R_alloc(size, 1);
  arena.available = size;
  arena.size      = size;
}


// Allocate memory from the arena
void* arena_alloc(size_t size) {
  if (unlikely(size == 0 || size > arena.available)) {
    arena_grow(size);
  }

  // bump the available byte counter down by size and align 
  arena.available = (arena.available - size) & ~(alignof(max_align_t) - 1);
  return arena.ptr + arena.available;
}
