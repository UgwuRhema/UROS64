#include "nothfs.h"
#include "../functions/functions.h"
#include "../VGA_funcs/VGA.h"
#include "blockdev.h"
#include "ata_drv.h"
#include "../memory/kernel_heap.h"
#include <stdint.h>
#include "virtual_fs.h"

struct nothfs_mount_info_t nothfs_root;
struct vfs_ops_t nothfs_ops = {
	.lookup = &noth_filesystem_lookup,
	.read = &noth_filesystem_read,
    .create = &noth_filesystem_create,
	.write = &noth_filesystem_write,
	.delete = &noth_filesystem_delete,
};

_Static_assert(sizeof(struct nothfs_superblock) <= 512,
               "nothfs superblock must fit in one sector");
_Static_assert(sizeof(struct nothfs_dirent_t) == NOTHFS_DIRENT_SIZE,
               "nothfs dirent size must match NOTHFS_DIRENT_SIZE");

uint8_t *nothfs_bitmap;
/*size of the allocation backing nothfs_bitmap, so a remount can reuse it*/
static uint64_t nothfs_bitmap_size = 0;

void
err_handle(int err, const char *str)
{
	switch (err) 
	{
		case -N_OK:
			break;
		case -N_BAD_DEVICE:
			kernel_print_log_variable("%s: bad io/block device", NOT_DONE, str);
			break;
		case -N_ERR:
			kernel_print_log_variable("%s: encountered error, something went wrong", NOT_DONE, str);
			break;
		case -N_MALLOC_FAIL:
			kernel_print_log_variable("%s: failed to allocate memory", NOT_DONE, str);
			break;
		case -N_BOUNDS_CHECK:
			kernel_print_log_variable("%s: bounds breached", NOT_DONE, str);
			break;
		case -N_WRITE_FAIL:
			kernel_print_log_variable("%s: block device write failure", NOT_DONE, str);
			break;
		case -N_READ_FAIL:
			kernel_print_log_variable("%s: block device read failure", NOT_DONE, str);
			break;
		default:
			kernel_print_log_variable("unknow error", NOT_DONE);
			break;
	}
	return;
}

int /*N_OK (0) on success, -N_* (negative enum ret_err) on failure*/
noth_filesystem_mount(struct block_device *dev)
{
	if (!dev)
		return -N_BAD_DEVICE;
	struct nothfs_superblock sb;
	/*since the superblock was written to LBA256*/
	if (dev->read(dev, NOTHFS_VOLUME_LBA, 1, (uint8_t *)&sb) != 0)
		return -N_READ_FAIL;
    if (sb.sector_size != 512) return -N_BOUNDS_CHECK; //unsupported
	if (strcmp((char *)sb.signature, "NOTHFS") != 0)
		return -N_ERR;
	/*the bitmap size is dictated by the on-disk superblock*/
	uint64_t bitmap_size = (uint64_t)dev->sector_size * sb.bitmap_sectors;
	if (bitmap_size == 0)
		return -N_BOUNDS_CHECK;
	nothfs_root.dev = dev;
	nothfs_root.volume_start_lba = NOTHFS_VOLUME_LBA;/*every NothFS address is relative to this*/
	nothfs_root.superblock = sb;
    /*reuse the bitmap if we already have one big enough; 'mnt' must not
     *allocate a fresh bitmap on every mount*/
	uint8_t *buf = nothfs_bitmap;
	int allocated = 0;
	if (!buf || nothfs_bitmap_size < bitmap_size) {
		buf = (uint8_t *)kernel_heap_malloc(bitmap_size);
		if (!buf)
			return -N_MALLOC_FAIL;
		memset(buf, 0, bitmap_size);
		allocated = 1;
	}
	if (dev->read(dev, NOTHFS_VOLUME_LBA + sb.bitmap_start, sb.bitmap_sectors, buf) != 0)
	{
		kernel_print_log_variable("(NOTHFS)Failed to read bitmap from LBA %d\n", NOT_DONE,
				NOTHFS_DIR_SECTORS + sb.bitmap_start);
		/*only free a buffer we just allocated; a reused bitmap stays valid*/
		if (allocated)
			kernel_heap_free(buf);
		return -N_READ_FAIL;
	}
	if (allocated) {
		/*the old bitmap, if any, was too small*/
		if (nothfs_bitmap)
			kernel_heap_free(nothfs_bitmap);
		nothfs_bitmap = buf;
		nothfs_bitmap_size = bitmap_size;
	}
	return N_OK;/*success*/
}

