/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Board files registration framework
 * Copyright (c) 2024, Ivaylo Ivanov <ivo.ivanov.ivanov1@gmail.com>
 */
#ifndef BOARD_H_
#define BOARD_H_

#include <stddef.h>
#include <drivers/framework.h>

struct board_ops {
	int (*early_init)(void);
	int (*late_init)(void);
};

/* Identity map with caches on (aarch64); regions 2 MB aligned */
enum mmu_type { MMU_NORMAL, MMU_NORMAL_NC, MMU_DEVICE };

struct mmu_region {
	unsigned long base;
	unsigned long size;
	enum mmu_type type;
};

struct mmu_range {
	unsigned long start;
	unsigned long end;
};

struct board_data {
	const char *name;
	struct board_ops ops;
	const struct device *devices;
	size_t num_devices;
	unsigned int quirks;
	const struct mmu_region *mmu_regions;
	size_t num_mmu_regions;
};

void arch_mmu_enable(const struct mmu_region *regions, unsigned long n);
void arch_mmu_clean(const struct mmu_range *ranges, unsigned long n);

#endif /* BOARD_H_ */
