#include "shell.h"
#include "../memory/physical-mm.h"
#include "../memory/virtual-mm.h"
#include "../memory/kernel_heap.h"
#include "../filesystem/ata_drv.h"
#include "../filesystem/nothfs.h"
#include "../filesystem/virtual_fs.h"
#include "../devices/devices.h"
#include "../memory/toy_bump.h"
#include "../program/ubin/ubin.h"

extern struct uart_config_t global_uart_config; 

char cmd_buf[CMD_MAX_LEN] = {0};
size_t cmd_idx = 0;

#define CWD_MAX 256

/*current working directory tracker*/
//soon to come
//static char cwd[CWD_MAX] = "/";

static uint64_t
shell_probe_file_size(const uint8_t *data, uint64_t sector_size)
{
	if (sector_size >= sizeof(struct ubin_header_t)) {
		const struct ubin_header_t *hdr =
			(const struct ubin_header_t *)data;
		if (UBIN_VALIDATE(hdr->magic)
		    && hdr->header_size >= sizeof(struct ubin_header_t)
		    && hdr->code_size <= UINT64_MAX - hdr->header_size)
			return (uint64_t)hdr->header_size + hdr->code_size;
	}
	uint64_t end = sector_size;
	while (end > 0 && data[end - 1] == 0)
		end--;
	return end;
}

/*print a byte count with a sensible unit, used by sysinfo*/
static void
shell_print_size(uint64_t bytes)
{
	if (bytes >= (1ULL << 30)) {
		kernel_print_number(bytes >> 30, GREEN); kprint(" GB", WHITE);
	} else if (bytes >= (1ULL << 20)) {
		kernel_print_number(bytes >> 20, GREEN); kprint(" MB", WHITE);
	} else if (bytes >= (1ULL << 10)) {
		kernel_print_number(bytes >> 10, GREEN); kprint(" KB", WHITE);
	} else {
		kernel_print_number(bytes, GREEN); kprint(" B", WHITE);
	}
}