/*returns bytes written on success, -N_* on error*/
/*writes one sector of the file, starting at file->offset*/
int
noth_filesystem_write(struct vfs_file_t *file, void *buffer, uint64_t size)
{
	if (!file || !file->node || !buffer || size == 0)
		return -N_ERR;
	if (file->node->flags != VFS_FILE)
	{
		kernel_print_log_variable("noth_filesystem_write: not a file", NOT_DONE);
		return -N_ERR;
	}
	if (!nothfs_root.dev)
		return -N_BAD_DEVICE;
	/*the node's cluster must be a real data cluster,0  is the superblock
	 *and UINT64_MAX is what the allocator returns when the disk is full*/
	uint64_t clus = (uint64_t)(uintptr_t)file->node->fs_data;
	if (clus == 0 || clus == UINT64_MAX)
		return -N_BOUNDS_CHECK;
	uint32_t sec_size = nothfs_root.superblock.sector_size;
	if (sec_size == 0)
		sec_size = NOTHFS_SECTOR_SIZE;
	if (size > sec_size)
	{
		kernel_print_log_variable("too large text, can only write %d bytes", NOT_DONE, sec_size);
		return -N_BOUNDS_CHECK;
	}
	/*only the first sector is supported for now, and one write may not
	 *cross a sector boundary (that would need a loop)*/
	uint64_t byte_offset = file->offset % sec_size;
	if (file->offset / sec_size != 0 || byte_offset + size > sec_size)
	{
		kernel_print_log_variable("noth_filesystem_write: write out of range", NOT_DONE);
		return -N_BOUNDS_CHECK;
	}
	uint64_t lba = nothfs_root.volume_start_lba + clus;
	/*bounded NUL terminated copy of the node name: the name field is not
	 *guaranteed to be terminated (create uses a plain memcpy), and
	 *string_compare_count() walks s1 until a NUL*/
	char node_name[NOTHFS_NAME_LEN];
	memset(node_name, 0, sizeof(node_name));
	memcpy(node_name, file->node->name, NOTHFS_NAME_LEN - 1);
	/*find the dirent before touching the disk: if it is missing there is
	 *no point writing data no directory entry would describe*/
	uint64_t p_clus = file->node->parent_clus;
	if (p_clus == 0 || p_clus == UINT64_MAX)
		return -N_BOUNDS_CHECK;
	uint64_t file_dirent_lba = nothfs_root.volume_start_lba + p_clus;
	uint8_t *buf = kernel_heap_malloc(NOTHFS_DIR_SECTORS * sec_size);
	if (!buf)
		return -N_MALLOC_FAIL;
	if (nothfs_root.dev->read(nothfs_root.dev, file_dirent_lba,
				NOTHFS_DIR_SECTORS, buf) != 0)
	{
		kernel_print_log_variable("noth_write: failed to read file's parent directory", NOT_DONE);
		kernel_heap_free(buf);
		return -N_READ_FAIL;
	}
	struct nothfs_dirent_t *pdir = (struct nothfs_dirent_t *)buf;
	int slot = -1;
	for (int i = 0; i < (int)((NOTHFS_DIR_SECTORS * sec_size) / sizeof(struct nothfs_dirent_t)); ++i)
	{
		if (pdir[i].attr == 0)
			continue;
		if (pdir[i].attr & NOTHFS_ATTR_DELETED)
			continue;
		if (pdir[i].attr & NOTHFS_ATTR_DIR)
			continue;
		if (string_compare_count((char *)pdir[i].name, node_name, NOTHFS_NAME_LEN) == 0)
		{
			slot = i;
			break;
		}
	}
	if (slot < 0)
	{
		kernel_print_log_variable("noth_write: couldn't find %s", NOT_DONE, node_name);
		kernel_heap_free(buf);
		return -N_ERR;
	}
	/*read-modify-write the data sector. old_text is kept so the sector
	 *can be put back if the dirent update below fails*/
	uint8_t *text = kernel_heap_malloc(sec_size);
	uint8_t *old_text = kernel_heap_malloc(sec_size);
	if (!text || !old_text)
	{
		kernel_heap_free(text);
		kernel_heap_free(old_text);
		kernel_heap_free(buf);
		return -N_MALLOC_FAIL;
	}
	if (nothfs_root.dev->read(nothfs_root.dev, lba, 1, old_text) != 0)
	{
		kernel_heap_free(text);
		kernel_heap_free(old_text);
		kernel_heap_free(buf);
		return -N_READ_FAIL;
	}
	memcpy(text, old_text, sec_size);
	memcpy(text + byte_offset, buffer, size);
	if (nothfs_root.dev->write(nothfs_root.dev, lba, 1, text) != 0)
	{
		kernel_print_log_variable("noth_filesystem_write: couldn't write to file %s", NOT_DONE, node_name);
		kernel_heap_free(text);
		kernel_heap_free(old_text);
		kernel_heap_free(buf);
		return -N_WRITE_FAIL;
	}
	uint64_t new_size = byte_offset + size;
	pdir[slot].size = new_size;
	pdir[slot].datetime = 0; /*no clock yet*/
	if (nothfs_root.dev->write(nothfs_root.dev, file_dirent_lba,
				NOTHFS_DIR_SECTORS, buf) != 0)
	{
		kernel_print_log_variable("noth_write: failed to write dirent of %s, restoring data", NOT_DONE, node_name);
		/*best effort rollback, undo the data write so the dirent still
		 *describes what is really on disk*/
		if (nothfs_root.dev->write(nothfs_root.dev, lba, 1, old_text) != 0)
			kernel_print_log_variable("noth_write: rollback of %s failed too", NOT_DONE, node_name);
		kernel_heap_free(text);
		kernel_heap_free(old_text);
		kernel_heap_free(buf);
		return -N_WRITE_FAIL;
	}
	file->node->size = new_size;
	file->offset = byte_offset + size; /*advance not reset*/
	kernel_heap_free(text);
	kernel_heap_free(old_text);
	kernel_heap_free(buf);
	return (int)size;
}

/*write a new size into the file's original dirent, preserving every other
 *field; returns N_OK on success and -N_* on failure*/
int
noth_filesystem_update_size(struct vfs_node_t *node, uint64_t new_size)
{
	if (!node || node->flags != VFS_FILE)
		return -N_ERR;
	if (!nothfs_root.dev)
		return -N_BAD_DEVICE;
	uint64_t p_clus = node->parent_clus;
	if (p_clus == 0 || p_clus == UINT64_MAX)
		return -N_BOUNDS_CHECK;
	uint32_t sec_size = nothfs_root.superblock.sector_size;
	if (sec_size == 0)
		sec_size = NOTHFS_SECTOR_SIZE;
	uint64_t dir_lba = nothfs_root.volume_start_lba + p_clus;
	uint64_t dir_bytes = (uint64_t)NOTHFS_DIR_SECTORS * sec_size;
	uint8_t *buf = kernel_heap_malloc(dir_bytes);
	if (!buf)
		return -N_MALLOC_FAIL;
	if (nothfs_root.dev->read(nothfs_root.dev, dir_lba,
				NOTHFS_DIR_SECTORS, buf) != 0)
	{
		kernel_heap_free(buf);
		return -N_READ_FAIL;
	}
	/*bounded NUL terminated node name, same reasoning as the write path*/
	char node_name[NOTHFS_NAME_LEN];
	memset(node_name, 0, sizeof(node_name));
	memcpy(node_name, node->name, NOTHFS_NAME_LEN - 1);
	struct nothfs_dirent_t *pdir = (struct nothfs_dirent_t *)buf;
	int slot = -1;
	for (int i = 0;
			i < (int)(dir_bytes / sizeof(struct nothfs_dirent_t)); ++i)
	{
		if (pdir[i].attr == 0)
			continue;
		if (pdir[i].attr & NOTHFS_ATTR_DELETED)
			continue;
		if (pdir[i].attr & NOTHFS_ATTR_DIR)
			continue;
		if (string_compare_count((char *)pdir[i].name, node_name,
					NOTHFS_NAME_LEN) == 0)
		{
			slot = i;
			break;
		}
	}
	if (slot < 0)
	{
		kernel_print_log_variable("nothfs_update_size: couldn't find %s",
				NOT_DONE, node_name);
		kernel_heap_free(buf);
		return -N_ERR;
	}
	pdir[slot].size = new_size;
	if (nothfs_root.dev->write(nothfs_root.dev, dir_lba,
				NOTHFS_DIR_SECTORS, buf) != 0)
	{
		kernel_heap_free(buf);
		return -N_WRITE_FAIL;
	}
	node->size = new_size;
	kernel_heap_free(buf);
	return N_OK;
}

