/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __ACPM_IPC_H
#define __ACPM_IPC_H

#include <linux/completion.h>
#include <linux/io.h>
#include <linux/mutex.h>
#include <linux/spinlock.h>
#include <linux/types.h>

#define ACPM_INTGR0 0x0008
#define ACPM_INTCR1 0x0020
#define ACPM_INTMR1 0x0024
#define ACPM_INTSR1 0x0028
#define ACPM_IPC_TIMEOUT_US 15000
#define ACPM_IPC_RESPONSE_TIMEOUT_US 50000
#define ACPM_IPC_CMD_WORDS 4
#define ACPM_IPC_TYPE_QUEUE 1

struct acpm_framework {
	u32 plugins;
	u32 num_plugins;
	u32 ipc_channels;
	u32 num_ipc_channels;
	u32 pid_framework;
	u32 pid_max;
	u32 ipc_ap_max;
};

struct acpm_channel_info {
	u32 rx_rear;
	u32 rx_front;
	u32 rx_base;
	u32 rx_indr_buf;
	u32 rx_indr_buf_base;
	u32 rx_indr_buf_size;
	u32 tx_rear;
	u32 tx_front;
	u32 tx_base;
	u32 q_len;
	u32 q_elem_size;
	u32 credit;
	u32 mbox_addr;
};

struct acpm_ipc_descriptor {
	u32 id;
	u32 field;
	s32 owner;
	u32 type;
	struct acpm_channel_info ch;
	u32 ap_poll;
};

struct acpm_queue {
	void __iomem *base;
	void __iomem *rear;
	void __iomem *front;
	u32 len;
	u32 size;
};

struct acpm_ipc_channel {
	struct acpm_queue rx;
	struct acpm_queue tx;
	u32 id;
	u32 type;
	u32 seq_num;
	u32 active_seq;
	u32 response[ACPM_IPC_CMD_WORDS];
	bool polling;
	struct mutex lock;
	spinlock_t rx_lock;
	struct completion wait;
};

struct acpm_ipc_info {
	struct device *dev;
	void __iomem *intr;
	void __iomem *sram;
	resource_size_t sram_size;
	struct acpm_ipc_channel *channels;
	u32 num_channels;
	u32 polling_mask;
	int irq;
	u32 intr_status;
};

bool acpm_ipc_range_valid(const struct acpm_ipc_info *ipc, u32 offset, u32 size);
struct acpm_ipc_channel *acpm_ipc_find_channel(struct device_node *np);
void __iomem *acpm_ipc_get_sram(struct device_node *np, resource_size_t *size);

#endif
