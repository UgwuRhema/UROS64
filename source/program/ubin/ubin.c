#include "ubin.h"
#include "../../VGA_funcs/mode_13h/mode_13h.h"
#include "../../VGA_funcs/VGA.h"
#include "../program.h"
#include "../../devices/sound/sound.h" /*beep() + handlers.h (sleep())*/
#include <stdint.h>

struct prog_record records[MAX_PROGS];

/*map the API table page at its fixed VA and fill it (call once, maybe after
  vmm_init), programs read it at API_TABLE_VA, slot = index * 8*/
void
api_table_init(void)
{
    void **table = (void **)API_TABLE_VA;
    if (vmm_map(API_TABLE_VA, API_TABLE_PHYS, PTE_WRITABLE) != 0)
        panic();
    memset(table, 0, PAGE_SIZE);
    table[API_MAGIC_SLOT] = (void *)(uintptr_t)API_MAGIC;
    table[API_VERSION_SLOT] = (void *)(uintptr_t)API_VERSION;
    table[API_COUNT_SLOT] = (void *)(uintptr_t)API_FN_COUNT;
    table[API_KPRINT] = (void *)_print;
    table[API_PUTCHAR] = (void *)_put_char;
    table[API_SLEEP] = (void *)sleep;
    table[API_BEEP] = (void *)beep;
}

/*unmap and free every page in a record, then mark it free*/
static void
ubin_unload_slot(int slot)
{
    for (uint64_t p = 0; p < records[slot].page_count; ++p) {
        uint64_t va = records[slot].base_va + p * PAGE_SIZE;
        uint64_t phys = vmm_translate(va); /*before unmapping!*/
        vmm_unmap(va);
        if (phys)
            pmm_free((void *)phys);
    }
    records[slot].state = FREE;
}

/*this loads programs on the heap at a best-fit address
 * , that is not decent for programs and processes*/
int32_t
ubin_load_program(struct vfs_file_t *file)
{
    void *page; struct ubin_header_t *hdr;
    int slot = -1, byts_rd;
    uint64_t prog_vaddr, aligned_size, pages = 1;
    uint64_t s_off, code_loc; uint8_t *conts; /*contents*/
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
    conts = (uint8_t *)records[slot].base_va;
    memset(conts, 0, aligned_size); /*frames come back dirty*/
    s_off = file->offset;
    file->offset = 0;
    byts_rd = virtual_filesystem_read(file, conts, file->node->size);
    if (byts_rd < 0 || (uint64_t)byts_rd != file->node->size) {
        _print_log_variable("ubin_loader: couldn't read binary contents of %s",
                                  NOT_DONE, file->node->name);
        goto fail;
    }
    hdr = (struct ubin_header_t *)conts;
    if (!UBIN_VALIDATE(hdr->magic)) {
        _print_log_variable("ubin_loader: unknown file format, not ubin",
                                  NOT_DONE);
        goto fail;
    }
    if (hdr->header_size + hdr->code_size != file->node->size) {
        _print_log_variable("ubin_loader: size validation of ubin failed",
                                  NOT_DONE);
        goto fail;
    }
    if (hdr->machine != m_X86_64) {
        _print_log_variable("ubin_loader: unknown machine type",
                                  NOT_DONE);
        goto fail;
    }
    if (hdr->header_size < sizeof(struct ubin_header_t)
        || hdr->entry_offset >= hdr->code_size) {
        _print_log_variable("ubin_loader: entry point out of bounds",
                                  NOT_DONE);
        goto fail;
    }
    records[slot].state = LOADED;
    code_loc = (uint64_t)(conts + hdr->header_size + hdr->entry_offset);
    int (*entry)(void) =
        (int (*)(void))(code_loc);
    int32_t prog_ret = entry();
    ubin_unload_slot(slot);
    file->offset = s_off;
    return prog_ret;
fail:
    ubin_unload_slot(slot);
    file->offset = s_off;
    return -1;
}