void
execute_command(int argc, char **argv)
{
    if (argc == 0 || !argv || !argv[0]) return;
    const char *cmd = argv[0];
    if (strcmp(cmd, "help") == 0)
    {
        kprint("UROS USH Available Commands:\n", WHITE);
        kprint(" System : help  sysinfo  cpuinfo  ncore  clear  halt  sleep <s>\n", GREEN);
        kprint("          powerdown|off  vreboot  linux\n", GREEN);
        kprint(" Memory : memmap  smap_info  heap  vmm_test\n", GREEN);
        kprint("          tmp_alloc <bytes>  tmp_free <addr>\n", GREEN);
        kprint(" Storage: vols  mnt  ata_read <lba>  ata_write <lba>  mkfs.nothfs <lba>\n", GREEN);
        kprint(" Filesys: disk  dir [path] [-l]  finddir <path>  mkfile <file>\n", GREEN);
        kprint("          makedir <dir>  remv <file>  cat <file>  creat_test [file]\n", GREEN);
        kprint("          write \"<text>\" [file]  dirent_test <off>  nothfs_vfs_test\n", GREEN);
        kprint("          probe-file-reload <file>\n", GREEN);
        kprint(" Debug  : info registers  trigger_pf_panic  trigger_dz_panic\n", GREEN);
        kprint("          trigger_uo_panic\n", GREEN);
        kprint(" Misc   : puts <text>\n", GREEN);
        kprint(" Tip    : 'finddir' is an alias of 'dir'; 'dir -l <path>' is verbose.\n", BLUE);
    } else if (strcmp(cmd, "info") == 0) {
	    if (argc < 2) {
			kprint("Usage: info <object>\n", BLUE);
			return;
		}
        char *info = argv[1];
        if (strcmp(info, "registers") == 0) {
            uint64_t rax, rbx, rcx, rdx, rsi, rdi, rsp, rbp, rip; /* general purpose registers */
            uint64_t cr0, cr2, cr3, cr4; /* control registers */
            /* fixed constraints so reading one register cannot clobber another */
            __asm__ volatile ("mov %%rax, %0" : "=a"(rax));
            __asm__ volatile ("mov %%rbx, %0" : "=b"(rbx));
            __asm__ volatile ("mov %%rcx, %0" : "=c"(rcx));
            __asm__ volatile ("mov %%rdx, %0" : "=d"(rdx));
            __asm__ volatile ("mov %%rsi, %0" : "=S"(rsi));
            __asm__ volatile ("mov %%rdi, %0" : "=D"(rdi));
            __asm__ volatile ("mov %%rsp, %0" : "=r"(rsp));
            __asm__ volatile ("mov %%rbp, %0" : "=r"(rbp));
            __asm__ volatile ("lea 0(%%rip), %0" : "=r"(rip)); /* rip cannot be moved directly */
            __asm__ volatile ("mov %%cr0, %0" : "=r"(cr0));
            __asm__ volatile ("mov %%cr2, %0" : "=r"(cr2));
            __asm__ volatile ("mov %%cr3, %0" : "=r"(cr3));
            __asm__ volatile ("mov %%cr4, %0" : "=r"(cr4));
            kprint("General Registers:\n", WHITE);
            kprint(" rax=", WHITE); kernel_print_hexadecimal(rax, PURPLE);
            kprint(" rbx=", WHITE); kernel_print_hexadecimal(rbx, PURPLE);
            kprint(" rcx=", WHITE); kernel_print_hexadecimal(rcx, PURPLE);
            kprint(" rdx=", WHITE); kernel_print_hexadecimal(rdx, PURPLE); kprint("\n", WHITE);
            kprint(" rsi=", WHITE); kernel_print_hexadecimal(rsi, PURPLE);
            kprint(" rdi=", WHITE); kernel_print_hexadecimal(rdi, PURPLE); kprint("\n", WHITE);
            kprint(" rsp=", WHITE); kernel_print_hexadecimal(rsp, PURPLE);
            kprint(" rbp=", WHITE); kernel_print_hexadecimal(rbp, PURPLE); kprint("\n", WHITE);
            kprint(" rip=", WHITE); kernel_print_hexadecimal(rip, PURPLE); kprint("\n", WHITE);
            kprint("Control Registers:\n", WHITE);
            kprint(" cr0=", WHITE); kernel_print_hexadecimal(cr0, PURPLE);
            kprint(" cr2=", WHITE); kernel_print_hexadecimal(cr2, PURPLE); kprint("\n", WHITE);
            kprint(" cr3=", WHITE); kernel_print_hexadecimal(cr3, PURPLE);
            kprint(" cr4=", WHITE); kernel_print_hexadecimal(cr4, PURPLE);kprint("\n", WHITE);
        } else if (strcmp(info, "uart") == 0) {
            /*we will now print the global uart config*/
            struct uart_config_t *c = &global_uart_config;
            const char *parity = c->parity == UART_PARITY_NONE ? "none" :
                                 c->parity == UART_PARITY_ODD ? "odd" : "even";
            kernel_print_log_variable(
                "UART base=0x%x input_clock=%u Hz baud=%u divisor=%u\n"
                "  frame: %u data bits, %u stop bit(s), parity=%s\n"
                "  fifo: enabled=%d trigger=%u  irq: enabled=%d rx=%d out2/rts/dtr=%d\n"
                "  regs: ier=%x icr=%x fcr=%x mcr=%x",
                ONLINE,
                (unsigned)c->base_port, (unsigned)c->input_clock_hz,
                (unsigned)c->baud_rate, (unsigned)c->divisor,
                (unsigned)c->data_bits, (unsigned)c->stop_bits, parity,
                c->fifo_enabled, (unsigned)c->fifo_trigger_level,
                c->irq_enabled, c->rx_irq_enabled, c->mcr_out2_rts_dtr,
                (unsigned)c->reg_ier, (unsigned)c->reg_icr,
                (unsigned)c->reg_fcr, (unsigned)c->reg_mcr);
            return;
        } else if (strcmp(info, "cpu") == 0) {
            char *str = "cpuinfo";
            execute_command(1, &str); /*how do recursive functions operate*/
        } else {
            kernel_print_log_variable("(UTILS)info: no such object as '%s'", NOT_DONE, info);
            return;
        }
	} else if (strcmp(cmd, "clear") == 0){
        clear_screen();
    } else if (strcmp(cmd, "disk") == 0) {
		noth_filesystem_test();
	} else if (strcmp(cmd, "sysinfo") == 0){
		uint64_t total_seconds = timer_ticks / 1000;
		uint64_t hours = total_seconds / 3600;
		uint64_t minutes = (total_seconds % 3600) / 60;
		uint64_t seconds = total_seconds % 60;
		char cpu_vendor_name[13] = {0}; /* 12 chars + null terminator */
		char cpu_brand_name[49] = {0};
		get_cpu_vendor_name(cpu_vendor_name); /* the new function we just made to get the name */
		get_cpu_brand_string(cpu_brand_name);
		struct kernel_heap_usage_t heap;
		kernel_heap_get_usage(&heap);
		struct block_device *disk = block_device_get_primary();
        kernel_print_log_variable("OS: UROS (Unrestricted Runtime Operating System) ", ONLINE);
        kernel_print_log_variable("Kernel: uroskrnl-0.1", ONLINE);
		kprint(" Uptime: ", WHITE); 
		kernel_print_number(hours, GREEN); kprint("h ", WHITE);
		kernel_print_number(minutes, GREEN); kprint("m ", WHITE);
		kernel_print_number(seconds, GREEN); kprint("s\n", WHITE);
		kprint(" Timer Ticks: ", WHITE);
		kernel_print_number(timer_ticks, GREEN); kprint(" @ 1000 Hz PIT\n", WHITE);
        kernel_print_log_variable("Architecture: x86-64 Ring 0 Flat Architecture ", ONLINE);
		kprint(" CPU Vendor Name: ", WHITE);
		kprint(cpu_vendor_name, GREEN); kprint("\n", WHITE);
		kprint(" CPU Brand Name: ", WHITE);
		kprint(cpu_brand_name, GREEN); kprint("\n", WHITE);
		kprint(" CPU Cores: ", WHITE);
		kernel_print_number((uint64_t)get_cpu_cores(), GREEN); kprint("\n", WHITE);
		kprint(" Physical Memory: ", WHITE);
		shell_print_size(pmm_installed_bytes()); kprint(" installed\n", WHITE);
		kprint(" PMM Pages: ", WHITE);
		kernel_print_number(pmm_free_page_count(), GREEN); kprint(" free / ", WHITE);
		kernel_print_number(pmm_total_pages(), GREEN); kprint(" total (", WHITE);
		shell_print_size(pmm_used_page_count() * PAGE_SIZE); kprint(" used)\n", WHITE);
		kprint(" Kernel Heap: ", WHITE);
		shell_print_size(heap.mapped_bytes); kprint(" mapped, ", WHITE);
		shell_print_size(heap.used_bytes); kprint(" used, ", WHITE);
		shell_print_size(heap.free_bytes); kprint(" free (", WHITE);
		kernel_print_number(heap.free_blocks + heap.used_blocks, GREEN); kprint(" blocks)\n", WHITE);
		if (disk) {
			kprint(" Disk: ", WHITE);
			kprint(disk->name, GREEN);
			kprint(" ", WHITE);
			kernel_print_number(disk->sector_count, GREEN); kprint(" sectors x ", WHITE);
			kernel_print_number(disk->sector_size, GREEN); kprint(" B (", WHITE);
			shell_print_size(disk->sector_count * disk->sector_size); kprint(")\n", WHITE);
		} else {
			kprint(" Disk: no block device registered\n", PURPLE);
		}
		if (nothfs_root.dev) {
			kprint(" Filesystem: ", WHITE);
			kprint((char *)nothfs_root.superblock.signature, GREEN);
			kprint(" v", WHITE); kernel_print_number(nothfs_root.superblock.version, GREEN);
			kprint(", ", WHITE); kernel_print_number(nothfs_root.superblock.sector_size, GREEN);
			kprint(" B sectors, ", WHITE); kernel_print_number(nothfs_root.superblock.total_sectors, GREEN);
			kprint(" sectors, root@", WHITE); kernel_print_number(nothfs_root.superblock.root_start, GREEN);
			kprint("\n", WHITE);
		} else {
			kprint(" Filesystem: not mounted\n", PURPLE);
		}
        kernel_print_log_variable("APIC Status: LAPIC/IOAPIC Online. ", ONLINE);
        kernel_print_log_variable("Identity Map: 0 - 4GB (2MB Pages) ", ONLINE);
    } else if (strcmp(cmd, "vols") == 0) {
		/*this is a rip-off vols command, i just added this so i could test*/
		/*ata_identify_slave that's all, will improve later on!*/
		int main_drive = ata_identify();
		(void)main_drive;
		int another_drive = ata_identify_slave();
		if (another_drive == 0)
			kernel_print_log_variable("(DRV)No external drive detected. ", NOT_DONE);
	} else if (strcmp(cmd, "vreboot") == 0){
        kprint("Rebooting...\n", WHITE);
		sleep(1400);
		/* CPU reset through PS/2 controller */
        u8 good = 0x02;
        while (good & 0x02) good = inb(0x64);
        outb(0x64, 0xfe);
    } else if (strcmp(cmd, "linux") == 0 || strcmp(cmd, "linux?") == 0){
		kprint("Nope buddy...this is not Linux...This is UROS\n", WHITE);
		kprint("The Unrestricted Runtime Operating System. \n", GREEN);
		kprint("\"They might be Open Source but we're Unrestricted\"\n", PURPLE);
	} else if (strcmp(cmd, "trigger_pf_panic") == 0){
        volatile u64 *panic_ptr = (volatile u64 *)0x100000000ULL;
        *panic_ptr = 0x1234;
    } else if (strcmp(cmd, "trigger_dz_panic") == 0){
		volatile uint64_t a = 10;
		volatile uint64_t b = 0;
		volatile uint64_t c = a / b;
		kernel_print_number(c, WHITE);
	} else if (strcmp(cmd, "trigger_uo_panic") == 0){
		__asm__ volatile ("ud2");
	} else if (strcmp(cmd, "powerdown") == 0 || 
			strcmp(cmd, "off") == 0){
		kernel_print_log_variable("Deactivating all services and components", DONE);
		kernel_print_log_variable("Done...You may now turn off the computer", DONE);
		kprint(" Halting...", WHITE);
		sleep(2000); /* 2 seconds */
		/* if on QEMU this shuts down the VM */
		shutdown();
		/* For now: real hardware, clear interrupts and halt */
		__asm__ volatile ("cli");
		while (1)
			__asm__ volatile ("hlt");
	} else if (strcmp(cmd, "sleep") == 0){
		if (argc < 2) {
			kprint("Usage: sleep <seconds>\n", BLUE);
			return;
		}
		const char *value = argv[1]; /* store the number(in seconds as a string for now) */
		uint64_t seconds = string_to_int(value);
		sleep(seconds * 1000);
	} else if (strcmp(cmd, "puts") == 0){
		if (argc < 2) {
			kprint("Usage: puts <text>\n", BLUE);
			return;
		}
		for (int i = 1; i < argc; ++i) {
			if (i > 1) kprint(" ", WHITE);
			kprint(argv[i], WHITE);
		}
		kprint("\n", WHITE);
	} else if (strcmp(cmd, "memmap") == 0){
		pmm_dump_map();
	} else if (strcmp(cmd, "vmm_test") == 0){
		vmm_test();
	} else if (strcmp(cmd, "smap_info") == 0){
		smap_info();
	} else if (strcmp(cmd, "heap") == 0){
		heap_walk();
	} else if (strcmp(cmd, "ata_read") == 0){
		if (argc < 2) {
			kprint("Usage: ata_read <lba>\n", BLUE);
			return;
		}
		const char *val = argv[1]; /* get the LBA we would like to read */
		uint32_t lba = (uint32_t)string_to_int(val);
		kprint("Reading LBA ", WHITE); kernel_print_number(lba, GREEN); kprint("\n", WHITE);
		uint8_t *buffer = (uint8_t *)kernel_heap_malloc(512); /* allocate memory for the buffer */
		if (!buffer) {
            kprint("Kmalloc allocation failure\n", PURPLE);
            return;
        }
        int read = ata_read_sector(lba, buffer);
		if (read < 0) {
			kernel_print_log_variable("(DRV)ATA PIO Driver LBA sector read fail. ", NOT_DONE);
		    kernel_heap_free((void *)buffer); 
        } else {
			kernel_print_log_variable("(DRV)ATA PIO Driver LBA sector read success. ", DONE);
			kprint("Contents: \n", PURPLE);
			/* let's try showing each character by character */
			for (int i = 0; i < 512; ++i)
				kernel_print_number((uint64_t)buffer[i], GREEN);
			kprint("\n", WHITE); 
			kernel_heap_free((void *)buffer);
			kprint("Buffer freed\n", WHITE);
		}
	} else if (strcmp(cmd, "ata_write") == 0){
        if (argc < 2) {
            kprint("Usage: ata_write <lba>\n", BLUE);
            return;
        }
        const char *val = argv[1];
        uint32_t lba = (uint32_t)string_to_int(val);
        uint8_t *buffer = (uint8_t *)kernel_heap_malloc(512);/*this is the buffer that will be written at the give lba*/
        if (!buffer)
            return;
		memset(buffer, 0, 512);/*let's clean the buffer*/
        kernel_string_copy((char *)buffer, "Hello World\n");
        int write = ata_write_sector(lba, buffer);
        if (write < 0) {
            kernel_print_log_variable("(DRV)ATA PIO Driver LBA Sector write fail. ", NOT_DONE);
            kernel_heap_free((void *)buffer);
        } else if (write > 0) {
            kernel_print_log_variable("(DRV)ATA PIO Driver timeout during Status polling. ", NOT_DONE);
            kernel_heap_free((void *)buffer);
        } else {
            kernel_print_log_variable("(DRV)ATA PIO Driver LBA Sector write success. ", DONE);
            kernel_heap_free((void *)buffer);
        }
    } else if (strcmp(cmd, "mkfs.nothfs") == 0) {
		if (argc < 2) {
			kprint("Usage: mkfs.nothfs <lba>\n", BLUE);
			return;
		}
		uint32_t lba = (uint32_t)string_to_int(argv[1]);
		uint8_t *buffer = kernel_heap_malloc(NOTHFS_SECTOR_SIZE); /*allocate one sector*/
		if (!buffer) return;
		/*clean the entire sector*/
		memset(buffer, 0, NOTHFS_SECTOR_SIZE);
		struct nothfs_superblock *sb;
		sb = (struct nothfs_superblock *)buffer;
		memcpy(sb->signature, "NOTHFS", 6);/*label signature*/
		sb->version = 1;
		sb->sector_size = 512;
		sb->total_sectors = (10 * 1024 * 1024 / 512) - lba;
		sb->bitmap_start = 1;
		sb->bitmap_sectors = 5;
		sb->root_start = 1 + sb->bitmap_sectors;
		sb->unique_id = 0xdeadbeef;
		/*now we call ata_write_sector*/
		int write = ata_write_sector(lba, buffer);
		if (write < 0)
			kernel_print_log_variable("(DRV)ATA PIO Driver LBA Sector write fail. ", NOT_DONE);
		else if (write > 0)
			kernel_print_log_variable("(DRV)ATA PIO Driver timeout during Status polling. ", NOT_DONE);
		else
			kernel_print_log_variable("(DRV)ATA PIO Driver LBA Sector write success. ", DONE);
	} else if (strcmp(cmd, "tmp_alloc") == 0){
		if (argc < 2)
			kprint("Usage: tmp_alloc <bytes>\n", BLUE);
		else {
			const char *val = argv[1];
			uint64_t bytes = string_to_int(val);
			uint64_t *temp_pointer = (uint64_t *)kernel_heap_malloc(bytes);
            if (!temp_pointer)
                return;
			kprint("Allocated temporary memory for ", WHITE); kernel_print_number(bytes, WHITE);
			kprint(" bytes of unsigned 64 bit integers\n", WHITE);
			kprint("Warning: This Pointer will not be freed so it will cause memory leaks. \n", PURPLE);
			kprint("Address: ", WHITE); kernel_print_hexadecimal((uint64_t)temp_pointer
					, BLUE); kprint("\n", WHITE);
			kprint("Address_Id: ", WHITE); kernel_print_number((uint64_t)temp_pointer, BLUE);
			kprint("\n", WHITE);
		}
	} else if (strcmp(cmd, "tmp_free") == 0){
		uint64_t addr = (argc < 2) ? 0 : string_to_int(argv[1]);
		/* so currently that's a string and we need to convert it to a void *, so that kernel_heap_free can de-allocate it */
		if (addr == 0)
			kprint("Usage: tmp_free <address>\nNote: tmp_alloc returns the address_id which is just the address in decimal, pass it as the argument to tmp_free.\n", BLUE);
		else {
			kernel_heap_free((void *)addr);
			kprint("Memory region ", WHITE); kernel_print_hexadecimal(addr, WHITE); kprint(" freed\n", WHITE);
		}
	} else if (strcmp(cmd, "halt") == 0) {
		kprint("Are you sure you want to halt the CPU (y/n)? ", WHITE);
		char response = 0;
		while (response == 0)
		{
			__asm__ volatile ("hlt"); /*rest the CPU*/
			response = buffer_pop(); /*probe for input*/
		}
		kernel_print_character(response, GREEN);
		kprint("\n", WHITE);
		if (response == 'y')
		{
			kernel_print_log_variable("(SYS)Halt. ", DONE);
			__asm__ volatile ("cli");
			while (1)
				__asm__ volatile ("hlt");
		} else if (response == 'n'){
			//nothing
		} else {
			kprint("Invalid Response! \n", PURPLE);
		}
	} else if (strcmp(cmd, "dirent_test") == 0) {
		/*this command is now useless and will soon become
		 * deprecated*/
		if (argc < 2) {
			kprint("Usage: dirent_test <offset>\n", BLUE);
			return;
		}
		int offset = (int)string_to_int(argv[1]);
		fake_nothfs_dirent_test(offset);
	} else if (strcmp(cmd,"cpuinfo") == 0){
		char vendor[13];
		char brand[49];
		get_cpu_vendor_name(vendor);
		get_cpu_brand_string(brand);
		kprint(" CPU Vendor Name: ", WHITE);
		kprint(vendor, GREEN); kprint("\n", WHITE);
		kprint(" CPU Brand Name: ", WHITE);
		kprint(brand, GREEN); kprint("\n", WHITE);
		kprint(" CPU Cores: ", WHITE); kernel_print_number((uint64_t)get_cpu_cores(), GREEN);
		kprint("\n", WHITE);
		return;
	} else if (strcmp(cmd, "mkfile") == 0) {
		if (argc < 2)
		{
			kernel_print_log_variable("(UTILS)mkfile: needs a filename.", NOT_DONE);
			kprint("usage: mkfile <filename>\n", WHITE);
			return;
		}
		for (int i = 1; i < argc; ++i)
		{
			char *filename = argv[i];
			if (!filename) return;
			/*bounds check*/
			if (strlen(filename) > NOTHFS_NAME_LEN)
			{
				kernel_print_log_variable("(UTILS)mkfile: filename too long.", NOT_DONE);
				return;
			}
			/*for now mkfile only creates a file in the root directory*/
			/*first let's find out if the file exists*/
			struct vfs_node_t *found = NULL;
			if ((found = vfs_root->ops->lookup(vfs_root, filename)) != NULL){
				kernel_print_log_variable("(UTILS)mkfile: file exists.", NOT_DONE);
				kernel_heap_free(found);
				return;
			}
			struct vfs_node_t *nn = vfs_create_path(filename, NOTHFS_ATTR_CONTIG);
			if (!nn)
			{
				kernel_print_log_variable("(UTILS)mkfile: failed to make %s", NOT_DONE, filename);
				return;
			}
			/*what do i actually do? do i need a virtual_filesystem_create first?*/
			kernel_heap_free(nn);
		}
	} else if (strcmp(cmd, "makedir") == 0) {
		if (argc < 2)
		{
			kernel_print_log_variable("(UTILS)mkfile: needs a directory name.", NOT_DONE);
			kprint("usage: makedir <filename>\n", WHITE);
			return;
		}
		for (int i = 1; i < argc; ++i)
		{
			char *filename = argv[i];
			if (!filename) return; /*not possible though*/
			/*bounds check*/
			if (strlen(filename) > NOTHFS_NAME_LEN)
			{
				kernel_print_log_variable("(UTILS)makedir: filename too long.", NOT_DONE);
				return;
			}
			struct vfs_node_t *found = NULL;
			if ((found = vfs_root->ops->lookup(vfs_root, filename)) != NULL){
				kernel_print_log_variable("(UTILS)makedir: file exists.", NOT_DONE);
				kernel_heap_free(found);
				return;
			}
	        struct vfs_node_t *nn = vfs_create_path(filename, NOTHFS_ATTR_DIR | NOTHFS_ATTR_CONTIG);
	        if (!nn)
	        {
	            kernel_print_log_variable("(UTILS)makedir: failed to make %s", NOT_DONE, filename);
	            return;
	        }
			kernel_heap_free(nn);
		}
	} else if (strcmp(cmd, "finddir") == 0 || strcmp(cmd, "dir") == 0){
	    /*okay let's carry out a normal test*/
        if (argc > 1 &&
                strcmp(argv[1], "-l") == 0)/*verbose rule*/
        {
            if (argc > 2)
            {
                struct vfs_file_t file;
                char *dir_name = argv[2];/*get the directory name*/
                /*we open the file*/
                if (virtual_filesystem_open(dir_name, &file) == 0)
                {
                    if (file.node->flags == VFS_FILE)
                    {
                        kprint("(UTILS)dir: not a directory\n", WHITE);
                        virtual_filesystem_close(&file);
                        return;
                    }
                    /*once we find ir, we just call readdir2 on the 
                     * node in the vfs_file_t*/
                    int res = nothfs_readdir2(file.node);/*yes*/
                    if (res < 0)
                        err_handle(res, "nothfs_readdir2");
                    if (res == 0)
                    {
                        kprint("(UTILS)dir: couldn't read contents of ", WHITE);
                        kprint(dir_name, WHITE); kernel_print_character('\n', WHITE);
                        virtual_filesystem_close(&file);
                        return;
                    }
                    virtual_filesystem_close(&file);/*done with the looked-up directory node*/
                } else {
                    kprint("(UTILS)dir: couldn't open ", WHITE); kprint(dir_name, WHITE);
                    kprint(", doesn't exist\n", WHITE);
                    return;
                }
            } else {
                /*else default traverse the root directory*/
                int res = nothfs_readdir2(vfs_root);
                if (res < 0)
                    err_handle(res, "nothfs_readdir2");
                if (res == 0) {
                    return;
                }
            }
        } else {
            /*when just a normal dir is passed*/
            if (argc > 1)
            {
                char *dirname = argv[1];
                /*we call open*/
                struct vfs_file_t file;
                if (virtual_filesystem_open(dirname, &file) == 0)
                {
                    if (file.node->flags == VFS_FILE)
                    {
                        kprint("(UTILS)dir: not a directory\n", WHITE);
                        virtual_filesystem_close(&file);
                        return;
                    }
                    /*now we call normal readdir*/
                    int res = nothfs_readdir(file.node);
                    if (res < 0)
                        err_handle(res, "nothfs_readdir");
                    if (res == 0)
                    {
                        virtual_filesystem_close(&file);
                        return;
                    }
                    virtual_filesystem_close(&file);/*done with the looked-up directory node*/
                    return;
                } else {
                    kprint("(UTILS)dir: couldn't open ", WHITE); kprint(dirname, WHITE);
                    kprint(", doesn't exist\n", WHITE);
                    return;
                }
            } else {
               int res = nothfs_readdir(vfs_root);
               if (res < 0)
                   err_handle(res, "nothfs_readdir"); 
            }
            return;
        }
    } else if (strcmp(cmd, "remv") == 0) {
		if (argc < 2)
		{
			kernel_print_log_variable("(UTILS)remv: needs a filename", NOT_DONE);
			kprint("usage: remv <filename>\n", WHITE);
			return;
		}
		/*we need like a function to remove so we don't have to perform complex
		 * operations in a shell*/
		/*let's just call it directly for now*/
		char *filename = argv[1];
		int del = noth_filesystem_delete(vfs_root, filename);
		err_handle(del, "noth_filesystem_delete");
		if (del != 0)
		{
			kernel_print_log_variable("(UTILS)remv: failed to delete %s, does not exist", NOT_DONE, filename);
			return;
		}
	} else if (strcmp(cmd, "write") == 0) {
		if (argc < 2)
		{
			kernel_print_log_variable("(UTILS)write: needs a string argument", NOT_DONE);
			kprint("usage: write <text> (optional)<file>\n", WHITE);
			return;
		}
		/*if no second argument was parsed, just write to our vga!*/
		char *string = argv[1]; /*we want to remove quotes from the string, if it has*/
		char text[256] = ""; /*text buffer*/
		if (kernel_string_substring(string, "\"") == NULL) {
			kernel_print_log_variable("(UTILS)write: format -> write \"%s\" ...", NOT_DONE, string);
			return;
		}
		char *res = kernel_string_token(string, "\"");
		while (res)
		{
			if (strlen(res) >= 256) {
				kprint("write: text too long, max 256 characters\n", PURPLE);
				return;
			}
			string_concatenate(text, res); /*append*/
			res = kernel_string_token(NULL, "\"");
		}
		if (argc < 2) /*if only one arg was given*/
		{
			/*we print to VGA*/
			kprint(text, WHITE);
			kprint("\n", WHITE);
		} else {
			//else a file was given
			char *path = argv[2];
			struct vfs_file_t file;
			if (virtual_filesystem_open(path, &file) != 0)
			{
				kernel_print_log_variable("(UTILS)write: couldn't open file %s", NOT_DONE, path);
				return;
			}
			/*this is the function we will create*/
			int written = noth_filesystem_write(&file, text, strlen(text));
			if (written < 0)
				err_handle(written, "noth_filesystem_write"); /*i know, the write command can only write 256 bytes
			but the noth_filesystem_write function write more than that*/
			virtual_filesystem_close(&file); /*close file after writing to it*/
		}
	} else if (strcmp(cmd, "creat_test") == 0) {
        /*so we will create a new file in the root directory*/
        char *fname;
        if (argc > 1)
            fname = argv[1];
        else
            fname = "def.txt"; /*default filename*/
        struct vfs_node_t *node = noth_filesystem_create(vfs_root, fname, NOTHFS_ATTR_CONTIG);
        if (!node)
        {
            /*now we can use our variadic function*/
            kernel_print_log_variable("Couldn't create file %s", NOT_DONE, fname);
            return;
        }
        kernel_heap_free(node);
    } else if (strcmp(cmd, "load") == 0) {
	  if (argc < 2) {
		kprint("Usage: load <filename>\n", BLUE);
		return;
	  }
	  /*code to basically load a ubin program and execute it's code*/
	  char *fn = argv[1];
	  struct vfs_file_t f;
	  if (virtual_filesystem_open(fn, &f) == 0)
	  {
		if (f.node->flags == VFS_DIR) {
		  kernel_print_log_variable("(UTILS)load: cannot load a directory", NOT_DONE);
		  virtual_filesystem_close(&f);
		  return;
		}
		int32_t ret = ubin_load_program(&f);
        kprint("return value: ", WHITE); kernel_print_number((uint64_t)ret, GREEN);
        kprint("\n", WHITE);
		virtual_filesystem_close(&f);
        return;
      }
      kernel_print_log_variable("(UTILS)load: file '%s' doesn't exist", NOT_DONE, fn);
	  return;
	} else if (strcmp(cmd, "cat") == 0) {
		if (argc < 2) {
			kprint("Usage: cat <file>\n", BLUE);
			return;
		}
		const char *dirent_name = argv[1];
		struct vfs_file_t nothfs_file;
		if (virtual_filesystem_open(dirent_name, &nothfs_file) == 0)/*we open the file, -1 on file not found*/
		{
			if (nothfs_file.node->flags == VFS_DIR) { /*if vfs_file_t is holding the node of type
			VFS_DIR, normally cat shouldn't be able to display contents of a directory*/
				kernel_print_log_variable("(UTILS)cat: Cannot cat a directory. ", NOT_DONE);
				virtual_filesystem_close(&nothfs_file);
				return;
			}
			/*real men use the heap*/
			char *buffer = (char *)kernel_heap_malloc(512);/*buffer for contents of the file*/
			if (!buffer) {
				kprint("Out of memory\n", PURPLE);
				virtual_filesystem_close(&nothfs_file);
				return;
			}
			int bytes_read = 0;
			/*size decides where the file ends, not a NUL byte*/
			while ((bytes_read = virtual_filesystem_read(&nothfs_file, buffer, 512)) > 0)
			{
				for (int i = 0; i < bytes_read; ++i)/*print exactly what read returned*/
					kernel_print_character(buffer[i], WHITE);
			}
			kprint("\n", WHITE);
			kernel_heap_free((void *)buffer);
			virtual_filesystem_close(&nothfs_file);
		} else {
			kprint("File not found!\n", PURPLE);
		}
	} else if (strcmp(cmd, "probe-file-reload") == 0) {
		if (argc < 2 || !argv[1]) {
			kprint("Usage: probe-file-reload <file>\n", BLUE);
			return;
		}
		const char *path = argv[1];
		struct vfs_file_t file;
		if (virtual_filesystem_open(path, &file) != 0) {
			kernel_print_log_variable("(UTILS)probe-file-reload: couldn't open %s",
					NOT_DONE, path);
			return;
		}
		if (file.node->flags != VFS_FILE) {
			kernel_print_log_variable("(UTILS)probe-file-reload: not a file", NOT_DONE);
			virtual_filesystem_close(&file);
			return;
		}
		if (!nothfs_root.dev) {
			kernel_print_log_variable("(UTILS)probe-file-reload: filesystem not mounted",
					NOT_DONE);
			virtual_filesystem_close(&file);
			return;
		}
		uint64_t clus = (uint64_t)(uintptr_t)file.node->fs_data;
		uint32_t sec_size = nothfs_root.superblock.sector_size;
		if (sec_size == 0)
			sec_size = NOTHFS_SECTOR_SIZE;
		uint64_t total_sectors = nothfs_root.superblock.total_sectors;
		if (clus == 0 || clus == UINT64_MAX || clus >= total_sectors) {
			kernel_print_log_variable("(UTILS)probe-file-reload: bad data cluster",
					NOT_DONE);
			virtual_filesystem_close(&file);
			return;
		}
		uint8_t *cluster = (uint8_t *)kernel_heap_malloc(sec_size);
		if (!cluster) {
			kernel_print_log_variable("(UTILS)probe-file-reload: out of memory",
					NOT_DONE);
			virtual_filesystem_close(&file);
			return;
		}
		uint64_t data_lba = nothfs_root.volume_start_lba + clus;
		if (nothfs_root.dev->read(nothfs_root.dev, data_lba, 1, cluster) != 0) {
			kernel_print_log_variable("(UTILS)probe-file-reload: couldn't read data cluster",
					NOT_DONE);
			kernel_heap_free(cluster);
			virtual_filesystem_close(&file);
			return;
		}
		uint64_t old_size = file.node->size;
		uint64_t new_size = shell_probe_file_size(cluster, sec_size);
		kernel_heap_free(cluster);
		int updated = noth_filesystem_update_size(file.node, new_size);
		if (updated < 0) {
			err_handle(updated, "noth_filesystem_update_size");
			virtual_filesystem_close(&file);
			return;
		}
		kprint(" ", WHITE); kprint(path, GREEN);
		kprint(" old_size=", WHITE); kernel_print_number(old_size, GREEN);
		kprint(" new_size=", WHITE); kernel_print_number(new_size, GREEN);
		kprint(new_size == old_size ? " (unchanged)\n" : " (updated)\n", WHITE);
		virtual_filesystem_close(&file);
	} else if (strcmp(cmd, "nothfs_vfs_test") == 0) {
		struct vfs_node_t *found = vfs_root->ops->lookup(vfs_root, "book.txt");
        if (found == NULL)
		{
			kprint("noth_filesystem_lookup failure!\n", PURPLE);
		    return;
        }
		/*we need a struct vfs_file_t whose node points to new the new node*/
		/*we made after successfully finding the nothfs_dirent*/
    	struct vfs_file_t file = {
			.node = found,
			.offset = 0
		};
		uint8_t buffer[1024];
		int rd = vfs_root->ops->read(&file, buffer, 0); /*since size if not currently used*/
		if (rd < 0)
			err_handle(rd, "noth_filesystem_read");
		if (rd != 0) {
			kprint("noth_filesystem_read failure!\n", PURPLE);
        }
		for (int i = 0; i < 512; ++i)
			kernel_print_number((uint64_t)buffer[i], WHITE);
		kernel_heap_free((void *)found);
	} else if (strcmp(cmd, "ncore") == 0){
		kernel_print_number((uint64_t)get_cpu_cores(), WHITE);
		kprint("\n", WHITE);
	} else if (strcmp(cmd, "arena-del") == 0) {
		AreanaDeinit(&global_arena);
		kprint("Deinitialized Toy Bump Arena\n", WHITE);
		return;
	} else {
        kprint("Unknown Command: ", PURPLE);
        kprint("'", PURPLE);
        kprint(cmd, PURPLE);
        kprint("'. Type 'help' for available commands. \n", PURPLE);
    }
}

