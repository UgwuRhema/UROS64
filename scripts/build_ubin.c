#include <stdio.h>
#include <stdlib.h>

struct ubin_header_t
{
  /*address of the kernel API pointer table*/
  void *kernel_api_table;
  void *program_code_start;
};

int
main(int argc, char **argv)
{
  struct ubin_header_t head;
  char *filename;
  FILE *fd;
  if (argc < 2) {
    fprintf(stderr, "Needs a filename\n");
    return 1;
  }
  filename = argv[1];
  fd = fopen(filename, "wb");
  if (!fd) {
    fprintf(stderr, "could not open/create %s\n", filename);
    return 1;
  }
  /*create new header*/
  head.kernel_api_table = (void *)0x0;
  head.program_code_start = (void *)0x0;
  /*we want to write it to the top of the file*/
  fseek(fd, 0, SEEK_SET);
  fwrite(&head, sizeof(head), 1, fd);
  fclose(fd);
  return 0;
}
