// SPDX-License-Identifier: GPL-2.0
#include <linux/errno.h>
#include <linux/module.h>
#include <soc/samsung/acpm_ipc_ctrl.h>
#include <soc/samsung/acpm_mfd.h>

static int exynos_acpm_transaction(struct device_node *np, unsigned int command[4])
{
	struct ipc_config config = {
		.cmd = command,
		.response = true,
	};
	unsigned int channel_id, size;
	int ret;

	ret = acpm_ipc_request_channel(np, NULL, &channel_id, &size);
	if (ret)
		return ret;
	if (size != sizeof(command[0]) * 4) {
		ret = -EINVAL;
		goto release;
	}
	ret = acpm_ipc_set_ch_mode(np, true);
	if (ret)
		goto release;
	ret = acpm_ipc_send_data(channel_id, &config);
release:
	acpm_ipc_release_channel(np, channel_id);
	return ret;
}

static int exynos_acpm_status(unsigned int command[4])
{
	return read_protocol(command[1], RETURN) ? -EIO : 0;
}

int exynos_acpm_read_reg(struct device_node *np, u8 channel, u16 type,
			 u8 reg, u8 *dest)
{
	unsigned int command[4] = { };
	int ret;

	if (!dest)
		return -EINVAL;
	command[0] = set_protocol(type, TYPE) | set_protocol(reg, REG) |
		     set_protocol(channel, CHANNEL);
	command[1] = set_protocol(FUNC_READ, FUNC);
	ret = exynos_acpm_transaction(np, command);
	if (ret)
		return ret;
	ret = exynos_acpm_status(command);
	if (ret)
		return ret;
	*dest = read_protocol(command[1], DEST);
	return 0;
}
EXPORT_SYMBOL_GPL(exynos_acpm_read_reg);

int exynos_acpm_bulk_read(struct device_node *np, u8 channel, u16 type,
			  u8 reg, int count, u8 *buf)
{
	unsigned int command[4] = { };
	int i, ret;

	if (!buf || count < 1 || count > 8)
		return -EINVAL;
	command[0] = set_protocol(type, TYPE) | set_protocol(reg, REG) |
		     set_protocol(channel, CHANNEL);
	command[1] = set_protocol(FUNC_BULK_READ, FUNC) |
		     set_protocol(count, CNT);
	ret = exynos_acpm_transaction(np, command);
	if (ret)
		return ret;
	ret = exynos_acpm_status(command);
	if (ret)
		return ret;
	for (i = 0; i < count; i++) {
		if (i < 4)
			buf[i] = read_bulk_protocol(command[2], BULK_VAL, i);
		else
			buf[i] = read_bulk_protocol(command[3], BULK_VAL, i - 4);
	}
	return 0;
}
EXPORT_SYMBOL_GPL(exynos_acpm_bulk_read);

int exynos_acpm_write_reg(struct device_node *np, u8 channel, u16 type,
			  u8 reg, u8 value)
{
	unsigned int command[4] = { };
	int ret;

	command[0] = set_protocol(type, TYPE) | set_protocol(reg, REG) |
		     set_protocol(channel, CHANNEL);
	command[1] = set_protocol(FUNC_WRITE, FUNC) |
		     set_protocol(value, WRITE_VAL);
	ret = exynos_acpm_transaction(np, command);
	if (ret)
		return ret;
	return exynos_acpm_status(command);
}
EXPORT_SYMBOL_GPL(exynos_acpm_write_reg);

int exynos_acpm_bulk_write(struct device_node *np, u8 channel, u16 type,
			   u8 reg, int count, u8 *buf)
{
	unsigned int command[4] = { };
	int i, ret;

	if (!buf || count < 1 || count > 8)
		return -EINVAL;
	command[0] = set_protocol(type, TYPE) | set_protocol(reg, REG) |
		     set_protocol(channel, CHANNEL);
	command[1] = set_protocol(FUNC_BULK_WRITE, FUNC) |
		     set_protocol(count, CNT);
	for (i = 0; i < count; i++) {
		if (i < 4)
			command[2] |= set_bulk_protocol(buf[i], BULK_VAL, i);
		else
			command[3] |= set_bulk_protocol(buf[i], BULK_VAL, i - 4);
	}
	ret = exynos_acpm_transaction(np, command);
	if (ret)
		return ret;
	return exynos_acpm_status(command);
}
EXPORT_SYMBOL_GPL(exynos_acpm_bulk_write);

int exynos_acpm_update_reg(struct device_node *np, u8 channel, u16 type,
			   u8 reg, u8 value, u8 mask)
{
	unsigned int command[4] = { };
	int ret;

	command[0] = set_protocol(type, TYPE) | set_protocol(reg, REG) |
		     set_protocol(channel, CHANNEL);
	command[1] = set_protocol(FUNC_UPDATE, FUNC) |
		     set_protocol(value, UPDATE_VAL) |
		     set_protocol(mask, UPDATE_MASK);
	ret = exynos_acpm_transaction(np, command);
	if (ret)
		return ret;
	return exynos_acpm_status(command);
}
EXPORT_SYMBOL_GPL(exynos_acpm_update_reg);

MODULE_LICENSE("GPL");