uint64_t
nothfs_alloc_sector(void)
{
    const struct nothfs_superblock *sb = &nothfs_root.superblock;
    uint32_t ssize = sb->sector_size ? sb->sector_size : NOTHFS_SECTOR_SIZE;
    if (!nothfs_bitmap || !nothfs_root.dev)
        return UINT64_MAX;
    /*bitmap holds one bit per volume LBA*/
    uint64_t capacity = (uint64_t)sb->bitmap_sectors * ssize * 8;
    uint64_t total = sb->total_sectors; /* volume realtive count */
    if (total > capacity)
        total = capacity;
    for (uint64_t s = 1; s < total; ++s)
    {
        /*since sector 0 is the superblock, start at sector 1*/
        /*skip bitmap sectors*/
        if (s >= sb->bitmap_start && 
            s < sb->bitmap_start + sb->bitmap_sectors)
            continue;
        /*skip the root directory's sectors*/
        if (s >= sb->root_start &&
            s < sb->root_start + NOTHFS_DIR_SECTORS)
            continue;
        if (!nothfs_bitmap_test(nothfs_bitmap, s))
        {
            nothfs_bitmap_set(nothfs_bitmap, s);
            uint64_t byte_index = s / 8;
            uint64_t bitmap_sector_index = byte_index / ssize;
            uint64_t disk_lba = NOTHFS_VOLUME_LBA + sb->bitmap_start + bitmap_sector_index;
            uint8_t *ram_address = nothfs_bitmap + (bitmap_sector_index * ssize);
            if (nothfs_root.dev->write(nothfs_root.dev, disk_lba, 1, ram_address) != 0) {
                nothfs_bitmap_clear(nothfs_bitmap, s);
                return UINT64_MAX;
            }
            return s; /*vol relative*/
        }
    }
    return UINT64_MAX; /*full / error; 0 is reserved for the superblock*/
}

/*we will now make a contiguos sector allocatation*/
uint64_t
nothfs_alloc_contiguous(uint64_t count)
{
    const struct nothfs_superblock *sb = &nothfs_root.superblock;
    uint32_t ssize = sb->sector_size ? sb->sector_size : NOTHFS_SECTOR_SIZE;
    if (!nothfs_bitmap || !nothfs_root.dev)
        return UINT64_MAX;
    /*bitmap holds one bit per volume LBA*/
    uint64_t capacity = (uint64_t)sb->bitmap_sectors * ssize * 8;
    uint64_t total = sb->total_sectors; /* volume realtive count */
    if (total > capacity)
        total = capacity;
    for (uint64_t s = 1; s < total; ++s)
    {
       /*since sector 0 is the superblock, start at sector 1*/
        /*skip bitmap sectors*/
        if (s >= sb->bitmap_start && 
            s < sb->bitmap_start + sb->bitmap_sectors)
            continue;
        /*skip the root directory's sectors*/
        if (s >= sb->root_start &&
            s < sb->root_start + NOTHFS_DIR_SECTORS)
            continue;
        int found = 1;
        for (uint64_t i = 0; i < count; ++i)
        {
            if (nothfs_bitmap_test(nothfs_bitmap, s + i))
            {
                found = 0;
                break; /*found a used sector, break out and try the next 's'*/
            }
        }
        if (found)
        {
            for (uint64_t i = 0; i < count; ++i)
                nothfs_bitmap_set(nothfs_bitmap, s + i);
            uint64_t byte_index = s / 8;
            uint64_t bitmap_sector_index = byte_index / ssize;
            uint64_t disk_lba = NOTHFS_VOLUME_LBA + sb->bitmap_start + bitmap_sector_index;
            uint8_t *ram_address = nothfs_bitmap + (bitmap_sector_index * ssize);
            if (nothfs_root.dev->write(nothfs_root.dev, disk_lba, 1, ram_address) != 0) {
                nothfs_bitmap_clear(nothfs_bitmap, s);
                return UINT64_MAX;
            }
            return s;
        }
    }
    return UINT64_MAX;
}

