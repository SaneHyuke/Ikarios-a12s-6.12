/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __SOC_SAMSUNG_ACPM_IPC_CTRL_H
#define __SOC_SAMSUNG_ACPM_IPC_CTRL_H

#include <linux/kconfig.h>
#include <linux/of.h>
#include <linux/errno.h>
#include <linux/types.h>

typedef void (*ipc_callback)(unsigned int *cmd, unsigned int size);

struct ipc_config {
	unsigned int *cmd;
	unsigned int *indirection_base;
	unsigned int indirection_size;
	bool response;
	bool indirection;
};

#define ACPM_IPC_PROTOCOL_SEQ_NUM 16

#if IS_ENABLED(CONFIG_EXYNOS_ACPM)
int acpm_ipc_request_channel(struct device_node *np, ipc_callback handler,
			     unsigned int *id, unsigned int *size);
int acpm_ipc_release_channel(struct device_node *np, unsigned int channel_id);
int acpm_ipc_send_data(unsigned int channel_id, struct ipc_config *cfg);
int acpm_ipc_send_data_sync(unsigned int channel_id, struct ipc_config *cfg);
int acpm_ipc_set_ch_mode(struct device_node *np, bool polling);
#else
static inline int acpm_ipc_request_channel(struct device_node *np, ipc_callback handler,
					   unsigned int *id, unsigned int *size)
{
	return -ENODEV;
}

static inline int acpm_ipc_release_channel(struct device_node *np,
					   unsigned int channel_id)
{
	return -ENODEV;
}

static inline int acpm_ipc_send_data(unsigned int channel_id, struct ipc_config *cfg)
{
	return -ENODEV;
}

static inline int acpm_ipc_send_data_sync(unsigned int channel_id,
					  struct ipc_config *cfg)
{
	return -ENODEV;
}

static inline int acpm_ipc_set_ch_mode(struct device_node *np, bool polling)
{
	return -ENODEV;
}
#endif

#endif
