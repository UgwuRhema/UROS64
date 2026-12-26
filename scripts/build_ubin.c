#include <stdio.h>
#include <stdlib.h>

#define NM_LEN 38 /*since nothfs files can only have 37 characters*/
enum machine
{
  m_X86 = 0, m_ARM64, m_M68K
};

struct ubin_header_t
{
  /*address of the kernel API pointer table*/
  unsigned char magic[3];
  unsigned short version;
  unsigned short header_size;
  unsigned int machine;
  unsigned int flags;
  unsigned long entry_offset;
  unsigned long code_size;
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
  memcpy(head.magic, "UC\000", 3);
  head.version = 1;
  head.header_size = sizeof(struct ubin_header_t);
  head.machine = m_X86;
  head.entry_offset = 0;
  head.flags = 0;
  head.code_size = 0;
  /*we want to write it to the top of the file*/
  fseek(fd, 0, SEEK_SET);
  fwrite(&head, sizeof(head), 1, fd);
  fclose(fd);
  return 0;
}
