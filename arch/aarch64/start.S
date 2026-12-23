/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2022, Ivaylo Ivanov <ivo.ivanov.ivanov1@gmail.com>
 */
#include "asmdefs.h"

#ifdef CONFIG_LINUX_KRNL_HEADER_IMG
#include "linux-kernel-image-header.h"
#endif

.section .text

#if defined(CONFIG_LINUX_KRNL_HEADER_IMG) && !defined(CONFIG_POSITION_INDEPENDENT)
_head:
	linux_image_header _start

_stack_base:
	.quad 0x0

_stack_size:
	.quad _stack_end

.align 4
#endif
ENTRY(_start)
	/* Keep the previous bootloader's x0 (its DTB, if it passed one) */
	mov	x19, x0

	/* Set up the base address for the stack */
	adrp    x0, _stack_end      /* Load page of the _stack_end symbol */
	add     x0, x0, #:lo12:_stack_end  /* Add the offset within the page */

	/* Set up the stack pointer (SP) */
	mov sp, x0

	/* Zero BSS section */
	adrp    x0, __bss_start
	add     x0, x0, #:lo12:__bss_start
	adrp    x1, __bss_end
	add     x1, x1, #:lo12:__bss_end
1:
	cmp     x0, x1
	b.ge    2f
	str     xzr, [x0], #8
	b       1b
2:

	/* Fall through */
	adrp    x0, dtb             /* Load page of dtb */
	add     x0, x0, #:lo12:dtb  /* Add offset within the page */
	adrp    x1, kernel          /* Load page of kernel */
	add     x1, x1, #:lo12:kernel /* Add offset within the page */
#ifdef CONFIG_POSITION_INDEPENDENT
	/* reloc.S leaves the kernel blob where we were loaded (x21 = old _start) */
	adrp	x5, _start
	add	x5, x5, #:lo12:_start
	sub	x5, x21, x5
	add	x1, x1, x5
#endif
#ifndef CONFIG_RAMDISK_NO_COPY
	adrp    x2, ramdisk          /* Load page of kernel */
	add     x2, x2, #:lo12:ramdisk /* Add offset within the page */
#endif
	mov	x3, x19

	/* Boot timing: reloc entry, load address, after relocation */
	adrp	x4, uniloader_ts
	add	x4, x4, #:lo12:uniloader_ts
	stp	x20, x21, [x4]
	str	x22, [x4, #16]

	bl main
END(_start)

ENTRY(load_kernel_and_jump)
	/* Boot protocol: MMU and caches off (no-op if they already are) */
	mrs	x5, sctlr_el1
	mov	x6, #(1 << 0) | (1 << 2)	/* M, C */
	orr	x6, x6, #(1 << 12)		/* I */
	bic	x5, x5, x6
	msr	sctlr_el1, x5
	isb
	ic	iallu
	tlbi	vmalle1
	dsb	sy
	isb
	br	x4
END(load_kernel_and_jump)

