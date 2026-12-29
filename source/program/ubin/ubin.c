#include "ubin.h"
#include "../../VGA_funcs/VGA.h"
#include "../program.h"
#include <stdint.h>

/*this loads programs on the heap at a best-fit address
 * , that is not decent for programs and processes*/
int32_t
ubin_load_program(struct vfs_file_t *file)
{
    void *page;
    uint64_t prog_vaddr, aligned_size, pages = 1;
    if (!file || !file->node) return -1;
    /*size must be aligned to a physical page*/
    if (file->node->size < sizeof(struct ubin_header_t)) return -1;
    if (file->node->size > UINT64_MAX - (PAGE_SIZE - 1)) return -1;
    aligned_size = (file->node->size + (PAGE_SIZE - 1)) & ~(PAGE_SIZE - 1);
    if (aligned_size > PROG_END - PROG_BASE) return -1;
    if (aligned_size > PAGE_SIZE)
        pages = pages + ((aligned_size - PAGE_SIZE) / PAGE_SIZE);
    for (uint64_t p = 0; p < pages; ++p)
    {
        prog_vaddr = PROG_BASE + p * PAGE_SIZE;
        page = pmm_alloc();
        if (!page) {
            panic();
        }
        if (vmm_map(prog_vaddr, (uint64_t)page, PTE_WRITABLE) != 0) {
            pmm_free(page);
            panic();
        }
    }
    return 0;
}
