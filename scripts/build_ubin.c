#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum machine
{
  m_X86_32, m_X86_64,
  m_ARM64, m_M68K
};

/*unrestricted binaries header*/
struct ubin_header_t
{
  uint8_t magic[4];
  uint16_t version;
  uint16_t header_size;
  uint32_t machine;
  uint32_t flags;
  uint64_t entry_offset;
  uint64_t code_size;
};

#define ERR return 139

uint64_t get_file_size(FILE *);
uint8_t *get_file_bytes(FILE *);

int
main(int argc, char **argv)
{
  uint8_t *code_bytes;
  char *in_fn, *out_fn;
  FILE *in, *out;
  struct ubin_header_t h;
  if (argc < 3) {
    fprintf(stderr, "needs code input and output\n");
    fprintf(stderr, "code input is the flat binary and output"
	    "is your preferred output file\n");
    ERR;
  }
  h.magic[0] = 0xa9;
  memcpy(h.magic + 1, "UC\000", 3);
  h.entry_offset = 0;
  h.machine = m_X86_64;
  h.header_size = (uint16_t)sizeof(struct ubin_header_t); /*for now*/
  h.flags = 0; /*don't know any flags*/
  h.version = 1;
  in_fn = argv[1]; out_fn = argv[2];
  /*so the input file contains binary code*/
  in = fopen(in_fn, "rb");
  if (!in) {
      fprintf(stderr, "binary %s not found\n", in_fn);
      ERR;
  }
  h.code_size = get_file_size(in);
  code_bytes = get_file_bytes(in);
  fclose(in);
  /*now that we have metadata and even the bytes of the code file
   we can now write them combined to the output file*/
  out = fopen(out_fn, "wb");
  if (!out) {
    fprintf(stderr, "failed to create %s\n", out_fn);
    free(code_bytes);
    code_bytes = (void*)0x0;
    ERR;
  }

  fwrite(&h, sizeof(h), 1, out); /*write the header*/

  fwrite(code_bytes, 1, h.code_size, out); /*then write the data/code*/
  fseek(out, 0, SEEK_SET);
  fclose(out);
  free(code_bytes);
  code_bytes = (void*)0x0;
  return 0;
}


uint64_t
get_file_size(FILE *stream)
{
  uint64_t ret;
  if (!stream) return UINT64_MAX;
  fseek(stream, 0, SEEK_END); /*offset is now at the bottom*/
  ret = ftell(stream);
  fseek(stream, 0, SEEK_SET); /*reset offset*/
  return ret;
}

uint8_t *
get_file_bytes(FILE *stream)
{
  uint8_t *bytes;
  uint64_t size;
  if (!stream) return;
  size = get_file_size(stream);
  bytes = malloc(size);
  if (!bytes)
    return (void*)0x0;
  /*read bytes*/
  fread(bytes, 1, size, stream);
  return bytes;
}
