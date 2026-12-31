#include "physical-mm.h"
#include "../VGA_funcs/mode_13h/mode_13h.h"
#include "../VGA_funcs/VGA.h"

/* 128 KiB in .bss */
static uint8_t pmm_bitmap[BITMAP_SIZE];

/* important bitmap helpers */
static inline void bitmap_set(uint64_t i) { pmm_bitmap[i >> 3] |= (1u << (i & 7)); }
static inline void bitmap_clear(uint64_t i) { pmm_bitmap[i >> 3] &= ~(1u<<(i & 7)); }
static inline int bitmap_test(uint64_t i) { return (pmm_bitmap[i >> 3] >> (i & 7)) & 1; }

/* we will add these to the linker script */
extern char __kernel_start[];
extern char __kernel_end[];

static uint64_t free_pages = 0;
static struct MemoryMapEntry_t *smap_saved = NULL;
static uint32_t smap_saved_count = 0;
static uint64_t pmm_canary = 0xdeadbeef;

void
pmm_init(uint32_t count, struct MemoryMapEntry_t *entries)
{
	_print("pmm_init: count=", WHITE); _print_number(count, WHITE);
	_print(" entries=", WHITE); _print_hexadecimal((uint64_t)entries, WHITE);
	_print("\n", WHITE);
	/* save entries state, not for anything in particular */
	smap_saved = entries;
	smap_saved_count = count;
	/* everything is used by default */
	for (uint64_t i = 0; i < BITMAP_SIZE; ++i) *(pmm_bitmap + i) = 0xff;
	for (uint32_t i = 0; i < count; ++i)
	{
		if (entries[i].type != 1) continue; /* type 1 means available RAM per E820/BIOS memory map*/
		uint64_t start = (*(entries + i)).base_address;
		uint64_t end = (*(entries + i)).base_address + (*(entries + i)).length;
		if (start >= MAX_PHYS_ADDR) continue;
		if (end > MAX_PHYS_ADDR) end = MAX_PHYS_ADDR;
		/* we now align page...start up and end down */
		start = (start + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
		end = end & ~(PAGE_SIZE - 1);
		for (uint64_t a = start; a < end; a += PAGE_SIZE)
		{
			bitmap_clear(a / PAGE_SIZE);
			free_pages++;
		}
	}
	/* here we now re-reserve non-free memory... */
	/* first 1mb, BIOS, VGA, IVT, BDA, and also uboot(out bootloader), page tables... */
	for (uint64_t a = 0; a < 0x100000; a += PAGE_SIZE)
	{
		if (!bitmap_test(a / PAGE_SIZE)) { bitmap_set(a /PAGE_SIZE); free_pages--; }
	}
	/* kernel image itself */
	uint64_t kstart = (uint64_t)__kernel_start;
	uint64_t kend = (uint64_t)__kernel_end;
	kstart &= ~(PAGE_SIZE - 1);
	kend = (kend + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
	for (uint64_t a = kstart; a < kend; a += PAGE_SIZE)
	{
		if (!bitmap_test(a / PAGE_SIZE)) { bitmap_set(a / PAGE_SIZE); free_pages--; }
	}
    _print("pmm_init END: saved=", WHITE); _print_hexadecimal((uint64_t)smap_saved, WHITE);
    _print(" count=", WHITE); _print_number(smap_saved_count, WHITE);
    _print(" free=", WHITE); _print_number(free_pages, WHITE);
    _print("\n", WHITE);
}

void *
pmm_alloc(void)
{
	for (uint64_t i = 0; i < TOTAL_PAGES; ++i)
	{
		if (!bitmap_test(i))
		{
			bitmap_set(i);
			free_pages--;
			return (void*)(i * PAGE_SIZE);
		}
	}
	return NULL;
}

void
pmm_free(void *page)
{
	uint64_t i = (uint64_t)page / PAGE_SIZE;
	if (i >= TOTAL_PAGES) return;
	if (bitmap_test(i))
	{
		bitmap_clear(i);
		free_pages++;
	}
}

/* this method should be self explanatory */
void
pmm_dump_stats(void)
{
	_print("PMM: total pages = ", WHITE);
	_print_hexadecimal(TOTAL_PAGES, GREEN);
	_print("\nPMM: free pages = ", WHITE);
	_print_hexadecimal(free_pages, GREEN);
	_print("\n", WHITE);
	/* let's try some tests here */
	void *a = pmm_alloc();
	void *b = pmm_alloc();
	pmm_free(a);
	void *c = pmm_alloc();
	_print("PMM: alloc a = ", WHITE); _print_hexadecimal((uint64_t)a, GREEN);
	_print("  b = ", WHITE); _print_hexadecimal((uint64_t)b, GREEN);
	_print("  c = ", WHITE); _print_hexadecimal((uint64_t)c, GREEN);
	_print("\n", WHITE);
	if (a == c && a != b) _print("PMM: self-test OK\n", GREEN);
	else _print("PMM: self-test FAILED\n", GREEN);
	/*the test pages must go back to the allocator, otherwise every boot
	 *permanently leaks two frames*/
	pmm_free(b);
	pmm_free(c);
}

static void
kprint_size(uint64_t bytes)
{
    if (bytes >= (1ULL << 30)) {
        uint64_t gb_whole = bytes >> 30;
        uint64_t gb_frac  = (bytes >> 20) & 0x3FF;   /* 0..1023 */
        uint64_t tenths   = (gb_frac * 10) / 1024;   /* 0..9 */
        _print_number(gb_whole, WHITE);
        _print(".", WHITE);
        _print_number(tenths, WHITE);
        _print(" GB", WHITE);
    } else if (bytes >= (1ULL << 20)) {
        _print_number(bytes >> 20, WHITE);
        _print(" MB", WHITE);
    } else if (bytes >= (1ULL << 10)) {
        _print_number(bytes >> 10, WHITE);
        _print(" KB", WHITE);
    } else {
        _print_number(bytes, WHITE);
        _print(" B", WHITE);
    }
}

void
pmm_dump_map(void)
{
	_print("dump_map: ptr=", WHITE); _print_hexadecimal((uint64_t)smap_saved, WHITE);
	_print(" count=", WHITE); _print_number(smap_saved_count, WHITE);
	_print(" free=", WHITE); _print_number(free_pages, WHITE);
	_print("\n", WHITE);
    _print("Memory Map\n", GREEN);
    /* Compute installed usable RAM from SMAP */
    uint64_t usable_bytes = 0;
    uint32_t usable_regions = 0;
    for (uint32_t i = 0; i < smap_saved_count; ++i) {
		if (smap_saved[i].type != 1) continue;
		uint64_t start = smap_saved[i].base_address;
		uint64_t end = smap_saved[i].base_address + smap_saved[i].length;
		if (end > MAX_PHYS_ADDR) end = MAX_PHYS_ADDR;
		if (start >= end) continue;
		usable_bytes += end - start;
		usable_regions++;
    }
    /* Summary */
    _print("Bitmap covers:  ", WHITE);
    kprint_size(TOTAL_PAGES * PAGE_SIZE);
    _print(" (", WHITE); _print_number(TOTAL_PAGES, WHITE); _print(" pages)\n", WHITE);
    _print("Installed RAM:  ", WHITE);
    kprint_size(usable_bytes);
    _print(" (", WHITE); _print_number(usable_bytes / PAGE_SIZE, WHITE); _print(" pages)\n", WHITE);
    _print("Free:           ", WHITE);
    kprint_size(free_pages * PAGE_SIZE);
    _print(" (", WHITE); _print_number(free_pages, WHITE); _print(" pages)\n", WHITE);
    _print("Used/Reserved:  ", WHITE);
    kprint_size((TOTAL_PAGES - free_pages) * PAGE_SIZE);
    _print(" (", WHITE); _print_number(TOTAL_PAGES - free_pages, WHITE); _print(" pages)\n", WHITE);
    /* Per-region dump */
    _print("\nSMAP regions (", WHITE);
    _print_number(smap_saved_count, WHITE);
    _print(" total, ", WHITE);
    _print_number(usable_regions, WHITE);
    _print(" usable):\n", WHITE);
    for (uint32_t i = 0; i < smap_saved_count; ++i) {
        struct MemoryMapEntry_t *e = &smap_saved[i];
        if (e->type == 1) _print("  [usable]   ", GREEN);
        else              _print("  [reserved] ", WHITE);
        _print_hexadecimal(e->base_address, WHITE);
        _print(" - ", WHITE);
        _print_hexadecimal(e->base_address + e->length, WHITE);
        _print("  ", WHITE);
        kprint_size(e->length);
        _print("\n", WHITE);
    }
}

/*  i need this debug function... */
void
pmm_debug_state(const char *tag)
{
    _print("[", WHITE); _print(tag, WHITE); _print("] ", WHITE);
    _print("saved=", WHITE); _print_hexadecimal((uint64_t)smap_saved, WHITE);
    _print(" count=", WHITE); _print_number(smap_saved_count, WHITE);
    _print(" free=", WHITE); _print_number(free_pages, WHITE);
    _print(" canary=", WHITE); _print_hexadecimal(pmm_canary, WHITE);
    _print("\n", WHITE);
}

uint64_t
pmm_total_pages(void)
{
	return TOTAL_PAGES;
}

uint64_t
pmm_free_page_count(void)
{
	return free_pages;
}

uint64_t
pmm_used_page_count(void)
{
	return TOTAL_PAGES - free_pages;
}

/*usable RAM reported by the BIOS SMAP, capped at MAX_PHYS_ADDR*/
uint64_t
pmm_installed_bytes(void)
{
	uint64_t usable = 0;
	for (uint32_t i = 0; i < smap_saved_count; ++i)
	{
		if (smap_saved[i].type != 1) continue;
		uint64_t start = smap_saved[i].base_address;
		uint64_t end = start + smap_saved[i].length;
		if (end > MAX_PHYS_ADDR) end = MAX_PHYS_ADDR;
		if (start >= end) continue;
		usable += end - start;
	}
	return usable;
}

void
smap_info(void)
{
	_print("SMAP count= ", WHITE); _print_hexadecimal(smap_saved_count, PURPLE); _print("\n", WHITE);
	for (uint32_t i = 0; i < smap_saved_count; i++) {
		_print("base_address=", WHITE); _print_hexadecimal(smap_saved[i].base_address, PURPLE);
		_print("len=",  WHITE); _print_hexadecimal(smap_saved[i].length, PURPLE);
		_print("type=", WHITE); _print_hexadecimal(smap_saved[i].type, PURPLE);
		_print("\n", WHITE);
	}
}
