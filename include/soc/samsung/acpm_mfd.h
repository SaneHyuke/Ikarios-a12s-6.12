/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __SOC_SAMSUNG_ACPM_MFD_H
#define __SOC_SAMSUNG_ACPM_MFD_H

#include <linux/kconfig.h>
#include <linux/of.h>
#include <linux/errno.h>
#include <linux/types.h>

#define SHIFT_BYTE 8
#define SHIFT_REG 0
#define SHIFT_TYPE 8
#define SHIFT_FUNC 0
#define SHIFT_DEST 8
#define SHIFT_CNT 8
#define SHIFT_WRITE_VAL 8
#define SHIFT_UPDATE_VAL 8
#define SHIFT_UPDATE_MASK 16
#define SHIFT_RETURN 24
#define SHIFT_BULK_VAL SHIFT_BYTE
#define SHIFT_CHANNEL 12

#define MASK_BYTE 0xff
#define MASK_REG MASK_BYTE
#define MASK_TYPE 0xf
#define MASK_FUNC MASK_BYTE
#define MASK_DEST MASK_BYTE
#define MASK_CNT MASK_BYTE
#define MASK_WRITE_VAL MASK_BYTE
#define MASK_UPDATE_VAL MASK_BYTE
#define MASK_UPDATE_MASK MASK_BYTE
#define MASK_RETURN MASK_BYTE
#define MASK_BULK_VAL MASK_BYTE
#define MASK_CHANNEL 0xf

#define set_protocol(data, protocol) ((data & MASK_##protocol) << SHIFT_##protocol)
#define set_bulk_protocol(data, protocol, n) \
	((data & MASK_##protocol) << (SHIFT_##protocol * (n)))
#define read_protocol(data, protocol) ((data >> SHIFT_##protocol) & MASK_##protocol)
#define read_bulk_protocol(data, protocol, n) \
	((data >> (SHIFT_##protocol * (n))) & MASK_##protocol)

enum mfd_func {
	FUNC_READ,
	FUNC_WRITE,
	FUNC_UPDATE,
	FUNC_BULK_READ,
	FUNC_BULK_WRITE,
};

#if IS_ENABLED(CONFIG_EXYNOS_ACPM)
int exynos_acpm_read_reg(struct device_node *acpm_mfd_node, u8 channel,
			 u16 type, u8 reg, u8 *dest);
int exynos_acpm_bulk_read(struct device_node *acpm_mfd_node, u8 channel,
			  u16 type, u8 reg, int count, u8 *buf);
int exynos_acpm_write_reg(struct device_node *acpm_mfd_node, u8 channel,
			  u16 type, u8 reg, u8 value);
int exynos_acpm_bulk_write(struct device_node *acpm_mfd_node, u8 channel,
			   u16 type, u8 reg, int count, u8 *buf);
int exynos_acpm_update_reg(struct device_node *acpm_mfd_node, u8 channel,
			   u16 type, u8 reg, u8 value, u8 mask);
#else
static inline int exynos_acpm_read_reg(struct device_node *acpm_mfd_node,
				       u8 channel, u16 type, u8 reg, u8 *dest)
{
	return -ENODEV;
}

static inline int exynos_acpm_bulk_read(struct device_node *acpm_mfd_node,
					u8 channel, u16 type, u8 reg, int count,
					u8 *buf)
{
	return -ENODEV;
}

static inline int exynos_acpm_write_reg(struct device_node *acpm_mfd_node,
					u8 channel, u16 type, u8 reg, u8 value)
{
	return -ENODEV;
}

static inline int exynos_acpm_bulk_write(struct device_node *acpm_mfd_node,
					 u8 channel, u16 type, u8 reg, int count,
					 u8 *buf)
{
	return -ENODEV;
}

static inline int exynos_acpm_update_reg(struct device_node *acpm_mfd_node,
					 u8 channel, u16 type, u8 reg, u8 value,
					 u8 mask)
{
	return -ENODEV;
}
#endif

#endif
