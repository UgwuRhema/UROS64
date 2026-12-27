#include "../../memory/kernel_heap.h"
#include "../../filesystem/virtual_fs.h"

#define UBIN_VALIDATE(bytes) \
  (bytes[0] == 0xa9 && bytes[1] == 'U' \
  && bytes[2] == 'C' && bytes[3] == '\0')

struct ubin_binary_t;
int32_t ubin_load_program(struct vfs_file_t *);

enum machine
{
	m_X86_32, m_X86_64,
	m_ARM64, m_M68K
};

/*this is an unrestricted binary header*/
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

