/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __CPIF_CP_POWER_H
#define __CPIF_CP_POWER_H

#include <linux/device.h>
#include <linux/regmap.h>
#include <linux/mfd/syscon.h>

int mif_cp_power_init(struct device *dev);
int mif_cp_pmu_read(unsigned int reg, unsigned int *val);
int mif_cp_pmu_write(unsigned int reg, unsigned int val);
int cal_cp_status(void);
int cal_cp_init(void);
int cal_cp_reset_assert(void);
int cal_cp_reset_release(void);
int cal_cp_enable_dump_pc_no_pg(void);
int cal_cp_disable_dump_pc_no_pg(void);

#endif