void
nothfs_free_sector(uint64_t sector)
{
    const struct nothfs_superblock *sb = &nothfs_root.superblock;
    uint32_t ssize = sb->sector_size ? sb->sector_size : NOTHFS_SECTOR_SIZE;
    if (!nothfs_bitmap || !nothfs_root.dev)
        return;
    /*sector is volume-relative: 0 is the superblock and anything
     *past the volume or inside metadata was never ours to free*/
    uint64_t capacity = (uint64_t)sb->bitmap_sectors * ssize * 8;
    uint64_t total = sb->total_sectors;
    if (total > capacity)
        total = capacity;
    if (sector == 0 || sector >= total)
        return;
    if (sector >= sb->bitmap_start &&
        sector < sb->bitmap_start + sb->bitmap_sectors)
        return;
    if (sector >= sb->root_start &&
        sector < sb->root_start + NOTHFS_DIR_SECTORS)
        return;
    if (!nothfs_bitmap_test(nothfs_bitmap, sector))
        return;
    nothfs_bitmap_clear(nothfs_bitmap, sector);
    /*write back only the bitmap sector that holds this bit*/
    uint64_t byte_index = sector / 8;
    uint64_t bitmap_sec_index = byte_index / ssize;
    uint64_t disk_lba = nothfs_root.volume_start_lba + sb->bitmap_start + bitmap_sec_index;
    uint8_t *ram_addr = nothfs_bitmap + (bitmap_sec_index * ssize);
    if (nothfs_root.dev->write(nothfs_root.dev, disk_lba, 1, ram_addr) != 0)
    {
        /*keep RAM in sync with the disk if the write failed*/
        nothfs_bitmap_set(nothfs_bitmap, sector);
    }
}

void
noth_filesystem_test(void)
{
	kernel_print_log_variable("(DRV)Drive Test", DONE);
	struct block_device *disk = block_device_get_primary();
	if (!disk)
	{
		kernel_print_log_variable("NULL blockdevice", NOT_DONE);
		return;
	}
	int mnt = noth_filesystem_mount(disk);
	err_handle(mnt, "noth_filesystem_mount");
	if (mnt == 0) {
		kprint("Signature: ", PURPLE);
		kprint((char *)nothfs_root.superblock.signature, WHITE);
		kprint("\n", WHITE);
		kprint("Version: ", PURPLE);
		kernel_print_number((uint64_t)nothfs_root.superblock.version, GREEN); kprint("\n", WHITE);
		kprint("Unique-Id: ", PURPLE); kernel_print_hexadecimal(nothfs_root.superblock.unique_id, WHITE);
		kprint("\n", WHITE);
		kprint("Root Start: ", PURPLE);
		kernel_print_number(nothfs_root.superblock.root_start, GREEN); kprint("\n", WHITE);
		kprint("Sector Size: ", PURPLE);
		kernel_print_number((uint64_t)nothfs_root.superblock.sector_size, GREEN); kprint("\n", WHITE);
	} else if (mnt == -N_ERR) {
		kernel_print_log_variable("Disk is not formatted to NothFS, Signatures don't match", NOT_DONE);
		return;
	} else {
		kernel_print_log_variable("Failed to mount block device", NOT_DONE);
		return;
	}
}

/*returns no of files/directories found or -N_* on error*/
int
nothfs_readdir(struct vfs_node_t *dir)
{
	struct nothfs_dirent_t *dirent;
    uint64_t spec_clus = 0;/*get the cluster from the fs_data in the node*/
	if (!dir) spec_clus = nothfs_root.superblock.root_start; else spec_clus = (uint64_t)(uintptr_t)dir->fs_data; 
    uint64_t current_lba = nothfs_root.volume_start_lba + spec_clus;/*made it relative if there was a vfs_node_t passed
    as a dir argument*/
	int file_count = 0;
	/*read the 3 directory sectors*/
	if (!nothfs_root.dev)
		return -N_BAD_DEVICE;
	uint8_t *buffer = kernel_heap_malloc(NOTHFS_DIR_SECTORS * NOTHFS_SECTOR_SIZE);
	if (!buffer)
		return -N_MALLOC_FAIL;
    /*read data into the buffer from the LBA*/
	if (nothfs_root.dev->read(nothfs_root.dev, current_lba, NOTHFS_DIR_SECTORS, buffer) != 0){
		kernel_heap_free(buffer);
		return -N_READ_FAIL;
	}
	dirent = (struct nothfs_dirent_t *)buffer;
	/*scan every 64-byte dirent slot*/
	for (int i = 0; i < (int)((NOTHFS_DIR_SECTORS * NOTHFS_SECTOR_SIZE) / sizeof(struct nothfs_dirent_t)); ++i)
	{
		/*attr 0 means this slot is free not EOD, an empty
		 * slot can sit before a valid entry so we keep scanning instead of breaking out early like before*/
		 /* so raw file data with attr!=0 becomes a "file"*/
		if (dirent[i].attr == 0)
			continue;
		if (dirent[i].attr & NOTHFS_ATTR_DELETED)
			continue;
		if (dirent[i].attr & NOTHFS_ATTR_DIR)
		{
			/*every directory is 2 sectors?*/
			kprint((char *)dirent[i].name, BLUE);
			kprint(" ", WHITE);
			file_count++; /*a directory is still a file*/
		}
		if (dirent[i].attr & NOTHFS_ATTR_CONTIG) {
			if (dirent[i].attr & NOTHFS_ATTR_DIR) /*if we find a dir because dir's also have
			NOTHFS_ATTR_CONTIG */
				continue;
#define is_uc_file(filename) \
		!(strlen(filename) < 3) \
			&& strcmp(filename + strlen(filename) - 3, \
					".UC") == 0 
			if (is_uc_file((char *)dirent[i].name))
				kprint((char *)dirent[i].name, YELLOW);
			else
				/*.UC are yellow*/
				kprint((char *)dirent[i].name, WHITE);
			kprint(" ", WHITE);
		} else {
			kprint("Something really went wrong.\n",
					PURPLE);
			kernel_heap_free(buffer);
			return -N_ERR;
		}
	}
	kernel_print_character('\n', WHITE);
	kernel_heap_free(buffer);
	return file_count;
}

