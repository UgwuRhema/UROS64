#include "ubin.h"
#include "../../VGA_funcs/VGA.h"

int32_t
ubin_load_program(struct vfs_file_t *file)
{
  uint8_t *contents;
  struct ubin_header_t *hdr;
  int byts_rd;
  uint64_t s_off;
  if (!file || !file->node) return -1;
  if (file->node->size < sizeof(struct ubin_header_t)) return -1;
  contents = (uint8_t *)kernel_heap_malloc(file->node->size);
  if (!contents) {
	kprint("ubin_loader: couldn't allocate memory\n", PURPLE);
	return -1;
  }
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
  /*else it was in ubin format*/
  kprint("FILE IS A U-BINARY!!\n", GREEN);
  kernel_heap_free(contents);
  contents = (void*)0x0;
  file->offset = s_off;
  return 0; /*success (FOR NOW!)*/
}
