#ifndef PROG_H
#define PROG_H

#include "../memory/virtual-mm.h"

#define PROG_BASE (VMM_BASE + 0x01000000ULL)
#define PROG_END (VMM_BASE + 0x10000000ULL) /*heap start address*/

extern void (*api_ptr_table[])(void *);

#endif /*PROG_H*/
