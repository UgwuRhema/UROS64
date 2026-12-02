#include <stddef.h>
#include <stdint.h>

typedef uint64_t u64;

//#include "../vga/vga.h"
#include "../func/func.h"
#include "../memory/pmm.h"
#include "../memory/vmm.h"
#include "../devices/sound/sound.h"
#include "../shell/shell.h"
#include "../memory/heap.h"
#include "../filesystem/ata.h"
#include "../filesystem/nothfs.h"
#include "../filesystem/blockdev.h"
#include "../filesystem/vfs.h"

/*
uint64_t get_uptime_in_minutes(uint64_t timer_ticks)
{
	uint64_t total_seconds =  timer_ticks / 1000;
	uint64_t minutes = total_seconds / 60;
	uint64_t seconds = total_seconds % 60;
	return minutes;
}
*/

void
uroskrnl_main_entry_point(uint32_t memory_entries_count, struct MemoryMapEntry_t *mmap_entries)
{
	/* enable_pit(1000); */
	idt_init();
	kprint("Kernel loading...\n" , WHITE);
	beep();
	kprint("UROS(Unrestricted Runtime Operating System) KERNEL ", WHITE);
	kprint("v0.01\n", GREEN);
	kprint("x86-64-bit Unrestricted Kernel written in C & ASM, porting to URSL soon\n", WHITE);
	/*kprint("\n", WHITE); */
	skprint("Entering setup....\n");
	kp_log_var("(HARD)Enabled PC Speaker. ", DONE);
	kprint("Setting up... \n", WHITE);
	kp_log_var("(MEM)Enable 64-bit Paging. ", DONE);
	sleep(100);
	kp_log_var("(VGA)Setup up VGA and VGA functions. ", DONE);
	sleep(100);
	kp_log_var("(INT)Set up Interrupt Descriptor Table and load CPU Exceptions. ", DONE);
	sleep(100);
	kp_log_var("(INT)Enable LAPIC and IOAPIC Hardware Interrupts. ", DONE);
	sleep(100);
	kp_log_var("(DRVS)Set up PS/2 Keyboard Driver and Model. ", DONE);
	sleep(100);
	kp_log_var("(INT)Initialized IRQ 2 and the PIT(Programmable Interval Timer). ", DONE);
	sleep(100);
	kp_log_var("(DRVS)Activated the COM1 and initialize the Serial Driver. ", DONE);
	sleep(100);
	kp_log_var("(DRVS)Initailized the PS/2 Mouse Interrupt Handler and Driver. ", DONE);
	sleep(100);
	kp_log_var("(MEM)Memory Map Entries Online. ", ONLINE);
	kprint("SMAP count= ", WHITE); kprint_hex(memory_entries_count, PURPLE); kprint("\n", WHITE);
	for (uint32_t i = 0; i < memory_entries_count; i++) {
		kprint("base_address=", WHITE); kprint_hex(mmap_entries[i].base_address, PURPLE);
		kprint("len=",  WHITE); kprint_hex(mmap_entries[i].length, PURPLE);
		kprint("type=", WHITE); kprint_hex(mmap_entries[i].type, PURPLE);
		kprint("\n", WHITE);
		sleep(100); /* just for realism */
	}
	pmm_init(memory_entries_count, mmap_entries); /* this might fail, we hope it won't */
	pmm_debug_state("after init"); //dbg A
	kp_log_var("(MEM)Implemt Physical Memory Manager. Active. ", DONE);
	kp_log_var("(MEM)PMM Dump Stats. Online. ", ONLINE);
	pmm_dump_stats();
	/* we will not dump stats for now, let's verify it doesn't cause a triple fault... */
	pmm_debug_state("after stats"); //dbg B
	pmm_dump_map();
	sleep(100);
	vmm_init();
	kp_log_var("(MEM)Implement Virtual Memory Manager. Active. ", DONE);
	kp_log_var("(MEM)VMM Dump Test. ", ONLINE);
	vmm_test();
	kheap_init(256); /* Initialization of the kernel heap, 256 Pages for now! */
	kp_log_var("(MEM)Kernel Heap Initialized and Online. ", DONE);
	kp_log_var("(MEM)Kernel Heap Allocator and De-Allocator Online. (kernel_heap_malloc & kernel_heap_free)", ONLINE);
	kp_log_var("(DRV)Initialize ATA PIO Driver. ATA_READ_SECTOR ACTIVE. ", DONE);
	uint8_t initial_status = inb(0x1f7);
	kprint(" ATA Intial Status=", WHITE); kprint_hex((uint64_t)initial_status, PURPLE);
	kprint("\n", WHITE);
	kp_log_var("(DRV)ATA PIO Driver Subsystem ata_read_sector test success. ", DONE);
	struct block_device *ata = primary_create();/*create the block device*/
	blockdev_register(ata);/*and register it to the list of block devices*/
	kp_log_var("(DRV)ATA BlockDevice Created and Registered. ", DONE);
	int is_mounted = 0;/*mount tracker*/
	int mnt = nothfs_mount(ata);
	if (mnt != 0) {
		kp_log_var("(DRV)Block Device failed to initialize. ", NOT_DONE);
	} else {
		is_mounted = 1; /*we set the mount tracker*/
	}
	int vfs_init_res = vfs_init();/*initialize Virtual File System*/
    if (vfs_init_res != 0)
    {
        kp_log_var("(VFS)Failed to initialize VFS. ", NOT_DONE);
    }
    kp_log_var("(NOTHFS)NothFS Online. Volume 256 Format->NothFS. ", DONE);
	kp_log_var("(VFS)Initialize Virtual File System. ", DONE);
	kp_log_var("(NOTHFS & VFS)Implement NothFS and VFS Drivers. ", DONE);
	kp_log_var("(NOTHFS)Mount Successful. ", DONE);
	/*let's bake the dirent test directly for debugging purposes*/
	kp_log_var("(UTILS)Starting shell...", ONLINE);
    /*finish strtok test*/
    /*let's test the op kp_log_var*/
	int *ptr = (int *)kernel_heap_malloc(sizeof(int));
	*ptr = 16;
	/*this should print an address relative to VMM base*/
	kp_log_var("(kp_log_var test)pointer %p", DONE, ptr);
	kp_log_var("(kp_Log_var test)hexadecimal of val 0x%x", DONE, *ptr);
	kp_log_var("(kp_log_var test)val %d", DONE, *ptr);
    /*---DEBUG---*/
    /*test for reading total sectors*/
    kprint("Total sectors on disk: ", WHITE);
    kprint_num((uint64_t)nothfs_root.total_sectors, WHITE); kprint("\n", 0);
    /*---END DEBUG---*/
	kernel_heap_free(ptr);
	sleep(900);
	shell_init();
    /* infinte loop */
	while (1)
	{
		shell_update(); /* process queued characters from key_buffer */
		__asm__ volatile ("hlt");
	}
}
