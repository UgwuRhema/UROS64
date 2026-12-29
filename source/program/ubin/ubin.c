#include "ubin.h"
#include "../../VGA_funcs/VGA.h"
#include "../program.h"
#include <stdint.h>

struct prog_record records[MAX_PROGS];

/*this loads programs on the heap at a best-fit address
 * , that is not decent for programs and processes*/
int32_t
ubin_load_program(struct vfs_file_t *file)
{
    void *page;
    int slot = -1;
    uint64_t prog_vaddr, aligned_size, pages = 1;
    if (!file || !file->node) return -1;
    /*size must be aligned to a physical page*/
    if (file->node->size < sizeof(struct ubin_header_t)) return -1;
    if (file->node->size > UINT64_MAX - (PAGE_SIZE - 1)) return -1;
    aligned_size = (file->node->size + (PAGE_SIZE - 1)) & ~(PAGE_SIZE - 1);
    if (aligned_size > PROG_END - PROG_BASE) return -1;
    if (aligned_size > PAGE_SIZE)
        pages = pages + ((aligned_size - PAGE_SIZE) / PAGE_SIZE);
    for (int i = 0; i < MAX_PROGS; ++i) {
       if (records[i].state == FREE) {
            slot = i;
            break;
        }
    }
    if (slot < 0) /*there were no free records*/
        return -1;
    /*bump candidate: end of the highest occupied extent (PROG_BASE if none);
      slot is still FREE here, so the search ignores it*/
    uint64_t candidate = PROG_BASE;
    for (int i = 0; i < MAX_PROGS; ++i) {
        if (records[i].state != FREE) {
            uint64_t end = records[i].base_va
                         + records[i].page_count * PAGE_SIZE;
            if (end > candidate)
                candidate = end;
        }
    }
    if (candidate > PROG_END - aligned_size)
        return -1; /*no room left in the program region*/
    records[slot].state = LOADING; /*change it's state to loading*/
    records[slot].page_count = pages;
    records[slot].file_size = file->node->size;
    records[slot].base_va = candidate;
    for (uint64_t p = 0; p < pages; ++p)
    {
        prog_vaddr = records[slot].base_va + p * PAGE_SIZE;
        page = pmm_alloc();
        if (!page) {
            panic();
        }
        if (vmm_map(prog_vaddr, (uint64_t)page, PTE_WRITABLE) != 0) {
            pmm_free(page);
            panic();
        }
    }
    records[slot].state = LOADED;
    return 0;
}
