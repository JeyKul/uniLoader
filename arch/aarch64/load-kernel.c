// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2022, Ivaylo Ivanov <ivo.ivanov.ivanov1@gmail.com>
 * Copyright (c) 2026, Igor Belwon <igor.belwon@mentallysanemainliners.org>
 */

#include <main/boot.h>
#include <string.h>
#include <board.h>

extern char _image_start[], kernel[], dtb[], _stack_end[];

void arch_load_kernel(void* kernel, void* dt, void* ramdisk)
{
	memcpy((void*)CONFIG_PAYLOAD_ENTRY, kernel, (unsigned long) &kernel_size);
#ifndef CONFIG_RAMDISK_NO_COPY
	__optimized_memcpy((void*)CONFIG_RAMDISK_ENTRY, ramdisk, (unsigned long) &ramdisk_size);
#endif

	/* Kernel, ramdisk and the DTB (fdt_buf or the embedded one) */
	const struct mmu_range clean[] = {
		{ CONFIG_PAYLOAD_ENTRY, CONFIG_PAYLOAD_ENTRY + (unsigned long)&kernel_size },
#ifndef CONFIG_RAMDISK_NO_COPY
		{ CONFIG_RAMDISK_ENTRY, CONFIG_RAMDISK_ENTRY + (unsigned long)&ramdisk_size },
#endif
		{ (unsigned long)dtb, (unsigned long)_stack_end },
	};
	arch_mmu_clean(clean, sizeof(clean) / sizeof(clean[0]));

	load_kernel_and_jump(dt, 0, 0, 0, (void*)CONFIG_PAYLOAD_ENTRY);
}