int
nothfs_readdir2(struct vfs_node_t *dir)
{
	struct nothfs_dirent_t *dirent;
    uint64_t spec_clus = 0;
    /*get the specified cluster*/
    if (!dir) spec_clus = nothfs_root.superblock.root_start; else spec_clus = (uint64_t)(uintptr_t)dir->fs_data;
	uint64_t current_lba = nothfs_root.volume_start_lba + spec_clus;/*root_start is volume-relative*/
	int file_count = 0;
	/*read the 3 directory sectors*/
	if (!nothfs_root.dev)
		return -N_BAD_DEVICE;
	uint8_t *buffer = kernel_heap_malloc(NOTHFS_DIR_SECTORS * NOTHFS_SECTOR_SIZE);
	if (!buffer)/*malloc failure*/
		return -N_MALLOC_FAIL;
	if (nothfs_root.dev->read(nothfs_root.dev, current_lba, NOTHFS_DIR_SECTORS, buffer) != 0){
		/*read failure*/
		kernel_heap_free(buffer);
		return -N_READ_FAIL;
	}
	dirent = (struct nothfs_dirent_t *)buffer;
	/*scan every 64-byte dirent slot*/
	for (int i = 0; i < (int)((NOTHFS_DIR_SECTORS * NOTHFS_SECTOR_SIZE) / sizeof(struct nothfs_dirent_t)); ++i)
	{
		/*attr 0 means this slot is free not EOD, an empty
		 * slot can sit before a valid entry so we keep scanning instead of breaking out early like before*/
		 /* so raw file data with attr!=0 becomes a "file"*/
		if (dirent[i].attr == 0)
			continue;
		if (dirent[i].attr & NOTHFS_ATTR_DELETED)
			continue;
		if (dirent[i].attr & NOTHFS_ATTR_DIR)
		{
			/*every directory is 2 sectors?*/
			kprint("ATTR_DIR", WHITE);/*file-type attribute*/
			kprint(" - ", WHITE);
			kprint((char *)dirent[i].name, BLUE);
			kprint(" - ", WHITE); kernel_print_number(dirent[i].size, WHITE);
			kprint(" - ", WHITE);
			kernel_print_number(dirent[i].datetime,
						WHITE);
			/*let's add clus and the lba for the cluster*/
			kprint(" - ", WHITE); kernel_print_number(dirent[i].clus, WHITE);
			kprint(" - ", WHITE); kernel_print_number(nothfs_root.volume_start_lba + dirent[i].clus,
					WHITE);
			kprint("\n", WHITE);
			file_count++;
		}
		if (dirent[i].attr & NOTHFS_ATTR_CONTIG) {
			if (dirent[i].attr & NOTHFS_ATTR_DIR) /*if we find a dir because dir's also have
			NOTHFS_ATTR_CONTIG */
				continue;
			kprint("ATTR_CONTIG", WHITE); /*same thing*/
			kprint(" - ", WHITE);
			if (is_uc_file((char*)dirent[i].name))
				kprint((char *)dirent[i].name, YELLOW);
			else
				/*.UC are yellow*/
				kprint((char *)dirent[i].name, WHITE);
#undef is_uc_file /*we don't need the macro again*/
			kprint(" - ", WHITE); kernel_print_number(dirent[i].size, WHITE);
			kprint(" - ", WHITE); kernel_print_number((uint64_t)dirent[i].datetime, WHITE);
			kprint(" - ", WHITE); kernel_print_number(dirent[i].clus, WHITE);
			kprint(" - ", WHITE); kernel_print_number(nothfs_root.volume_start_lba + dirent[i].clus,
					WHITE);
			kprint("\n", WHITE);
            file_count++; /*haha i alos forgot to increment for files*/
		} else {
			kprint("Not a File\n", PURPLE); /*this is a lie*/
		}
	}
	kernel_heap_free(buffer);
	return file_count;
}

