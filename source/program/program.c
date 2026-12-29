#include "program.h"


//*map the API table page at its fixed VA and fill it (call once, after
// vmm_init). programs read it at API_TABLE_VA, slot = index * 8*/
///void
//pi_table_init(void)
//
//   void **table = (void **)API_TABLE_VA;
//   if (vmm_map(API_TABLE_VA, API_TABLE_PHYS, PTE_WRITABLE) != 0)
//       panic();
//   memset(table, 0, PAGE_SIZE);
//   table[API_MAGIC_SLOT] = (void *)(uintptr_t)API_MAGIC;
//   table[API_VERSION_SLOT] = (void *)(uintptr_t)API_VERSION;
//   table[API_COUNT_SLOT] = (void *)(uintptr_t)API_FN_COUNT;
//   table[API_KPRINT] = (void *)kprint;
//   table[API_PUTCHAR] = (void *)kernel_print_character;
//   table[API_SLEEP] = (void *)sleep;
//   table[API_BEEP] = (void *)beep;
//