void
shell_init(void)
{
    //kprint("shell_init: saved=", WHITE); kernel_print_hexadecimal((uint64_t)smap_saved, WHITE);
    //kprint(" count=", WHITE); kernel_print_number(smap_saved_count, WHITE);
    //kprint(" free=", WHITE); kernel_print_number(free_pages, WHITE);
    //kprint("\n", WHITE);
	memset(cmd_buf, 0, CMD_MAX_LEN);
    cmd_idx = 0;
	kprint("Noth% ", WHITE);
}

void
shell_update(void)
{
    char c= buffer_pop();
    if (!c) return; /* buffer empty */
	char *argv[16];/*max 16 arguments*/
	int argc = 0;/*argument counter*/
    if (c == '\n')
    {
        cmd_buf[cmd_idx] = '\0';
        char *curr = kernel_string_token(cmd_buf, " ");/*make whitespace the delimiter*/
        while (curr && argc < 16)/*make sure argv cannot overflow*/
        {
            argv[argc++] = curr;
            curr = kernel_string_token(NULL, " ");
        }
        kprint("\n", WHITE);
        execute_command(argc, argv);
        /* reset command line */
        cmd_idx = 0;
        memset(cmd_buf, 0, CMD_MAX_LEN);
        kprint("Noth% ", WHITE);
    } else if (c == '\b'){
        if (cmd_idx > 0)
        {
            cmd_idx--;
            cmd_buf[cmd_idx] = '\0';
            kprint("\b", WHITE); /* backspace */
        }
    } else {
        if (cmd_idx < CMD_MAX_LEN - 1)
        {
            cmd_buf[cmd_idx++] = c;
            /* print key to terminal */
            char str[2] = {c, '\0'};
            kprint(str, WHITE);
        }
    }
}