void
fake_nothfs_dirent_test(int add)
{
	/*this creates a nothfs_dirent with attribute = NOTHFS_CONTIG for representing
	 * a normal file */
	/*one place decides where the fake file lives, so the dirent and the
	 *data can never disagree again*/
	const uint64_t test_clus = 10;/*volume-relative sector*/
	const char payload[] = "Hello World\n";
	uint8_t buffer[512];
	memset(buffer, 0, sizeof(buffer));
	struct nothfs_dirent_t *dummy = (struct nothfs_dirent_t *)buffer;
	uint32_t dirent_lba = (uint32_t)(nothfs_root.volume_start_lba + nothfs_root.superblock.root_start + add);
	uint64_t data_lba = nothfs_root.volume_start_lba + test_clus;/*where clus actually points on disk*/
	kernel_print_number((uint64_t)dirent_lba, WHITE);
	dummy->attr = NOTHFS_ATTR_CONTIG;
	kernel_string_copy((char *)dummy->name, "book.txt");
	dummy->clus = test_clus;
	/*size is a byte count, not a sector count, and a file does not
	 *include its terminating NUL*/
	dummy->size = sizeof(payload) - 1;
	dummy->datetime = 214822112026;
	/*write the card into the root directory*/
	int a = nothfs_root.dev->write(nothfs_root.dev, dirent_lba, 1, buffer);
	if (a != 0) {
		kernel_print_log_variable("Fake-nothfs_dirent_t_test_fail. ", NOT_DONE);
		return;
	}
	/*write the file data as well, so the test is self-contained*/
	memset(buffer, 0, sizeof(buffer));
	kernel_string_copy((char *)buffer, payload);
	a = nothfs_root.dev->write(nothfs_root.dev, data_lba, 1, buffer);
	if (a != 0)
		kernel_print_log_variable("Fake-nothfs_data_test_fail. ", NOT_DONE);
	/*we will now create anothre fake dirent*/
	/*this new nothfs_dirent will have attribute NOTHFS_DIR | NOTHFS_CONTIG to represent
	 * a directory */
	const uint64_t test_clus2 = 20;
	uint8_t another_buffer[512];
	memset(another_buffer, 0, sizeof(another_buffer));
	struct nothfs_dirent_t *dummy_dir = (struct nothfs_dirent_t *)another_buffer;
	uint32_t dirent2_lba = (uint32_t)(nothfs_root.volume_start_lba + nothfs_root.superblock.root_start + 1 + add);/*the next sector after
	the root dir, LBA 263*/
	uint64_t data_lba2 = nothfs_root.volume_start_lba + test_clus2;/*LBA 276*/
	kprint(" ", WHITE);kernel_print_number((uint64_t)dirent2_lba, WHITE);
	dummy_dir->attr = NOTHFS_ATTR_DIR | NOTHFS_ATTR_CONTIG;
	kernel_string_copy((char *)dummy_dir->name, "docs");
	dummy_dir->clus = test_clus2;
	dummy_dir->size = 1024; /*size for directories are different, every directory apart from root dir is 2 sectors*/
	dummy_dir->datetime = 214922112026;/*21:49 22|11|2026*/
	int b = nothfs_root.dev->write(nothfs_root.dev, dirent2_lba, 1, another_buffer);
	if (b != 0)
	{
		kernel_print_log_variable("Fake-nothfs_dirent2_test failure. ", NOT_DONE);
		return;
	}
	/*has no data yet*/
	/*let's crate it's data now, a new nothfs_dirent file*/
	const uint64_t test_clus3 = 30;/*the new file's data cluster*/
	char payload2[] = "I have divine intellect! God gave me divin intellect\n";
	uint8_t buffer3[512];
	memset(buffer3, 0, sizeof(buffer3));
	struct nothfs_dirent_t *file = (struct nothfs_dirent_t *)buffer3;
	/*it is going to be placed in the clus sector of the "docs" directory entry*/
	uint32_t file_lba = (uint32_t)(data_lba2);/*right? I know this is a hardcode but it's a test*/
	/*for some reason i feel like this should be relative to it's underlying dir
	 * that is in this case docs clus...that file data should be at dirent2_lba + test_clus3 */
	uint64_t file_data = nothfs_root.volume_start_lba + test_clus3;
	kprint("", WHITE); kernel_print_number((uint64_t)file_lba, WHITE);
	file->attr = NOTHFS_ATTR_CONTIG;
	kernel_string_copy((char *)file->name, "docs_file.txt");
	file->clus = test_clus3;
	file->size = sizeof(payload2) - 1;
	file->datetime = 122923112026;/*FIX: from file->size to file->datetime*/
	if (nothfs_root.dev->write(nothfs_root.dev, file_lba, 1, buffer3) != 0)
	{
		kernel_print_log_variable("NOthfs_test write failure! ", NOT_DONE);
		return;
	}
	/*let's write the data while we can*/
	memset(buffer3, 0, sizeof(buffer3));
	kernel_string_copy((char *)buffer3, payload2);
	if (nothfs_root.dev->write(nothfs_root.dev, file_data, 1, buffer3) != 0)
	{
		kernel_print_log_variable("Failed to write file data to specifide cluster\n", NOT_DONE);
		return;
	}
}

struct vfs_node_t *
noth_filesystem_create(struct vfs_node_t *parent, const char *name, uint16_t flags)
{
	/*nothing to create without a name...*/
	if (!name) return NULL;
	size_t name_len = strlen(name);
    if (name_len == 0 || name_len >= NOTHFS_NAME_LEN)
		return NULL;
	/*must be mounted, we are about to touch the block device*/
	if (!nothfs_root.dev) return NULL;
	/*can only create inside a directory*/
	if (parent && parent->flags != VFS_DIR) return NULL;
	struct nothfs_dirent_t *dirent;
	uint64_t parent_start_clus = 0;
	if (!parent) parent_start_clus = nothfs_root.superblock.root_start;
	else parent_start_clus = (uint64_t)(uintptr_t)parent->fs_data;
	/*uint64_t, matching blockdev; don't truncate to 32 bits*/
	uint64_t lba = nothfs_root.volume_start_lba + parent_start_clus;
	/*we now need the buffer*/
	uint8_t *buffer = kernel_heap_malloc(NOTHFS_DIR_SECTORS * NOTHFS_SECTOR_SIZE);
	if (!buffer) return NULL;
	if (nothfs_root.dev->read(nothfs_root.dev, lba, NOTHFS_DIR_SECTORS, buffer) != 0)
	{
		kernel_heap_free(buffer);
		kernel_print_log_variable("Failed to read into buffer", NOT_DONE);
		return NULL;
	}
	dirent = (struct nothfs_dirent_t *)buffer;
	for (int i = 0; i < (int)((NOTHFS_DIR_SECTORS * NOTHFS_SECTOR_SIZE) / sizeof(struct nothfs_dirent_t)); ++i)
	{
		uint16_t attr = dirent[i].attr;
		/*reusable slot? occupied slots are skipped.
		 *deleted file/dir entry can actually be reused.*/
		if (attr != 0 && (attr & NOTHFS_ATTR_DELETED) == 0)
			continue;
		/*we will now create the new nothfs_dirent here*/
		/*first we need it's new clus, so...*/
        /*if a directory we allocate 3 sectors otherwise just one*/
        uint64_t num_sectors = (flags & NOTHFS_ATTR_DIR) ? NOTHFS_DIR_SECTORS : 1;
		uint64_t clus = nothfs_alloc_contiguous(num_sectors); /*this scans the bitmap for a
		free sector, it marks `clus` used before returning*/
		if (clus == UINT64_MAX) /*if the disk is filled*/
		{
			kprint("DISK FULL, cannot create new file", PURPLE);
			break;
		}
        if (flags & NOTHFS_ATTR_DIR)
        {
            /*now we can clear/clean/zero*/
            uint8_t zero_buf[512];
            memset(zero_buf, 0, 512);
            for (int i = 1; i < NOTHFS_DIR_SECTORS; ++i)
            {
                nothfs_root.dev->write(nothfs_root.dev,
                    nothfs_root.volume_start_lba + clus + i, 1,
                                       zero_buf);
            }
        }
		/*allocate the in-memory node BEFORE writing to disk so
		 *we can roll back cleanly if it fails*/
		struct vfs_node_t *nn = kernel_heap_malloc(sizeof(*nn));
		if (!nn)
		{
			nothfs_free_sector(clus);
			break;
		}
		/*now we have the new sector*/
		dirent[i].attr = flags & ~NOTHFS_ATTR_DELETED; /*clear DELETED on reuse*/
		memset(dirent[i].name, 0, NOTHFS_NAME_LEN);
		kernel_string_copy_count((char *)dirent[i].name, name, NOTHFS_NAME_LEN);
		dirent[i].clus = clus;
		if (flags & NOTHFS_ATTR_DIR)
			dirent[i].size = NOTHFS_DIR_SECTORS * 
				nothfs_root.superblock.sector_size; /*my filesystem block size*/
		else
			dirent[i].size = 0;
		dirent[i].datetime = 0; /*for now*/
		/*how do we just write back to disk?*/
		if (nothfs_root.dev->write(nothfs_root.dev, lba, NOTHFS_DIR_SECTORS, buffer) != 0)
		{
			/*write the whole buffer back to disk right? on failure
			 *undo the sector reservation and drop the node*/
			nothfs_free_sector(clus);
			kernel_heap_free(nn);
			break;
		}
		/*now let's create the vfs_node_t*/
		nn->flags = (dirent[i].attr & NOTHFS_ATTR_DIR) ? VFS_DIR : VFS_FILE;
		nn->size = dirent[i].size;
		nn->ops = &nothfs_ops;
        nn->parent_clus = parent_start_clus;
        memset(nn->name, 0, NOTHFS_NAME_LEN);
        memcpy(nn->name, name, strlen(name) + 1);
        nn->name[strlen(name)] = '\0'; /*needed?*/
		nn->fs_data = (void *)(uintptr_t)clus; /*let me just use the clus directly*/
		kernel_heap_free(buffer);
		return nn;
	}
	kernel_heap_free(buffer);
	return NULL;
}

