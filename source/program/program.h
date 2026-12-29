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

/*kernel API table, fixed VA below the program region, backed by the
  physical 0x7000 page (dead boot-sector page, reserved by pmm_init)*/
#define API_TABLE_VA (VMM_BASE + 0x00800000ULL)
#define API_TABLE_PHYS 0x7000ULL
#define API_MAGIC 0x49504155ULL /*"UAPI" little-endian*/
#define API_VERSION 1ULL

/*slot indexes, append only*/
enum api_slot
{
    API_MAGIC_SLOT = 0,
    API_VERSION_SLOT,
    API_COUNT_SLOT, /*number of function slots following the header*/
    API_KPRINT,
    API_PUTCHAR,
    API_SLEEP,
    API_BEEP,
    API_FN_COUNT /*total function slots*/
};

extern void api_table_init(void);

#endif /*PROG_H*/
