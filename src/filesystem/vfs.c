#include "vfs.h"
#include "../memory/heap.h"
#include "nothfs.h"

struct vfs_node_t *vfs_root = NULL;
/*VirtualFile System initialization function*/
int vfs_init(void)
{
    vfs_root = (struct vfs_node_t *)kernel_heap_malloc(sizeof(struct vfs_node_t));
    if (!vfs_root)
        return 1;
    /*kernel_heap_malloc does not zero memory, so initialise every field we rely on*/
    vfs_root->flags = VFS_DIR;/*root is a directory inode*/
    vfs_root->size = 0;
    vfs_root->ops = &nothfs_ops;
    /*root_start is volume-relative; NothFS converts it when reading*/
    vfs_root->fs_data = (void *)(uintptr_t)nothfs_root.superblock.root_start;
    return 0;
}

struct vfs_node_t *
vfs_create_path(const char *path, uint16_t flags)
{

}

/*open a vfs_file*/
int
vfs_open(const char *path, struct vfs_file_t *file)
{
	if (!vfs_root || !vfs_root->ops || !vfs_root->ops->lookup || !path || !file)
		return -1;
	struct vfs_node_t *found = vfs_root;
	const char *ptr = path;
	while (*ptr)
	{
		while (*ptr == '/')
			ptr++;
		if (!*ptr) /*path ended in '/'*/
			break;
		/*find the end of this component*/
		const char *end = ptr;
		while (*end && *end != '/')
			end++;
		char component[NOTHFS_NAME_LEN];/*max filename size*/
		size_t len = (size_t)(end - ptr);
		if (len >= NOTHFS_NAME_LEN)/*not a valid nothfs filename, too long!*/
			return -1;
		if (found->flags != VFS_DIR) /*if the current is not a directory...trying to
		descend into a file!! Not normal behaviour*/
			return -1;
		memcpy(component, ptr, len);/*copy the current component string*/
		component[len] = '\0';/*null terminate the string*/
		struct vfs_node_t *next = found->ops->lookup(found, component);/*look the current component up*/
		if (!next) {
			/*release an intermediate directory node before bailing out*/
			if (found != vfs_root)
				kernel_heap_free(found);
			return -1;/*doesn't exist*/
		}
		/*lookup() hands back a brand new node; drop the intermediate one so
		 *deep paths don't leak every directory component*/
		if (found != vfs_root && next != found)
			kernel_heap_free(found);
		found = next;
		ptr = end;
	}
	file->node = found;
	file->offset = 0;/*fresh file starts at offset 0*/
	return 0;
}

/*virtual filesystem create function to create a new file/dir*/
struct vfs_node_t *
vfs_create(struct vfs_node_t *parent,
           const char *name,
           uint16_t flags)
{
    return parent->ops->create(parent, name, flags);
}

/*returns bytes read, 0 at EOF, -1 on error*/
int
vfs_read(struct vfs_file_t *file, void *buffer, uint64_t size)
{
	if (!file || !file->node || !file->node->ops ||
	    !file->node->ops->read || !buffer)
		return -1;
	/*fix?*/
	if (file->node->flags == VFS_DIR) return -1;
	return file->node->ops->read(file, buffer, size);/*dispatch to the filesystem*/
}

void
vfs_close(struct vfs_file_t *file)
{
	if (!file || !file->node)
		return;
	/*vfs_root is a single long-lived node owned by the VFS, not a lookup result*/
	if (file->node != vfs_root)
		kernel_heap_free((void *)file->node);/*free the inode lookup created*/
	file->node = NULL;
	/*we'll worry about reference count later*/
}
