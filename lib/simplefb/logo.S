/* SPDX-License-Identifier: GPL-2.0 */
/* Embedded boot logo, see CONFIG_SIMPLE_FB_LOGO_PATH */

	.section .rodata
	.balign 8
	.global simplefb_logo, simplefb_logo_end
simplefb_logo:
	.incbin CONFIG_SIMPLE_FB_LOGO_PATH
simplefb_logo_end:
