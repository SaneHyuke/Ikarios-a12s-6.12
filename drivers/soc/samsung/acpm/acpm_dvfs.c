// SPDX-License-Identifier: GPL-2.0
#include <linux/bits.h>
#include <asm/barrier.h>
#include <linux/err.h>
#include <linux/errno.h>
#include <linux/io.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/sizes.h>

#include <soc/samsung/acpm_dvfs.h>
#include <soc/samsung/acpm_ipc_ctrl.h>

#include "acpm_ipc.h"

#define FREQ_REQ 0
#define FREQ_GET 1
#define ACPM_DVFS_ID_MASK GENMASK(15, 0)

struct fvmap_header {
	u8 dvfs_type;
	u8 num_of_lv;
	u8 num_of_members;
	u8 num_of_pll;
	u8 num_of_mux;
	u8 num_of_div;
	u16 gearratio;
	u8 init_lv;
	u8 num_of_gate;
	u8 reserved[2];
	u16 block_addr[3];
	u16 o_members;
	u16 o_ratevolt;
	u16 o_tables;
};

static_assert(sizeof(struct fvmap_header) == 24, "invalid ACPM FVMap header layout");

struct acpm_dvfs_data {
	unsigned int channel_id;
	void __iomem *fvmap;
	resource_size_t fvmap_size;
	struct acpm_dvfs_freq_volt table[ACPM_DVFS_MAX_LEVELS];
	unsigned int num_levels;
};

static struct acpm_dvfs_data acpm_dvfs;
static bool acpm_dvfs_ready;
static DEFINE_MUTEX(acpm_dvfs_lock);

static bool acpm_dvfs_is_ready(void)
{
	/* Pair with smp_store_release() in acpm_dvfs_probe(). */
	return smp_load_acquire(&acpm_dvfs_ready);
}

static bool acpm_dvfs_id_valid(unsigned int id)
{
	return (id & ~ACPM_DVFS_ID_MASK) == 0 &&
	       (id & ACPM_DVFS_ID_MASK) < ACPM_DVFS_ID_MAX;
}

static int acpm_dvfs_load_fvmap(unsigned int id)
{
	const unsigned int header_size = sizeof(struct fvmap_header);
	const unsigned int entry_size = sizeof(struct acpm_dvfs_freq_volt);
	struct fvmap_header __iomem *header;
	unsigned int header_offset;
	unsigned int table_offset;
	unsigned int num_levels;
	unsigned int previous_rate = UINT_MAX;
	unsigned int i;

	if (!acpm_dvfs_id_valid(id))
		return -EINVAL;

	header_offset = id * header_size;
	if (header_offset > acpm_dvfs.fvmap_size ||
	    header_size > acpm_dvfs.fvmap_size - header_offset)
		return -EINVAL;

	header = acpm_dvfs.fvmap + header_offset;
	num_levels = readb(&header->num_of_lv);
	table_offset = readw(&header->o_ratevolt);
	if (!num_levels || num_levels > ACPM_DVFS_MAX_LEVELS)
		return -EINVAL;
	if (table_offset > acpm_dvfs.fvmap_size ||
	    num_levels * entry_size > acpm_dvfs.fvmap_size - table_offset)
		return -EINVAL;

	for (i = 0; i < num_levels; i++) {
		unsigned int offset = table_offset + i * entry_size;
		unsigned int rate = readl(acpm_dvfs.fvmap + offset);
		unsigned int volt = readl(acpm_dvfs.fvmap + offset + sizeof(u32));

		if (!rate || rate > previous_rate)
			return -EINVAL;
		acpm_dvfs.table[i].rate = rate;
		acpm_dvfs.table[i].volt = volt;
		previous_rate = rate;
	}

	acpm_dvfs.num_levels = num_levels;
	return 0;
}

int exynos_acpm_dvfs_set_rate(unsigned int id, unsigned int rate)
{
	struct ipc_config config;
	unsigned int command[4] = { id, rate, FREQ_REQ, 0 };

	if (!acpm_dvfs_is_ready())
		return -EPROBE_DEFER;
	if (!acpm_dvfs_id_valid(id) || !rate)
		return -EINVAL;

	config.cmd = command;
	config.response = true;
	config.indirection = false;
	return acpm_ipc_send_data(acpm_dvfs.channel_id, &config);
}
EXPORT_SYMBOL_GPL(exynos_acpm_dvfs_set_rate);

