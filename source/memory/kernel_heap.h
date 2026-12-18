#ifndef KERNEL_HEAP_H
#define KERNEL_HEAP_H

#include "virtual-mm.h"
#include "physical-mm.h"
#include "../functions/functions.h"

#define HEAP_START_ADDR (VMM_BASE + 0x10000000ULL) /* 256MB above base */
#define HEAP_MAGIC 0xDEADBEEF /*just a magic number*/

/* the header struct */
struct header_t
{
	uint64_t size;/*size of current block*/
	int is_free;
	struct header_t *next;
	uint32_t magic; /* this would be used for memory corruption detection */
};

/*initializes the kernel heap*/
extern void kernel_heap_initialize(uint64_t);
/*kernel heap allocator*/
extern void *kernel_heap_malloc(uint64_t);
/*kernel heap deallocator*/
extern void kernel_heap_free(void *);
/*kernel heap test function*/
extern void heap_walk(void);

/*snapshot of the heap, used by sysinfo*/
struct kernel_heap_usage_t
{
	uint64_t mapped_bytes; /*virtual space currently mapped for the heap*/
	uint64_t free_bytes; /*sum of free block payloads*/
	uint64_t used_bytes; /*sum of allocated block payloads*/
	uint64_t free_blocks;
	uint64_t used_blocks;
};

/*fill usage with the current heap state*/
extern void kernel_heap_get_usage(struct kernel_heap_usage_t *usage);

#endif /* KERNEL_HEAP_H */
