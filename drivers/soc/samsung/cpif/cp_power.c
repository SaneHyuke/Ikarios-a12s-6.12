// SPDX-License-Identifier: GPL-2.0
/* Exynos 3830 CP power sequence, ported from the A12s CAL reference. */
#include <linux/delay.h>
#include <linux/err.h>
#include <linux/mfd/syscon.h>
#include <linux/of.h>
#include <linux/regmap.h>
#include <linux/soc/samsung/exynos-pmu.h>
#include "cp_power.h"

#define CP_CONFIGURATION	0x3000
#define CP_STATUS		0x3004
#define CP_OPTION		0x300c
#define CP_CTRL_S		0x3014
#define CP_OUT			0x3020
#define CP_IN			0x3024
#define CP_INT_EN		0x3044
#define MIF_CTRL		0x3810
#define TOP_OUT		0x3920
#define TCXO_BUF_CTRL		0x3b78
#define VGPIO_TX_MONITOR	0x1700

static struct regmap *cp_pmu;
static struct regmap *cp_vgpio;

int mif_cp_power_init(struct device *dev)
{
	cp_pmu = exynos_get_pmu_regmap();
	if (IS_ERR(cp_pmu))
		return PTR_ERR(cp_pmu);

	cp_vgpio = syscon_regmap_lookup_by_phandle(dev->of_node,
						    "samsung,vgpio-syscon");
	if (IS_ERR(cp_vgpio))
		return PTR_ERR(cp_vgpio);

	return 0;
}

int mif_cp_pmu_read(unsigned int reg, unsigned int *val)
{
	if (!cp_pmu)
		return -ENODEV;
	return regmap_read(cp_pmu, reg, val);
}

int mif_cp_pmu_write(unsigned int reg, unsigned int val)
{
	if (!cp_pmu)
		return -ENODEV;
	return regmap_write(cp_pmu, reg, val);
}

static int cp_wait(struct regmap *map, unsigned int reg, unsigned int mask,
		   bool set)
{
	unsigned int val;
	int i, ret;

	for (i = 0; i < 5000; i++) {
		ret = regmap_read(map, reg, &val);
		if (ret)
			return ret;
		if (!!(val & mask) == set)
			return 0;
		udelay(1);
	}
	return -ETIMEDOUT;
}

static int cp_set(unsigned int reg, unsigned int mask, unsigned int val)
{
	if (!cp_pmu)
		return -ENODEV;
	return regmap_update_bits(cp_pmu, reg, mask, val);
}

int cal_cp_status(void)
{
	unsigned int val;

	if (mif_cp_pmu_read(CP_STATUS, &val))
		return 0;
	return !!(val & BIT(0));
}

int cal_cp_init(void)
{
	int ret;

	if (!cp_vgpio)
		return -ENODEV;
	ret = cp_set(CP_CTRL_S, BIT(3), BIT(3));
	if (ret)
		return ret;
	ret = cp_set(CP_OPTION, BIT(3), BIT(3));
	if (ret)
		return ret;
	udelay(3);
	ret = cp_set(TOP_OUT, BIT(1), BIT(1));
	if (ret)
		return ret;
	ret = cp_wait(cp_vgpio, VGPIO_TX_MONITOR, BIT(29), true);
	if (ret)
		return ret;
	udelay(1000);
	ret = cp_set(CP_CONFIGURATION, BIT(0), BIT(0));
	if (ret)
		return ret;
	ret = cp_wait(cp_pmu, CP_STATUS, BIT(0), true);
	if (ret)
		return ret;
	return cp_wait(cp_pmu, CP_IN, BIT(4), true);
}

int cal_cp_reset_assert(void)
{
	int ret = cp_set(CP_CONFIGURATION, BIT(0), 0);

	return ret ?: cp_wait(cp_pmu, CP_STATUS, BIT(0), false);
}

int cal_cp_reset_release(void)
{
	int ret;

	if (!cp_vgpio)
		return -ENODEV;
	ret = cp_set(CP_OPTION, BIT(3), BIT(3));
	if (ret)
		return ret;
	ret = cp_wait(cp_pmu, MIF_CTRL, BIT(0), true);
	if (ret)
		return ret;
	ret = cp_set(TCXO_BUF_CTRL, BIT(0), BIT(0));
	if (ret)
		return ret;
	ret = cp_set(TOP_OUT, BIT(1), BIT(1));
	if (ret)
		return ret;
	ret = cp_wait(cp_vgpio, VGPIO_TX_MONITOR, BIT(29), true);
	if (ret)
		return ret;
	udelay(1000);
	ret = cp_set(CP_CONFIGURATION, BIT(0), BIT(0));
	if (ret)
		return ret;
	ret = cp_wait(cp_pmu, CP_STATUS, BIT(0), true);
	if (ret)
		return ret;
	ret = cp_set(CP_INT_EN, BIT(3), BIT(3));
	if (ret)
		return ret;
	ret = cp_set(CP_INT_EN, BIT(5), BIT(5));
	if (ret)
		return ret;
	return cp_wait(cp_pmu, CP_IN, BIT(4), true);
}

int cal_cp_enable_dump_pc_no_pg(void)
{
	return cp_set(CP_OUT, BIT(16), BIT(16));
}

int cal_cp_disable_dump_pc_no_pg(void)
{
	return cp_set(CP_OUT, BIT(16), 0);
}
