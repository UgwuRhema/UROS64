#include "physical-mm.h"

struct Arena_t
{
	unsigned long capacity;
	unsigned long arena_offset;
	unsigned char *buffer;
};

/*global arena, just like global heap*/
extern struct Arena_t global_arena;
extern void ArenaInit(struct Arena_t *);
extern void *ArenaAlloc(unsigned long);
extern void ArenaReset();
extern void AreanaDeinit(struct Arena_t *);
