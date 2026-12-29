#ifndef PROG_H
#define PROG_H

#include "../memory/virtual-mm.h"

#define PROG_BASE (VMM_BASE + 0x01000000ULL)
#define PROG_END (VMM_BASE + 0x10000000ULL) /*heap start address*/

#define MAX_PROGS 64

enum p_state
{
    FREE = 0,
    LOADING, LOADED
};

struct prog_record
{
    enum p_state state;
    uint64_t base_va;
    uint64_t page_count;
    uint64_t file_size;
};

extern struct prog_record records[MAX_PROGS];

//extern void (*api_ptr_table[])(void *);

#endif /*PROG_H*/
