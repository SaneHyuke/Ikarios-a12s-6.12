// SPDX-License-Identifier: GPL-2.0
#include <linux/errno.h>
#include <linux/kernel.h>
#include <linux/string.h>
#include <linux/types.h>

#include <soc/samsung/acpm_dvfs.h>

#include <gpexbe_devicetree.h>
#include <gpexbe_clock.h>
#include <gpex_utils.h>
#include <gpex_debug.h>

#define ACPM_VCLK_TYPE 0x0b040000
#define ACPM_VCLK_MASK 0x0fff0000
#define ACPM_VCLK_ID_MASK 0x0000ffff

struct _clock_backend_info {
	int boot_clock;
	int max_clock_limit;
};

static struct _clock_backend_info pm_info;
static unsigned int cal_id;
static int num_levels;
static struct acpm_dvfs_freq_volt rate_volt[ACPM_DVFS_MAX_LEVELS];

int gpexbe_clock_get_level_num(void)
{
	return num_levels;
}

int gpexbe_clock_get_rate_asv_table(struct freq_volt *fv_array, int level_num)
{
	int i;
	int ret;

	if (!fv_array || level_num <= 0 || level_num > ACPM_DVFS_MAX_LEVELS)
		return -EINVAL;

	ret = exynos_acpm_dvfs_get_num_levels(cal_id & ACPM_VCLK_ID_MASK);
	if (ret < 0)
		return ret;
	if (ret != level_num)
		return -EINVAL;

	ret = exynos_acpm_dvfs_get_table(cal_id & ACPM_VCLK_ID_MASK, rate_volt,
					 level_num);
	if (ret < 0)
		return ret;
	if (ret != level_num)
		return -EIO;

	for (i = 0; i < level_num; i++) {
		fv_array[i].freq = rate_volt[i].rate;
		fv_array[i].volt = rate_volt[i].volt;
	}

	return level_num;
}

int gpexbe_clock_get_boot_freq(void)
{
	return pm_info.boot_clock;
}

int gpexbe_clock_get_max_freq(void)
{
	return pm_info.max_clock_limit;
}

int gpexbe_clock_set_rate(int clk)
{
	int ret;

	if (clk <= 0)
		return -EINVAL;

	gpex_debug_new_record(HIST_CLOCK);
	gpex_debug_record_prev_data(HIST_CLOCK, gpexbe_clock_get_rate());

	ret = exynos_acpm_dvfs_set_rate(cal_id & ACPM_VCLK_ID_MASK, clk);

	gpex_debug_record_time(HIST_CLOCK);
	gpex_debug_record_code(HIST_CLOCK, ret);
	gpex_debug_record_new_data(HIST_CLOCK, clk);

	if (ret)
		gpex_debug_incr_error_cnt(HIST_CLOCK);

	return ret;
}

int gpexbe_clock_get_rate(void)
{
	unsigned int rate;
	int ret;

	ret = exynos_acpm_dvfs_get_rate(cal_id & ACPM_VCLK_ID_MASK, &rate);
	return ret ? 0 : rate;
}

int gpexbe_clock_init(void)
{
	unsigned int id;
	unsigned int rate;
	int ret;

	cal_id = gpexbe_devicetree_get_int(g3d_cmu_cal_id);
	if ((cal_id & ACPM_VCLK_MASK) != ACPM_VCLK_TYPE)
		return -EINVAL;
	id = cal_id & ACPM_VCLK_ID_MASK;
	if (id != ACPM_DVFS_G3D)
		return -EINVAL;

	ret = exynos_acpm_dvfs_get_num_levels(id);
	if (ret <= 0)
		return ret < 0 ? ret : -ENODEV;
	if (ret > ACPM_DVFS_MAX_LEVELS)
		return -EINVAL;
	num_levels = ret;

	ret = exynos_acpm_dvfs_get_table(id, rate_volt, num_levels);
	if (ret != num_levels)
		return ret < 0 ? ret : -EIO;

	ret = exynos_acpm_dvfs_get_rate(id, &rate);
	if (ret)
		return ret;
	pm_info.boot_clock = rate;
	pm_info.max_clock_limit = rate_volt[0].rate;
	if (!pm_info.boot_clock || !pm_info.max_clock_limit)
		return -ENODEV;

	gpex_utils_get_exynos_context()->pm_info = &pm_info;

	return 0;
}

void gpexbe_clock_term(void)
{
	cal_id = 0;
	num_levels = 0;
	pm_info.boot_clock = 0;
	pm_info.max_clock_limit = 0;
	memset(rate_volt, 0, sizeof(rate_volt));
}
