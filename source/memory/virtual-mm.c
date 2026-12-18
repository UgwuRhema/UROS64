#include "virtual-mm.h"
#include "../VGA_funcs/VGA.h"

static u64 *kernel_pml4; /* whatever CR3 points at after boot */

void 
vmm_init(void)
{
	__asm__ volatile ("mov %%cr3, %0" : "=r"(kernel_pml4));
	/* kernel_pml4 is a physica address: identity map means it's also virtual */
}

/* walk to the page table one level above the final PT */
/* allocate intermediate tables on demand */
static u64 *
walk_to_page_table(u64 virt, int create)
{
	u64 *pml4 = (u64 *)kernel_pml4;
	u64 *pdpt;
	u64 *pd;
	u64 *pt;
	u64 i4 = PML4_IDX(virt);
	u64 i3 = PDPT_IDX(virt);
	u64 i2 = PD_IDX(virt);
	/* Page Map Level 4 Entry */
	if (!(pml4[i4] & PTE_PRESENT))
	{
		if (!create) return NULL;
		u64 *new = pmm_alloc();
		if (!new) return NULL;
		for (int j = 0; j < 512; ++j) new[j] = 0;
		pml4[i4] = (u64)new | PTE_PRESENT | PTE_WRITABLE;
	}
	/* Page Directory Pointer Table */
	pdpt = (u64 *)(pml4[i4] & ~0xfffULL);
	if (!(pdpt[i3] & PTE_PRESENT))
	{
		if (!create) return NULL;
		u64 *new = pmm_alloc();
		if (!new) return NULL;
		for (int j = 0; j < 512; ++j) new[j] = 0;
		pdpt[i3] = (u64)new | PTE_PRESENT | PTE_WRITABLE;
	}
	/* Page Directory */
	pd = (u64 *)(pdpt[i3] & ~0xfffULL);
	if (pd[i2] & PTE_HUGE)
	{
		/* this VA is covered by a huge page */
		return NULL;
	}
	if (!(pd[i2] & PTE_PRESENT))
	{
		if (!create) return NULL;
		u64 *new = pmm_alloc();
		if (!new) return NULL;
		for (int j = 0; j < 512; ++j) new[j] = 0;
		pd[i2] = (u64)new | PTE_PRESENT | PTE_WRITABLE;
	}
	/* Page Table */
	pt = (u64 *)(pd[i2] & ~0xfffULL);
	return pt;
}

/* this should be accurate */
int
vmm_map(u64 virt, u64 phys, u64 flags)
{
	u64 *pt = walk_to_page_table(virt, 1);
	if (!pt) return -1;
	pt[PT_IDX(virt)] = phys | flags | PTE_PRESENT;
	__asm__ volatile ("invlpg (%0)" :: "r"(virt));
	return 0;/*success*/
}

void
vmm_unmap(u64 virt)
{
	u64 *pt = walk_to_page_table(virt, 0);
	if (pt)
	{
		pt[PT_IDX(virt)] = 0;
	}
	__asm__ volatile ("invlpg (%0)" :: "r"(virt));
}

u64 
vmm_translate(u64 virt)
{
	/* stuff */
	u64 *pt = walk_to_page_table(virt, 0);
	if (pt)
		return (pt[PT_IDX(virt)] & ~0xfffULL);
	return 0;
}

void
vmm_test(void)
{
	kprint("Starting the VMM TEST!\n", PURPLE);
	void *phys = pmm_alloc(); /* a physical address */
	u64 virt = VMM_BASE + 0x1000;
	kprint("phys=", WHITE); kernel_print_hexadecimal((u64)phys, GREEN); kprint("\n", WHITE);
	kprint("virt=", WHITE); kernel_print_hexadecimal(virt, PURPLE); kprint("\n", WHITE);
	vmm_map(virt, (u64)phys, PTE_WRITABLE);
	kprint("translated=", WHITE); kernel_print_hexadecimal(vmm_translate(virt), GREEN);
	kprint("\n", WHITE);
	*(volatile u64 *)virt = 0xCAFEBABE12345678ULL;
	kprint("readback=", WHITE);
	kernel_print_hexadecimal(*(volatile u64 *)virt, PURPLE); kprint("\n", WHITE);
	if (*(volatile u64 *)virt == 0xCAFEBABE12345678ULL)
	{
		kprint("VMM: pass\n", GREEN);
	} else {
		kprint("VMM: fail\n", PURPLE);
	}
	vmm_unmap(virt);
	pmm_free(phys);
}
