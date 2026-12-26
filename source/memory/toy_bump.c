#include "toy_bump.h"
#include "kernel_heap.h"

struct Arena_t global_arena;

#define ARENA_SIZE 2048

void
ArenaInit(struct Arena_t *a)
{
    if (!a) return;
    a->arena_offset = 0;
    a->capacity = ARENA_SIZE;
    /*allocate a dummy pool on the heap*/
    a->buffer = (unsigned char *)kernel_heap_malloc(ARENA_SIZE);
    memset(a->buffer, '\0', ARENA_SIZE); /*zeroes memory*/
    return;
}

/*simple bump allocator*/
void *
ArenaAlloc(unsigned long size)
{
    void *ptr;
    unsigned long align = 8, aligned_size;
    if (size == 0) return (void *)0x0;
    aligned_size = (size + (align - 1)) & ~(align - 1);
    if (global_arena.arena_offset + aligned_size
        > ARENA_SIZE) return (void *)0x0;
    ptr = global_arena.buffer + global_arena.arena_offset;
    global_arena.arena_offset += aligned_size; 
    return ptr;
}

void
ArenaReset()
{
    global_arena.arena_offset = 0;
}

void
AreanaDeinit(struct Arena_t *a)
{
    if (!a) return;
    kernel_heap_free(a->buffer);
    a->arena_offset = 0;
}