int exynos_acpm_dvfs_get_rate(unsigned int id, unsigned int *rate)
{
	struct ipc_config config;
	unsigned int command[4] = { id, 0, FREQ_GET, 0 };
	int ret;

	if (!rate)
		return -EINVAL;
	if (!acpm_dvfs_is_ready())
		return -EPROBE_DEFER;
	if (!acpm_dvfs_id_valid(id))
		return -EINVAL;

	config.cmd = command;
	config.response = true;
	config.indirection = false;
	ret = acpm_ipc_send_data(acpm_dvfs.channel_id, &config);
	if (ret)
		return ret;
	if (!command[1])
		return -EIO;

	*rate = command[1];
	return 0;
}
EXPORT_SYMBOL_GPL(exynos_acpm_dvfs_get_rate);

int exynos_acpm_dvfs_get_num_levels(unsigned int id)
{
	int ret;

	if (!acpm_dvfs_is_ready())
		return -EPROBE_DEFER;
	if (!acpm_dvfs_id_valid(id))
		return -EINVAL;
	if (id != ACPM_DVFS_G3D)
		return -EOPNOTSUPP;

	mutex_lock(&acpm_dvfs_lock);
	ret = acpm_dvfs.num_levels;
	mutex_unlock(&acpm_dvfs_lock);
	return ret;
}
EXPORT_SYMBOL_GPL(exynos_acpm_dvfs_get_num_levels);

int exynos_acpm_dvfs_get_table(unsigned int id,
			       struct acpm_dvfs_freq_volt *table,
			       unsigned int size)
{
	unsigned int num_levels;
	int ret;

	if (!table || !size)
		return -EINVAL;

	ret = exynos_acpm_dvfs_get_num_levels(id);
	if (ret < 0)
		return ret;

	mutex_lock(&acpm_dvfs_lock);
	if (size < acpm_dvfs.num_levels) {
		mutex_unlock(&acpm_dvfs_lock);
		return -ENOSPC;
	}
	num_levels = acpm_dvfs.num_levels;
	memcpy(table, acpm_dvfs.table, num_levels * sizeof(*table));
	mutex_unlock(&acpm_dvfs_lock);

	return num_levels;
}
EXPORT_SYMBOL_GPL(exynos_acpm_dvfs_get_table);

static int acpm_dvfs_probe(struct platform_device *pdev)
{
	void __iomem *sram;
	resource_size_t sram_size;
	unsigned int channel_size;
	unsigned int fvmap_offset;
	int ret;

	sram = acpm_ipc_get_sram(pdev->dev.of_node, &sram_size);
	if (IS_ERR(sram))
		return PTR_ERR(sram);

	ret = of_property_read_u32(pdev->dev.of_node, "fvmap-offset", &fvmap_offset);
	if (ret)
		return ret;
	if (fvmap_offset > sram_size ||
	    sizeof(struct fvmap_header) > sram_size - fvmap_offset)
		return -EINVAL;

	acpm_dvfs.fvmap = sram + fvmap_offset;
	acpm_dvfs.fvmap_size = min_t(resource_size_t, sram_size - fvmap_offset, SZ_8K);
	ret = acpm_dvfs_load_fvmap(ACPM_DVFS_G3D);
	if (ret)
		return ret;

	ret = acpm_ipc_request_channel(pdev->dev.of_node, NULL,
				       &acpm_dvfs.channel_id, &channel_size);
	if (ret)
		return ret;
	if (channel_size != 4 * sizeof(u32))
		return -EINVAL;
	ret = acpm_ipc_set_ch_mode(pdev->dev.of_node, true);
	if (ret)
		return ret;

	/* Publish the initialized FVMap and channel to all callers. */
	smp_store_release(&acpm_dvfs_ready, true);
	dev_info(&pdev->dev, "ACPM DVFS ready with %u G3D levels\n",
		 acpm_dvfs.num_levels);
	return 0;
}

static const struct of_device_id acpm_dvfs_of_match[] = {
	{ .compatible = "samsung,exynos-acpm-dvfs" },
	{ }
};
MODULE_DEVICE_TABLE(of, acpm_dvfs_of_match);

static struct platform_driver acpm_dvfs_driver = {
	.probe = acpm_dvfs_probe,
	.driver = {
		.name = "exynos-acpm-dvfs",
		.of_match_table = acpm_dvfs_of_match,
	},
};
module_platform_driver(acpm_dvfs_driver);

MODULE_LICENSE("GPL");