/*there are bugs I have to fix here *
* and also in noth_filesystem_write*/
/*delete nothfs_dirents, N_OK on success, -N_* on error*/
int
noth_filesystem_delete(struct vfs_node_t *dir, const char *file_name)
{
	if (!file_name) return -N_ERR;
    if (!nothfs_root.dev) return -N_BAD_DEVICE;
	struct nothfs_dirent_t *dirent;
    if (dir && dir->flags != VFS_DIR) return -N_ERR;
	if (dir && dir->fs_data == NULL) return -N_ERR;
    uint64_t parent_start_clus = 0;
	if (!dir) parent_start_clus = nothfs_root.superblock.root_start;
	else parent_start_clus = (uint64_t)(uintptr_t)dir->fs_data;
	/*uint64_t, matching blockdev; don't truncate to 32 bits*/
	uint64_t lba = nothfs_root.volume_start_lba + parent_start_clus;
	/*we now need the buffer*/
	uint8_t *buffer = kernel_heap_malloc(NOTHFS_DIR_SECTORS * nothfs_root.superblock.sector_size);
	if (!buffer) return -N_MALLOC_FAIL;
	if (nothfs_root.dev->read(nothfs_root.dev, lba, NOTHFS_DIR_SECTORS, buffer) != 0)
	{
		kernel_heap_free(buffer);
		kernel_print_log_variable("Failed to read into buffer", NOT_DONE);
		return -N_READ_FAIL;
	}
	uint64_t number_of_sec = 0;
	int err = -N_ERR; /*file not found, unless a specific failure above sets it*/
	dirent = (struct nothfs_dirent_t *)buffer;
	for (int i = 0; i < (int)((NOTHFS_DIR_SECTORS * NOTHFS_SECTOR_SIZE) / sizeof(struct nothfs_dirent_t)); ++i)
	{
		/*attr 0 is a free slot, not end of directory*/
		if (dirent[i].attr == 0)
			continue; /*yes skip*/
		if (dirent[i].attr & NOTHFS_ATTR_DELETED)
			continue; /*yeah*/
        if(string_compare_count((char *)dirent[i].name, file_name, NOTHFS_NAME_LEN) == 0)
        {
			uint64_t some_clus = dirent[i].clus;
            number_of_sec = (dirent[i].attr & NOTHFS_ATTR_DIR) ? NOTHFS_DIR_SECTORS : 1;
            if (dirent[i].attr & NOTHFS_ATTR_DIR) {
                /*we read it's directories*/
				uint64_t dirent_lba = nothfs_root.volume_start_lba + some_clus;
                uint8_t *temp_buffer = kernel_heap_malloc(NOTHFS_DIR_SECTORS * nothfs_root.superblock.sector_size);
                if (!temp_buffer) {
                	err = -N_MALLOC_FAIL;
                	break;
                }
                memset(temp_buffer, 0, sizeof(NOTHFS_DIR_SECTORS * nothfs_root.superblock.sector_size));
                if (nothfs_root.dev->read(nothfs_root.dev, dirent_lba, 
							NOTHFS_DIR_SECTORS, temp_buffer) != 0)
				{
					kernel_heap_free(temp_buffer);
					err = -N_READ_FAIL;
					break;
				}
				struct nothfs_dirent_t *temp_dirent = (struct nothfs_dirent_t *)temp_buffer;
                for (int j = 0;
                 	j < (int)((NOTHFS_DIR_SECTORS * nothfs_root.superblock.sector_size) / sizeof(struct nothfs_dirent_t)); ++j)
                {
					/*if the dirent is neither not one or deleted, we do not proceed*/	
                    if (temp_dirent[j].attr != 0 && !(temp_dirent[j].attr & NOTHFS_ATTR_DELETED))
                    {
                        /*there exists directories? we do not delete for now*/
                        kernel_heap_free(temp_buffer);
                        kernel_heap_free(buffer);
                        kernel_print_log_variable("noth_delete: directory %s is not empty, cannot delete",
                            NOT_DONE, file_name);
                        return -N_ERR;
                    }
                }
				kernel_heap_free(temp_buffer);
            }
            /*we only set it's attribute to deleted*/
			dirent[i].attr |= NOTHFS_ATTR_DELETED; /*we could want recoverablilty*/
			/*saving the cluster*/
			//dirent[i].clus = 0;
			/*zero the name*/
			//memset(dirent[i].name, 0, NOTHFS_NAME_LEN);
			//dirent[i].size = 0;
			//dirent[i].datetime = 0;
			/*that is all, now we write back to disk*/
			if (nothfs_root.dev->write(nothfs_root.dev, lba, NOTHFS_DIR_SECTORS, buffer) != 0)
			{
				kernel_print_log_variable("Something went wrong in noth_filesystem_delete", NOT_DONE);
			        /*we leave the cluster allocated right, if we just return immediatel on failure*/	
                    kernel_heap_free(buffer);
				return -N_WRITE_FAIL;
			}
            /*incase it is a directory, we free the three sectors every dir allocates*/
            for (uint64_t k = 0; k < number_of_sec; ++k)
                nothfs_free_sector(some_clus + k);
			kernel_heap_free(buffer);
			return N_OK; /*success, right? hope it doesn't ovewrite other files?*/
		}
	}
	/*means we didn't find the file*/
	kernel_heap_free(buffer);
	return err;
}

