#ifndef NOTHFS_H
#define NOTHFS_H

#include <stdint.h>
#include "blockdev.h"

#define NOTHFS_MAGIC "NOTHFS\0"
#define NOTHFS_VOLUME_LBA 256 /*nothfs
superblock defailt logical block address*/

#define NOTHFS_DIRENT_SIZE 64
#define NOTHFS_NAME_LEN 38

#define NOTHFS_SECTOR_SIZE 512
/*number of sectors we scan at the start of a directory*/
#define NOTHFS_DIR_SECTORS 3

#define NOTHFS_ATTR_DIR (1 << 0)
#define NOTHFS_ATTR_CONTIG (1 << 1)
#define NOTHFS_ATTR_DELETED (1 << 2)

/*nothfs_dirent_t struct to represent a nothfs directory entry
 * which are either files or directories*/
struct nothfs_dirent_t
{
	uint16_t attr;/*FILE, DIR or DELETED*/
	uint8_t name[NOTHFS_NAME_LEN];
	uint64_t clus;/*starting sector, relative to volume start*/
	uint64_t size;/*file size in bytes*/
	uint64_t datetime;
} __attribute__((packed));

/*we match the exact one used in mkfs.nothfs*/
struct nothfs_superblock {
	uint8_t signature[8];
	uint32_t version;
	uint32_t sector_size;
	uint64_t total_sectors;
	uint64_t bitmap_start;/*rel to volume start*/
	uint64_t bitmap_sectors;
	uint64_t root_start;/*rel to volume start*/
	uint64_t unique_id;
	uint8_t reserved[512 - 56];/*padding*/
} __attribute__((packed));

/*tracker
 * we use this to track every bit of the nothfs disk
 * after it has been mounted*/
struct nothfs_mount_info_t {
	struct block_device *dev;
	uint64_t volume_start_lba;
	struct nothfs_superblock superblock;
};

extern uint8_t *nothfs_bitmap;

/*bitmap functions*/
#define nothfs_bitmap_set(map, sec) \
	do { \
		(map)[(sec) / 8] |= (uint8_t)(1U << ((sec) % 8)); \
	} while(0)

#define nothfs_bitmap_clear(map, sec) \
	do { \
		(map)[(sec) / 8] &= (uint8_t)~(1U << ((sec) % 8)); \
	} while(0)

#define nothfs_bitmap_test(map, sec) \
	(((map)[(sec) / 8] & (uint8_t)(1U << ((sec) % 8))) != 0)

extern uint64_t nothfs_alloc_sector(void);
extern void nothfs_free_sector(uint64_t sector);

enum ret_err
{
    N_OK = 0,
    N_ERR = 139,
    N_MALLOC_FAIL = 140,
    N_READ_FAIL = 141,
    N_WRITE_FAIL = 142,
    N_BAD_DEVICE = 143,
    N_BOUNDS_CHECK = 144,
};

extern void err_handle(int, const char *);

/*important pre-definitions*/
struct vfs_file_t;
struct vfs_node_t;
struct vfs_ops_t;

/*nothfs functions*/
extern struct nothfs_mount_info_t nothfs_root;

extern struct vfs_ops_t nothfs_ops;

/*mount the block device*/
extern int noth_filesystem_mount(struct block_device *);

/*test function*/
extern void noth_filesystem_test(void);

extern int nothfs_readdir(struct vfs_node_t *);/*less*/
extern int nothfs_readdir2(struct vfs_node_t *);/*more verbose*/

/*it's about time we create the noth_filesystem_create*/
extern struct vfs_node_t *noth_filesystem_create(struct vfs_node_t *, const char *, uint16_t);
/*for remv*/
extern int noth_filesystem_delete(struct vfs_node_t *, const char *);

/*add a size field for safety, yes*/
extern int noth_filesystem_write(struct vfs_file_t *, void *, uint64_t);

extern void fake_nothfs_dirent_test(int);
extern int noth_filesystem_read(struct vfs_file_t *, void *, uint64_t);
extern struct vfs_node_t *noth_filesystem_lookup(struct vfs_node_t *, const char *);
/*update a file's size in its on-disk dirent (and in-memory node)*/
extern int noth_filesystem_update_size(struct vfs_node_t *, uint64_t);

#endif
