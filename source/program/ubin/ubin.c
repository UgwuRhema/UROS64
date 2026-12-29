#include "ubin.h"
#include "../../VGA_funcs/VGA.h"
#include "../program.h"

/*this loads programs on the heap at a best-fit address
 * , that is not decent for programs and processes*/
int32_t
ubin_load_program(struct vfs_file_t *file)
{
    void *page;
  uint8_t *contents;
  struct ubin_header_t *hdr;
  int byts_rd; uint32_t ret;
  uint64_t s_off, code_loc, aligned_size, pages = 1;
    uint64_t prog_addr;
  if (!file || !file->node) return -1;
  if (file->node->size < sizeof(struct ubin_header_t)) return -1;
    /*align the size to that of a 4KiB page*/
    aligned_size = (file->node->size + (PAGE_SIZE - 1)) & ~(PAGE_SIZE - 1);
    if (aligned_size > PAGE_SIZE) pages++;
    for (int i = 0; i < pages; ++i) {
        prog_addr = PROG_BASE + i * PAGE_SIZE;
        page = pmm_alloc(); if (!page) panic();
        if (vmm_map(prog_addr, (uint64_t)page, PTE_WRITABLE) != 0) {
            panic();
        }
    }
    kernel_print_hexadecimal(prog_addr, WHITE);
  s_off = file->offset;
  file->offset = 0;
  byts_rd = virtual_filesystem_read(file, contents, file->node->size);
  if (byts_rd < 0) {
	/*virtual_filesystem_read() already reports the error via err_handle()*/
	kernel_heap_free(contents); contents = (void*)0x0;
	return -1;
  } else if (byts_rd == 0) {
	kernel_print_log_variable("ubin_loader: current file is empty\n", NOT_DONE);
	kernel_heap_free(contents);
	contents = (void*)0x0;
	return -1;
  } else if ((uint64_t)byts_rd != file->node->size) {
	kernel_print_log_variable("ubin_loader: short read for %s (%u of %lu bytes)\n",
	                          NOT_DONE, file->node->name,
	                          (unsigned int)byts_rd, file->node->size);
	kernel_heap_free(contents);
	contents = (void*)0x0;
	return -1;
  }
  hdr = (struct ubin_header_t *)contents;
  if (!UBIN_VALIDATE(hdr->magic)) {
	kernel_print_log_variable("ubin_loader: unknown file format for %s"
							  ", file not in ubin format", NOT_DONE,
							 file->node->name);
	kernel_heap_free(contents);
	contents = (void*)0x0;
	return -1;
  }
  if ((uint64_t)hdr->header_size + hdr->code_size != file->node->size) {
      kernel_print_log_variable("ubin_loader: size validation failed",
                                NOT_DONE);
      kernel_heap_free(contents);
      contents = (void*)0x0;
      return -1;
  }
  if (hdr->machine != m_X86_64) {
      kernel_print_log_variable("ubin_loader: unknown machine instructions "
                                ", not x86-64", NOT_DONE);
      kernel_heap_free(contents);
      contents = (void*)0x0;
      return -1;
  }
  /*since zero flags, no need to check it!*/
  /*call the entry point of the program*/
  code_loc = (uint64_t)(contents + hdr->header_size + hdr->entry_offset);
  int32_t (*entry)(void) =
      (int32_t (*)(void))(code_loc);
  ret = entry();
  /*we would've used inline asm call functions*/
  //__asm__ volatile ("call *%1":"=a"(ret):"r"(code_loc):"some saved regs");
  /*else it was in ubin format*/
  kernel_heap_free(contents);
  contents = (void*)0x0;
  file->offset = s_off;
  return ret; /*success (FOR NOW!)*/
}
