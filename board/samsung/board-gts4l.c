// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 Ryo "evilMyQueen" Yamada
 * <evilMyQueen@mainlining.org>
 */

#include <board.h>
#include <util.h>
#include <drivers/framework.h>
#include <lib/simplefb.h>

#define UART_BASE                       0x0c1b0000UL

#define UARTDM_SR                       0x00a4
#define UARTDM_CR                       0x00a8
#define UARTDM_ISR                      0x00b4
#define UARTDM_NCF_TX                   0x0040
#define UARTDM_TF                       0x0100

#define UARTDM_SR_TX_EMPTY              (1U << 3)
#define UARTDM_ISR_TX_READY             (1U << 7)
#define UARTDM_CR_CMD_RESET_TX_READY    (3U << 8)

static inline unsigned int mmio_read32(unsigned long addr)
{
    return *(volatile unsigned int *)addr;
}

static inline void mmio_write32(unsigned long addr, unsigned int value)
{
    *(volatile unsigned int *)addr = value;
}

#ifdef CONFIG_EARLYCON
static void uart_putc(char ch)
{
    unsigned int timeout = 1000000;
    unsigned int sr;
    unsigned int isr;
    int ready = 0;

    while (timeout--) {
        sr = mmio_read32(UART_BASE + UARTDM_SR);
        isr = mmio_read32(UART_BASE + UARTDM_ISR);

        if ((sr & UARTDM_SR_TX_EMPTY) ||
            (isr & UARTDM_ISR_TX_READY)) {
            ready = 1;
            break;
        }
    }

    /*
     * If this UART was not left usable by firmware, suppress this byte
     * rather than hanging uniLoader in a polling loop.
     */
    if (!ready)
        return;

    mmio_write32(UART_BASE + UARTDM_CR,
                 UARTDM_CR_CMD_RESET_TX_READY);
    mmio_write32(UART_BASE + UARTDM_NCF_TX, 1);
    mmio_write32(UART_BASE + UARTDM_TF,
                 (unsigned int)(unsigned char)ch);
}

void uart_puts(const char *s)
{
    while (*s) {
        if (*s == '\n')
            uart_putc('\r');

        uart_putc(*s++);
    }
}
#endif

static struct video_info gts4l_fb = {
    .format = FB_FORMAT_ARGB8888,
    .width = 2560,
    .height = 1600,
    .stride = 4,
    .scale = 1,
    .address = (void *)0x9d400000,
};

static const struct device gts4l_devices[] = {
    { "simplefb", &gts4l_fb, "fb" },
};

/*
 * RAM uniLoader touches, all plain RAM in Samsung's map: S-Boot's load
 * area and DTB (0x800e8000, 0x84800000; ss_plog starts at 0x84b00000),
 * the kernel/initrd area after rkp, and the top bank (relocation target).
 */
static const struct mmu_region gts4l_mmu[] = {
    { 0x00000000, 0x80000000, MMU_DEVICE },
    { 0x80000000, 0x04a00000, MMU_NORMAL },
    { 0x9d400000, 0x02400000, MMU_NORMAL_NC },	/* splash_region */
    { 0xa0800000, 0x1f600000, MMU_NORMAL },	/* to 0xbfe00000 */
    { 0x100000000, 0x7e400000, MMU_NORMAL },	/* to 0x17e400000 */
};

struct board_data board_ops = {
    .name = "samsung-gts4l",
    .ops = {
    },
    .devices = gts4l_devices,
    .num_devices = ARRAY_SIZE(gts4l_devices),
    .quirks = 0,
    .mmu_regions = gts4l_mmu,
    .num_mmu_regions = ARRAY_SIZE(gts4l_mmu),
};
