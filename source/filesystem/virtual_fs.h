#ifndef VIRTUAL_FS_H
#define VIRTUAL_FS_H

#include "nothfs.h"

/*generic inode types, so callers do not have to know the on-disk format*/
#define VFS_FILE 0x01
#define VFS_DIR  0x02

struct vfs_file_t;
struct vfs_node_t;

struct vfs_ops_t
{
	int (*read)(struct vfs_file_t *, void *, uint64_t);
	struct vfs_node_t *(*create)(struct vfs_node_t *, const char *, uint16_t);
	/*find a file by name and return a new node if found*/
	struct vfs_node_t *(*lookup)(struct vfs_node_t *, const char *);
	int (*write)(struct vfs_file_t *, void *, uint64_t);	
	int (*delete)(struct vfs_node_t *, const char *);
};

/*generic inode*/
struct vfs_node_t
{
	/*give's away it knows info about nothfs*/
	char name[NOTHFS_NAME_LEN];
	uint64_t size;
	uint64_t parent_clus;
	struct vfs_ops_t *ops;
	uint16_t flags; /*file or directory*/
	void *fs_data; /*nothfs will store it's data here*/
};

/*represent an open file*/
struct vfs_file_t
{
	struct vfs_node_t *node;/*what file are we reading?*/
	uint64_t offset;
} __attribute__((packed));

/*important externs*/
extern struct vfs_node_t *vfs_root;
extern int vfs_init(void);
extern struct vfs_node_t *vfs_create_path(const char *, uint16_t);
extern int virtual_filesystem_open(const char *, struct vfs_file_t *);
extern struct vfs_node_t * virtual_filesystem_create(struct vfs_node_t *, const char *,
                                      uint16_t);
extern int virtual_filesystem_read(struct vfs_file_t *, void *, uint64_t);
extern void virtual_filesystem_close(struct vfs_file_t *);
extern int vfilesystem_delete(struct vfs_node_t *, const char *, int mode);

#endif
