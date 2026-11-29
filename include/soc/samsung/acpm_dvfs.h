/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __SOC_SAMSUNG_ACPM_DVFS_H
#define __SOC_SAMSUNG_ACPM_DVFS_H

#include <linux/errno.h>
#include <linux/types.h>

#define ACPM_DVFS_MAX_LEVELS 32

enum acpm_dvfs_id {
	ACPM_DVFS_MIF,
	ACPM_DVFS_INT,
	ACPM_DVFS_CPUCL0,
	ACPM_DVFS_CPUCL1,
	ACPM_DVFS_G3D,
	ACPM_DVFS_AUD,
	ACPM_DVFS_CAM,
	ACPM_DVFS_DISP,
	ACPM_DVFS_CP,
	ACPM_DVFS_ID_MAX,
};

struct acpm_dvfs_freq_volt {
	unsigned int rate;
	unsigned int volt;
};

#if IS_ENABLED(CONFIG_EXYNOS_ACPM_DVFS)
int exynos_acpm_dvfs_set_rate(unsigned int id, unsigned int rate);
int exynos_acpm_dvfs_get_rate(unsigned int id, unsigned int *rate);
int exynos_acpm_dvfs_get_num_levels(unsigned int id);
int exynos_acpm_dvfs_get_table(unsigned int id,
			       struct acpm_dvfs_freq_volt *table,
			       unsigned int size);
#else
static inline int exynos_acpm_dvfs_set_rate(unsigned int id, unsigned int rate)
{
	return -ENODEV;
}

static inline int exynos_acpm_dvfs_get_rate(unsigned int id, unsigned int *rate)
{
	return -ENODEV;
}

static inline int exynos_acpm_dvfs_get_num_levels(unsigned int id)
{
	return -ENODEV;
}

static inline int exynos_acpm_dvfs_get_table(unsigned int id,
					     struct acpm_dvfs_freq_volt *table,
					     unsigned int size)
{
	return -ENODEV;
}
#endif

#endif /* __SOC_SAMSUNG_ACPM_DVFS_H */
