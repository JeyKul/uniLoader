/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025, Ivaylo Ivanov <ivo.ivanov.ivanov1@gmail.com>
 */
#include "asmdefs.h"

#ifdef CONFIG_LINUX_KRNL_HEADER_IMG
#include "linux-kernel-image-header.h"
#endif

.extern _reloc_size
.extern _start

ENTRY_ALIAS(_head)
#ifdef CONFIG_LINUX_KRNL_HEADER_IMG
	linux_image_header _reloc_entry
#else
	adr	x1, _relocated_uni
	b	 _reloc_entry
#endif

ENTRY_ALIAS(_rel_stack_base)
	.quad _start

ENTRY_ALIAS(_rel_stack_size)
	.quad _reloc_size

ENTRY_ALIAS( _reloc_entry)
	mrs	x20, cntvct_el0
	adr	x4, _start
	mov	x21, x4
	ldr	x5, _rel_stack_base
	cmp	x4, x5
	beq	_entry

	/*
	 * Copy everything except the kernel blob: the MMU is still off here,
	 * so a 46 MB copy takes over a second. main() copies the kernel once,
	 * with caches on, straight from where we were loaded.
	 */
	adr	x6, kernel
	sub	x6, x6, x4		/* _start .. kernel */
	bl	_copy
	ldr	x5, =dtb
	ldr	x7, =_start
	sub	x4, x5, x7
	add	x4, x4, x21		/* runtime dtb (beyond adr range) */
	ldr	x6, =_reloc_end
	sub	x6, x6, x5		/* dtb .. _reloc_end */
	bl	_copy
	ldr	x5, _rel_stack_base
	b	_entry

_copy:
	ldp	x2, x3, [x4], #16
	stp	x2, x3, [x5], #16
	subs	x6, x6, #16
	b.ne	_copy
	ret

_entry:
	mrs	x22, cntvct_el0
	br	x5

_dead: /* we should never get here */
	b	_dead

	.ltorg

ENTRY_ALIAS(_relocated_uni)
