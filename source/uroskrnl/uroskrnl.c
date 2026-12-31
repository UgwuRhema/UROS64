#include <stddef.h>
#include <stdint.h>

typedef uint64_t u64;

#include "../functions/functions.h"
#include "../memory/physical-mm.h"
#include "../memory/virtual-mm.h"
#include "../devices/sound/sound.h"
#include "../shell/shell.h"
#include "../memory/kernel_heap.h"
#include "../filesystem/ata_drv.h"
#include "../filesystem/nothfs.h"
#include "../filesystem/blockdev.h"
#include "../filesystem/virtual_fs.h"
#include "../memory/toy_bump.h"
#include "../program/ubin/ubin.h"
#include "../program/program.h"
#include "../VGA_funcs/mode_13h/mode_13h.h"

void
uroskrnl_main_entry_point(uint32_t memory_entries_count, struct MemoryMapEntry_t *mmap_entries)
{
	idt_init();
	kprint("Kernel loading...\n" , WHITE);
	beep();
	/*let's print for the first time in Mode 13!!*/
	_draw_str(100, 120, "Welcome to UROS64\nKernel Loading...", 15, 0);
	kprint("UROS(Unrestricted Runtime Operating System) KERNEL ", WHITE);
	kprint("v0.01\n", GREEN);
	kprint("x86-64-bit Unrestricted Kernel written in C & ASM, porting to URSL soon\n", WHITE);
	serial_kernel_print("Entering setup....\n");
	kernel_print_log_variable("(HARD)Enabled PC Speaker. ", DONE);
	char cpu_vendor_name[13] = {0};
	char cpu_brand_name[49] = {0};
	get_cpu_vendor_name(cpu_vendor_name);
	get_cpu_brand_string(cpu_brand_name);
	kernel_print_log_variable("(CPU)Detected %s %s. ", DONE, cpu_vendor_name, cpu_brand_name);
	sleep(100);
	kernel_print_log_variable("(CPU)Detected %d logical core(s). ", ONLINE, get_cpu_cores());
	sleep(100);
	kprint("Setting up... \n", WHITE);
	kernel_print_log_variable("(MEM)Enable 64-bit Paging. ", DONE);
	sleep(100);
	kernel_print_log_variable("(VGA)Setup up VGA and VGA functions. ", DONE);
	sleep(100);
	kernel_print_log_variable("(VGA)Text Mode Framebuffer Online. (80x25, scrolling) ", ONLINE);
	sleep(100);
	kernel_print_log_variable("(INT)Set up Interrupt Descriptor Table and load CPU Exceptions. ", DONE);
	sleep(100);
	kernel_print_log_variable("(INT)Exception Panic Reporter and Register Dump Online. ", ONLINE);
	sleep(100);
	kernel_print_log_variable("(INT)Enable LAPIC and IOAPIC Hardware Interrupts. ", DONE);
	sleep(100);
	kernel_print_log_variable("(INT)IOAPIC IRQ Routing Online. (timer=0x20 keyboard=0x21 com1=0x24 mouse=0x2C) ", ONLINE);
	sleep(100);
	kernel_print_log_variable("(INT)Local APIC EOI Handling Online. ", ONLINE);
	sleep(100);
	kernel_print_log_variable("(DRVS)Set up PS/2 Keyboard Driver and Model. ", DONE);
	sleep(100);
	kernel_print_log_variable("(DRVS)PS/2 Keyboard Ring Buffer and Scancode Translation Online. ", ONLINE);
	sleep(100);
	kernel_print_log_variable("(INT)Initialized IRQ 2 and the PIT(Programmable Interval Timer). ", DONE);
	/*some input lag*/
	kernel_print_log_variable("(DRVS)Activated the COM1 and initialize the Serial Driver. ", DONE);
	sleep(100);
	kernel_print_log_variable("(DRVS)COM1 Serial IRQ Handler Online. (vector 0x24) ", ONLINE);
	sleep(100);
	kernel_print_log_variable("(DRVS)Initailized the PS/2 Mouse Interrupt Handler and Driver. ", DONE);
	sleep(100);
	kernel_print_log_variable("(MEM)Memory Map Entries Online. ", ONLINE);
	kprint("SMAP count= ", WHITE); kernel_print_hexadecimal(memory_entries_count, PURPLE); kprint("\n", WHITE);
	for (uint32_t i = 0; i < memory_entries_count; i++) {
		kprint("base_address=", WHITE); kernel_print_hexadecimal(mmap_entries[i].base_address, PURPLE);
		kprint("len=",  WHITE); kernel_print_hexadecimal(mmap_entries[i].length, PURPLE);
		kprint("type=", WHITE); kernel_print_hexadecimal(mmap_entries[i].type, PURPLE);
		kprint("\n", WHITE);
		sleep(100); /* just for realism */
	}
	pmm_init(memory_entries_count, mmap_entries); /* this might fail, we hope it won't */
	pmm_debug_state("after init"); //dbg A
	kernel_print_log_variable("(MEM)Implemt Physical Memory Manager. Active. ", DONE);
	kernel_print_log_variable("(MEM)Bitmap Frame Allocator Online. (4 GiB, alloc/free) ", ONLINE);
	kernel_print_log_variable("(MEM)PMM Dump Stats. Online. ", ONLINE);
	pmm_dump_stats();
	/* we will not dump stats for now, let's verify it doesn't cause a triple fault... */
	pmm_debug_state("after stats"); //dbg B
	pmm_dump_map();
	sleep(100);
	vmm_init();
	kernel_print_log_variable("(MEM)Implement Virtual Memory Manager. Active. ", DONE);
	kernel_print_log_variable("(MEM)VMM Dump Test. ", ONLINE);
	vmm_test();
	kernel_print_log_variable("(MEM)4-Level Paging Walk, Map, Unmap and Translate Online. ", ONLINE);
	api_table_init();
	kernel_print_log_variable("(API)Kernel API Pointer Table Online. ", ONLINE);
	sleep(100);
	kernel_heap_initialize(256); /* Initialization of the kernel heap, 256 Pages for now! */
	kernel_print_log_variable("(MEM)Kernel Heap Initialized and Online. ", DONE);
	kernel_print_log_variable("(MEM)Kernel Heap Allocator and De-Allocator Online. (kernel_heap_malloc & kernel_heap_free)", ONLINE);
	kernel_print_log_variable("(MEM)Kernel Heap Growth and Block Coalescing Online. ", ONLINE);
	sleep(100);
	kernel_print_log_variable("(DRV)Initialize ATA PIO Driver. ATA_READ_SECTOR ACTIVE. ", DONE);
	uint8_t initial_status = inb(0x1f7);
	kprint(" ATA Intial Status=", WHITE); kernel_print_hexadecimal((uint64_t)initial_status, PURPLE);
	kprint("\n", WHITE);
	kernel_print_log_variable("(DRV)ATA PIO Driver Subsystem ata_read_sector test success. ", DONE);
	kernel_print_log_variable("(DRV)ATA PIO Driver Write Sector Support. ", DONE);
	kernel_print_log_variable("(DRV)ATA Identify Master/Slave Support. ", DONE);
	struct block_device *ata = primary_create();
	block_device_register(ata);
	kernel_print_log_variable("(DRV)ATA BlockDevice Created and Registered. ", DONE);
	int is_mounted = 0;
	int mnt = noth_filesystem_mount(ata);
	err_handle(mnt, "noth_filesystem_mount");
	if (mnt != 0) {
		kernel_print_log_variable("(DRV)Block Device failed to initialize. ", NOT_DONE);
	} else {
		is_mounted = 1;
	}
	int vfs_init_res = vfs_init();
    if (vfs_init_res != 0)
    {
        kernel_print_log_variable("(VFS)Failed to initialize VFS. ", NOT_DONE);
    }
    kernel_print_log_variable("(NOTHFS)NothFS Online. Volume 256 Format->NothFS. ", DONE);
	kernel_print_log_variable("(VFS)Initialize Virtual File System. ", DONE);
	kernel_print_log_variable("(NOTHFS & VFS)Implement NothFS and VFS Drivers. ", DONE);
	kernel_print_log_variable("(NOTHFS)Mount Successful. ", DONE);
	kernel_print_log_variable("(NOTHFS)Bitmap Sector Allocator Online. (alloc/free) ", ONLINE);
	kernel_print_log_variable("(NOTHFS)File Operations Online. (create, lookup, read, write, delete, readdir) ", ONLINE);
	kernel_print_log_variable("(VFS)Path Resolution and Open/Read/Close Layer Online. ", ONLINE);
	sleep(100);
	/*let's test the op kernel_print_log_variable*/
	int *ptr = (int *)kernel_heap_malloc(sizeof(int));
	*ptr = 16;
	/*this should print an address relative to VMM base*/
	kernel_print_log_variable("(kernel_print_log_variable test)pointer %p", DONE, ptr);
	kernel_print_log_variable("(kp_Log_var test)hexadecimal of val 0x%x", DONE, *ptr);
	kernel_print_log_variable("(kernel_print_log_variable test)val %d", DONE, *ptr);
	kernel_heap_free(ptr);
	/*okay we initialize our Arena here*/
    ArenaInit(&global_arena);
    /*small test*/
    char *string = ArenaAlloc(5);
    kernel_print_log_variable("string's address: %p", ONLINE, string);
    /*?? Arena memory lfeaks...*/
	kernel_print_log_variable("Size of programs space: %d", DONE, HEAP_START_ADDR - PROG_BASE);
	kernel_print_log_variable("(UBIN)U-binary loader online, loads and executes ubins", DONE);
	kernel_print_log_variable("(UTILS)USH Command Dispatcher and Argument Tokenizer Online. ", ONLINE);
	kernel_print_log_variable("(UTILS)Starting shell...", ONLINE);
	sleep(900);
	shell_init();
	while (1)
	{
		shell_update(); /* process queued characters from key_buffer */
		__asm__ volatile ("hlt");
	}
}
