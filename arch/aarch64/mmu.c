// SPDX-License-Identifier: GPL-2.0-only
/*
 * Identity-mapped MMU for EL1, so copies and framebuffer writes run with
 * caches instead of as Device-nGnRnE accesses.
 *
 * Only regions the board lists get mapped (2 MB blocks, 1 GB where aligned);
 * everything else is invalid, so nothing speculates into firmware carveouts.
 */

#include <board.h>
#include <lib/debug.h>

#define MAIR_DEVICE	0x00UL	/* Device-nGnRnE */
#define MAIR_NORMAL	0xffUL	/* Normal, write-back RW-allocate */
#define MAIR_NORMAL_NC	0x44UL	/* Normal, non-cacheable */

#define PTE_BLOCK	(1UL << 0)
#define PTE_TABLE	(3UL << 0)
#define PTE_ATTR(i)	((unsigned long)(i) << 2)
#define PTE_SH_INNER	(3UL << 8)
#define PTE_AF		(1UL << 10)
#define PTE_PXN		(1UL << 53)
#define PTE_UXN		(1UL << 54)

#define SZ_2M		0x200000UL
#define SZ_1G		0x40000000UL

/* 33-bit VA (8 GB): translation starts at level 1 with 8 entries */
#define VA_BITS		33
#define L1_ENTRIES	(1 << (VA_BITS - 30))
#define NUM_L2		8

#define SCTLR_M		(1UL << 0)
#define SCTLR_A		(1UL << 1)
#define SCTLR_C		(1UL << 2)
#define SCTLR_I		(1UL << 12)
#define SCTLR_WXN	(1UL << 19)

static unsigned long l1[512] __attribute__((aligned(4096)));
static unsigned long l2[NUM_L2][512] __attribute__((aligned(4096)));
static int l2_used;
static int mmu_on;

extern char _image_start[], kernel[], dtb[], _stack_end[];

static unsigned long block_attrs(int type)
{
	switch (type) {
	case MMU_DEVICE:
		return PTE_ATTR(0) | PTE_AF | PTE_PXN | PTE_UXN;
	case MMU_NORMAL_NC:
		return PTE_ATTR(2) | PTE_AF | PTE_SH_INNER;
	default:
		return PTE_ATTR(1) | PTE_AF | PTE_SH_INNER;
	}
}

static int map_region(const struct mmu_region *r)
{
	unsigned long addr = r->base, end = r->base + r->size;
	unsigned long attrs = block_attrs(r->type);

	if ((addr | end) & (SZ_2M - 1) || end > (1UL << VA_BITS))
		return -1;

	while (addr < end) {
		unsigned long *l1e = &l1[addr >> 30];

		if (!(addr & (SZ_1G - 1)) && end - addr >= SZ_1G && !*l1e) {
			*l1e = addr | attrs | PTE_BLOCK;
			addr += SZ_1G;
			continue;
		}
		if (!*l1e) {
			if (l2_used == NUM_L2)
				return -1;
			*l1e = (unsigned long)l2[l2_used++] | PTE_TABLE;
		} else if ((*l1e & 3) != 3) {
			return -1;	/* overlaps a 1 GB block */
		}
		((unsigned long *)(*l1e & ~0xfffUL))[(addr >> 21) & 511] =
			addr | attrs | PTE_BLOCK;
		addr += SZ_2M;
	}
	return 0;
}

static void dcache_range(unsigned long start, unsigned long end, int clean)
{
	unsigned long ctr, line;

	asm volatile("mrs %0, ctr_el0" : "=r"(ctr));
	line = 4UL << ((ctr >> 16) & 0xf);
	for (start &= ~(line - 1); start < end; start += line) {
		if (clean)
			asm volatile("dc civac, %0" :: "r"(start) : "memory");
		else
			asm volatile("dc ivac, %0" :: "r"(start) : "memory");
	}
	asm volatile("dsb sy" ::: "memory");
}

void arch_mmu_enable(const struct mmu_region *regions, unsigned long n)
{
	unsigned long mair, tcr, sctlr;

	if (!n)
		return;

	for (unsigned long i = 0; i < n; i++)
		if (map_region(&regions[i]))
			return;	/* stay uncached rather than half-mapped */

	/*
	 * Everything so far was written uncached (the relocated image, bss,
	 * stack, page tables): drop any stale lines before caches see them.
	 * The kernel blob is not relocated (see reloc.S), so skip it.
	 */
	dcache_range((unsigned long)_image_start, (unsigned long)kernel, 0);
	dcache_range((unsigned long)dtb, (unsigned long)_stack_end, 0);

	mair = MAIR_DEVICE | (MAIR_NORMAL << 8) | (MAIR_NORMAL_NC << 16);
	tcr = (64 - VA_BITS)		/* T0SZ */
	    | (1UL << 8) | (1UL << 10)	/* IRGN0, ORGN0: WB WA */
	    | (3UL << 12)		/* SH0: inner shareable */
	    | (0UL << 14)		/* TG0: 4 KB */
	    | (1UL << 23)		/* EPD1: no TTBR1 walks */
	    | (2UL << 32);		/* IPS: 40 bits */

	asm volatile(
		"msr mair_el1, %0\n"
		"msr tcr_el1, %1\n"
		"msr ttbr0_el1, %2\n"
		"isb\n"
		"tlbi vmalle1\n"
		"dsb sy\n"
		"isb\n"
		:: "r"(mair), "r"(tcr), "r"(l1) : "memory");

	/*
	 * Previous firmware may leave WXN set (writable = never executable,
	 * and all of our RAM is writable) or alignment checks on.
	 */
	asm volatile("mrs %0, sctlr_el1" : "=r"(sctlr));
	sctlr &= ~(SCTLR_WXN | SCTLR_A);
	sctlr |= SCTLR_M | SCTLR_C | SCTLR_I;
	asm volatile("ic iallu\ndsb sy\nisb\n"
		     "msr sctlr_el1, %0\nisb" :: "r"(sctlr) : "memory");
	mmu_on = 1;
}

/*
 * Clean what the next stage reads to PoC. The MMU itself is switched off
 * in load_kernel_and_jump, which uses no stack (the stack is dirty in cache).
 */
void arch_mmu_clean(const struct mmu_range *ranges, unsigned long n)
{
	if (!mmu_on)
		return;

	for (unsigned long i = 0; i < n; i++)
		dcache_range(ranges[i].start, ranges[i].end, 1);
}
