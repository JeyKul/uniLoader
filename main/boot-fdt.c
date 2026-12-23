// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2026, Igor Belwon <igor.belwon@mentallysanemainliners.org>
 */

#include <drivers/ramdisk-handler.h>
#include <lib/debug.h>
#include <lib/libfdt/libfdt.h>
#include <main/main.h>
#include <string.h>

static char fdt_buf[CONFIG_FDT_BUF_SIZE];

/* Is [addr, addr + size) in a /memory range and outside /reserved-memory? */
static int fdt_plain_ram(const void *fdt, unsigned long addr, unsigned long size)
{
	const fdt64_t *reg;
	int node, len, i, in_ram = 0;

	fdt_for_each_subnode(node, fdt, 0) {
		const char *type = fdt_getprop(fdt, node, "device_type", NULL);

		if (!type || strcmp(type, "memory"))
			continue;
		reg = fdt_getprop(fdt, node, "reg", &len);
		for (i = 0; reg && i < len / 16; i++) {
			unsigned long base = fdt64_ld(&reg[2 * i]);
			unsigned long end = base + fdt64_ld(&reg[2 * i + 1]);

			if (addr >= base && addr + size <= end)
				in_ram = 1;
		}
	}
	if (!in_ram)
		return 0;

	node = fdt_path_offset(fdt, "/reserved-memory");
	if (node < 0)
		return 1;
	fdt_for_each_subnode(i, fdt, node) {
		reg = fdt_getprop(fdt, i, "reg", &len);
		if (reg && len >= 16) {
			unsigned long base = fdt64_ld(&reg[0]);
			unsigned long end = base + fdt64_ld(&reg[1]);

			if (addr < end && addr + size > base)
				return 0;
		}
	}
	return 1;
}

/* Take /chosen/kaslr-seed from the DTB the previous bootloader passed */
static void copy_kaslr_seed(void *fdt)
{
	const void *bl = bootloader_dt;
	const void *seed;
	int node, len;

	if (!fdt_plain_ram(fdt, (unsigned long)bl, sizeof(struct fdt_header)) ||
	    fdt_check_header(bl) ||
	    !fdt_plain_ram(fdt, (unsigned long)bl, fdt_totalsize(bl))) {
		printk(KERN_INFO, "no bootloader dtb, no kaslr seed\n");
		return;
	}

	node = fdt_path_offset(bl, "/chosen");
	seed = node < 0 ? NULL : fdt_getprop(bl, node, "kaslr-seed", &len);
	if (!seed || len != 8) {
		printk(KERN_INFO, "bootloader dtb has no kaslr seed\n");
		return;
	}

	node = fdt_path_offset(fdt, "/chosen");
	/* MMU is off: no unaligned 64-bit access to the source DTB */
	if (node >= 0)	/* Linux wipes kaslr-seed after use; keep a copy */
		fdt_setprop_u64(fdt, node, "uniloader,bl-kaslr-seed",
				fdt64_ld(seed));
	if (node >= 0 &&
	    !fdt_setprop_u64(fdt, node, "kaslr-seed", fdt64_ld(seed)))
		printk(KERN_INFO, "kaslr seed from bootloader dtb\n");
}

void patch_dtb(void** dt)
{
	int ret;

	ret = ramdisk_handler_patch_dtb(*dt, &fdt_buf, sizeof(fdt_buf));
	if (ret != 0) {
		printk(KERN_ERR, "failed to patch dtb\n");
		return;
	}
	*dt = &fdt_buf;

	/* Record where the previous bootloader's DTB was, for debugging */
	ret = fdt_path_offset(fdt_buf, "/chosen");
	if (ret >= 0)
		fdt_setprop_u64(fdt_buf, ret, "uniloader,bl-dtb",
				(unsigned long)bootloader_dt);

	copy_kaslr_seed(fdt_buf);

	ret = fdt_path_offset(fdt_buf, "/chosen");
	asm volatile("isb; mrs %0, cntvct_el0" : "=r"(uniloader_ts[5]));
	if (ret >= 0) {
		fdt_setprop_u64(fdt_buf, ret, "uniloader,ts", uniloader_ts[0]);
		for (int i = 1; i < 7; i++)
			fdt_appendprop_u64(fdt_buf, ret, "uniloader,ts", uniloader_ts[i]);
	}
}