int
noth_filesystem_read(struct vfs_file_t *file, void *buffer, uint64_t size)
{
    if (!file || !file->node || !buffer)
        return -N_ERR;
    if (!nothfs_root.dev)
        return -N_BAD_DEVICE;
    /*the superblock is the authority; fall back to the format default if a
     *bad image has a zero here*/
    uint32_t sector_size = nothfs_root.superblock.sector_size;
    if (sector_size == 0)
        sector_size = NOTHFS_SECTOR_SIZE;
    uint8_t *temp = kernel_heap_malloc(sector_size);
    if (!temp)
        return -N_MALLOC_FAIL;
    uint64_t starting_clus = (uint64_t)(uintptr_t)file->node->fs_data;/*okay we get the startin cluster*/
    uint8_t *dest = (uint8_t *)buffer;/*advance this, not buffer itself*/
    uint64_t total_bytes_read = 0;
    while (total_bytes_read < size && 
			file->offset < file->node->size)
    {
        uint64_t sector_index = file->offset / sector_size;
        uint64_t byte_offset = file->offset % sector_size;
        uint64_t lba = nothfs_root.volume_start_lba + starting_clus + sector_index;/*volume sector -> disk LBA*/
        if (nothfs_root.dev->read(nothfs_root.dev, lba, 1, temp) != 0)
        {
            kernel_heap_free(temp);
            return -N_READ_FAIL;
        }
        uint64_t bytes_left_in_sector = sector_size - byte_offset;/*rest of this sector*/
        uint64_t bytes_left_in_file = file->node->size - file->offset;/*rest of the file*/
        uint64_t chunk = size - total_bytes_read;/*rest of the caller's buffer*/
        /*copy no more than the request, the sector, or the rest of the file*/
        if (chunk > bytes_left_in_sector)
            chunk = bytes_left_in_sector;
        if (chunk > bytes_left_in_file)
            chunk = bytes_left_in_file;
        memcpy(dest, temp + byte_offset, chunk);
        dest += chunk;
        file->offset += chunk;
        total_bytes_read += chunk;
    }
    kernel_heap_free(temp);
    return (int)total_bytes_read;
}

/*this is very simple*/
struct vfs_node_t *
noth_filesystem_lookup(struct vfs_node_t *dir, const char *name)
{
    /*we will have tobe able to parse aboslute paths and even relative paths*/
	struct nothfs_dirent_t *dirent;
    uint64_t dir_start_clus = 0;
    if (!dir) dir_start_clus = nothfs_root.superblock.root_start;/*defaults to root directory*/
    else dir_start_clus = (uint64_t)(uintptr_t)dir->fs_data;
	uint64_t current_lba = nothfs_root.volume_start_lba + dir_start_clus;/*dir cluster -> disk LBA*/
	/*read the 3 directory sectors*/
	uint8_t *buffer = kernel_heap_malloc(NOTHFS_DIR_SECTORS * NOTHFS_SECTOR_SIZE);
	if (!buffer) return NULL;
	if (nothfs_root.dev->read(nothfs_root.dev, current_lba, NOTHFS_DIR_SECTORS, buffer) != 0){
		kernel_heap_free(buffer);
		return NULL;
	}
	dirent = (struct nothfs_dirent_t *)buffer;
	for (int i = 0; i < (int)((NOTHFS_DIR_SECTORS * NOTHFS_SECTOR_SIZE) / sizeof(struct nothfs_dirent_t)); ++i)
	{
		/*attr 0 is a free slot, not end of directory*/
		if (dirent[i].attr == 0)
			continue;
		if (dirent[i].attr & NOTHFS_ATTR_DELETED)
			continue;
        if(string_compare_count((char *)dirent[i].name, name, NOTHFS_NAME_LEN) == 0)
        {
            /*we now make a new vfs_node_t*/
            struct vfs_node_t *nnode = (struct vfs_node_t *)kernel_heap_malloc(sizeof(struct vfs_node_t));
            if (!nnode) {
                kernel_heap_free(buffer);
                return NULL;
            }
            /*fixed positioning, although we can mall a 0 page
             * we still check for allocation failure before any operations*/
            memset(nnode, (uint8_t)0, (uint32_t)sizeof(*nnode));
            /*translate the on-disk dirent into a generic in-memory inode*/
            nnode->parent_clus = dir_start_clus;
            memcpy(nnode->name, name, strlen(name));
            nnode->flags = (dirent[i].attr & NOTHFS_ATTR_DIR) ? VFS_DIR : VFS_FILE;
            nnode->size = dirent[i].size;
            nnode->ops = &nothfs_ops;
            /*volume-relative, not an absolute LBA; noth_filesystem_read() converts it*/
            nnode->fs_data = (void *)(uintptr_t)dirent[i].clus;
            kernel_heap_free(buffer);
            return nnode;
        }
	}
	kernel_heap_free(buffer);
	return NULL;
}
