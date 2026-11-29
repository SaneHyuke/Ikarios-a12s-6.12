// SPDX-License-Identifier: GPL-2.0
#include <linux/bits.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/errno.h>
#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/jiffies.h>
#include <linux/ktime.h>
#include <linux/limits.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/slab.h>
#include <soc/samsung/acpm_ipc_ctrl.h>
#include <linux/string.h>

#include "acpm_ipc.h"

static struct acpm_ipc_info *acpm_ipc;

bool acpm_ipc_range_valid(const struct acpm_ipc_info *ipc, u32 offset, u32 size)
{
	if (!ipc || offset > ipc->sram_size || size > ipc->sram_size - offset)
		return false;
	return true;
}

static int acpm_queue_init(struct acpm_ipc_info *ipc, struct acpm_queue *queue,
			   u32 base, u32 rear, u32 front, u32 len, u32 size)
{
	u32 range;

	if (len < 2 || size != ACPM_IPC_CMD_WORDS * sizeof(u32) ||
	    len > U32_MAX / size)
		return -EINVAL;
	range = len * size;
	if (!acpm_ipc_range_valid(ipc, base, range) ||
	    !acpm_ipc_range_valid(ipc, rear, sizeof(u32)) ||
	    !acpm_ipc_range_valid(ipc, front, sizeof(u32)))
		return -EINVAL;

	queue->base = ipc->sram + base;
	queue->rear = ipc->sram + rear;
	queue->front = ipc->sram + front;
	queue->len = len;
	queue->size = size;
	return 0;
}

static int acpm_channels_init(struct acpm_ipc_info *ipc, u32 initdata_base)
{
	struct acpm_framework __iomem *fw;
	struct acpm_ipc_descriptor __iomem *desc;
	u32 seen = 0;
	int i, ret;

	if (!acpm_ipc_range_valid(ipc, initdata_base, sizeof(*fw)))
		return -EINVAL;
	fw = ipc->sram + initdata_base;
	ipc->num_channels = readl(&fw->ipc_ap_max);
	if (!ipc->num_channels || ipc->num_channels > 32)
		return -EINVAL;
	if (!acpm_ipc_range_valid(ipc, readl(&fw->ipc_channels),
				  ipc->num_channels * sizeof(*desc)))
		return -EINVAL;

	ipc->channels = devm_kcalloc(ipc->dev, ipc->num_channels,
				     sizeof(*ipc->channels), GFP_KERNEL);
	if (!ipc->channels)
		return -ENOMEM;

	desc = ipc->sram + readl(&fw->ipc_channels);
	for (i = 0; i < ipc->num_channels; i++) {
		struct acpm_ipc_channel *channel = &ipc->channels[i];
		u32 id = readl(&desc[i].id);
		u32 len = readl(&desc[i].ch.q_len);
		u32 size = readl(&desc[i].ch.q_elem_size);

		if (id >= 32 || (seen & BIT(id)))
			return -EINVAL;
		seen |= BIT(id);
		channel->id = id;
		channel->type = readl(&desc[i].type);
		channel->polling = !!readl(&desc[i].ap_poll);
		channel->seq_num = 0;

		ret = acpm_queue_init(ipc, &channel->rx,
				      readl(&desc[i].ch.tx_base),
				      readl(&desc[i].ch.tx_rear),
				      readl(&desc[i].ch.tx_front), len, size);
		if (ret)
			return ret;
		ret = acpm_queue_init(ipc, &channel->tx,
				      readl(&desc[i].ch.rx_base),
				      readl(&desc[i].ch.rx_rear),
				      readl(&desc[i].ch.rx_front), len, size);
		if (ret)
			return ret;

		mutex_init(&channel->lock);
		spin_lock_init(&channel->rx_lock);
		init_completion(&channel->wait);
		if (channel->polling)
			ipc->polling_mask |= BIT(id);
	}

	writel(ipc->polling_mask, ipc->intr + ACPM_INTMR1);
	return 0;
}

struct acpm_ipc_channel *acpm_ipc_find_channel(struct device_node *np)
{
	u32 id;
	int i;

	if (!acpm_ipc)
		return ERR_PTR(-EPROBE_DEFER);
	if (!np || of_property_read_u32(np, "acpm-ipc-channel", &id))
		return ERR_PTR(-ENODEV);
	if (id >= 32)
		return ERR_PTR(-ENODEV);
	for (i = 0; i < acpm_ipc->num_channels; i++)
		if (acpm_ipc->channels[i].id == id)
			return &acpm_ipc->channels[i];
	return ERR_PTR(-ENODEV);
}

void __iomem *acpm_ipc_get_sram(struct device_node *np, resource_size_t *size)
{
	struct acpm_ipc_channel *channel;

	channel = acpm_ipc_find_channel(np);
	if (IS_ERR(channel))
		return ERR_CAST(channel);
	if (size)
		*size = acpm_ipc->sram_size;
	return acpm_ipc->sram;
}

static int acpm_response_locked(struct acpm_ipc_channel *channel, u32 seq,
				u32 response[ACPM_IPC_CMD_WORDS])
{
	u32 front = readl(channel->rx.front);
	u32 rear = readl(channel->rx.rear);
	u32 data;
	bool matched = false;
	int i;

	if (front >= channel->rx.len || rear >= channel->rx.len)
		return -EIO;
	if (rear == front)
		return 0;

	data = readl(channel->rx.base + rear * channel->rx.size);
	if (seq && ((data >> ACPM_IPC_PROTOCOL_SEQ_NUM) & 0x3f) == seq) {
		matched = true;
		response[0] = data;
		for (i = 1; i < ACPM_IPC_CMD_WORDS; i++)
			response[i] = readl(channel->rx.base + rear * channel->rx.size +
					    i * sizeof(u32));
	}

	rear++;
	if (rear == channel->rx.len)
		rear = 0;
	writel(rear, channel->rx.rear);
	writel(BIT(channel->id), acpm_ipc->intr + ACPM_INTCR1);
	return matched ? 1 : 2;
}

static int acpm_poll_response(struct acpm_ipc_channel *channel, u32 seq,
			      u32 response[ACPM_IPC_CMD_WORDS])
{
	u64 timeout = ktime_get_ns() + ACPM_IPC_RESPONSE_TIMEOUT_US * 1000ULL;
	int ret;

	while (ktime_get_ns() < timeout) {
		spin_lock(&channel->rx_lock);
		ret = acpm_response_locked(channel, seq, response);
		spin_unlock(&channel->rx_lock);
		if (ret == 1)
			return 0;
		if (ret < 0)
			return ret;
		usleep_range(10, 20);
	}
	return -ETIMEDOUT;
}

static int acpm_wait_response(struct acpm_ipc_channel *channel)
{
	int ret;

	ret = wait_for_completion_interruptible_timeout(&channel->wait,
			usecs_to_jiffies(ACPM_IPC_RESPONSE_TIMEOUT_US));
	if (ret < 0)
		return ret;
	if (!ret)
		return -ETIMEDOUT;
	return 0;
}

static int acpm_send_data(unsigned int channel_id, struct ipc_config *cfg)
{
	struct acpm_ipc_channel *channel;
	u32 command[ACPM_IPC_CMD_WORDS] = { };
	u32 front, rear, next, seq;
	u64 timeout;
	int i, ret;

	if (!acpm_ipc)
		return -EPROBE_DEFER;
	if (!cfg || !cfg->cmd || cfg->indirection || channel_id >= 32)
		return -EINVAL;
	channel = NULL;
	for (i = 0; i < acpm_ipc->num_channels; i++) {
		if (acpm_ipc->channels[i].id == channel_id) {
			channel = &acpm_ipc->channels[i];
			break;
		}
	}
	if (!channel)
		return -ENODEV;
	if (channel->type != ACPM_IPC_TYPE_QUEUE)
		return -EOPNOTSUPP;

	mutex_lock(&channel->lock);
	timeout = ktime_get_ns() + ACPM_IPC_TIMEOUT_US * 1000ULL;
	for (;;) {
		front = readl(channel->tx.front);
		rear = readl(channel->tx.rear);
		if (front >= channel->tx.len || rear >= channel->tx.len) {
			ret = -EIO;
			goto out;
		}
		next = front + 1;
		if (next == channel->tx.len)
			next = 0;
		if (next != rear)
			break;
		if (ktime_get_ns() >= timeout) {
			ret = -ETIMEDOUT;
			goto out;
		}
		udelay(1);
	}

	memcpy(command, cfg->cmd, sizeof(command));
	seq = ++channel->seq_num;
	if (seq == 64)
		seq = channel->seq_num = 1;
	command[0] = (command[0] & ~(0x3f << ACPM_IPC_PROTOCOL_SEQ_NUM)) |
		     (seq << ACPM_IPC_PROTOCOL_SEQ_NUM);

	spin_lock(&channel->rx_lock);
	channel->active_seq = cfg->response ? seq : 0;
	reinit_completion(&channel->wait);
	spin_unlock(&channel->rx_lock);

	for (rear = 0; rear < ACPM_IPC_CMD_WORDS; rear++)
		writel(command[rear], channel->tx.base + front * channel->tx.size +
		       rear * sizeof(u32));
	writel(next, channel->tx.front);
	writel(BIT(channel->id) << 16, acpm_ipc->intr + ACPM_INTGR0);

	if (cfg->response) {
		if (channel->polling) {
			ret = acpm_poll_response(channel, seq, command);
		} else {
			ret = acpm_wait_response(channel);
			if (!ret) {
				spin_lock(&channel->rx_lock);
				memcpy(command, channel->response, sizeof(command));
				spin_unlock(&channel->rx_lock);
			}
		}
		if (ret)
			goto out;
		memcpy(cfg->cmd, command, sizeof(command));
	}
	ret = 0;
out:
	if (cfg->response) {
		spin_lock(&channel->rx_lock);
		channel->active_seq = 0;
		spin_unlock(&channel->rx_lock);
	}
	mutex_unlock(&channel->lock);
	return ret;
}

static irqreturn_t acpm_ipc_irq(int irq, void *data)
{
	struct acpm_ipc_info *ipc = data;
	u32 status = readl(ipc->intr + ACPM_INTSR1);
	int i;

	for (i = 0; i < ipc->num_channels; i++) {
		struct acpm_ipc_channel *channel = &ipc->channels[i];

		if (!channel->polling && (status & BIT(channel->id)))
			writel(BIT(channel->id), ipc->intr + ACPM_INTCR1);
	}
	ipc->intr_status = status;
	return status ? IRQ_WAKE_THREAD : IRQ_NONE;
}

static irqreturn_t acpm_ipc_irq_thread(int irq, void *data)
{
	struct acpm_ipc_info *ipc = data;
	int i;

	for (i = 0; i < ipc->num_channels; i++) {
		struct acpm_ipc_channel *channel = &ipc->channels[i];
		bool completed = false;
		int ret;

		if (channel->polling || !(ipc->intr_status & BIT(channel->id)))
			continue;
		spin_lock(&channel->rx_lock);
		for (;;) {
			ret = acpm_response_locked(channel, channel->active_seq,
						   channel->response);
			if (ret <= 0)
				break;
			if (ret == 1 && channel->active_seq) {
				channel->active_seq = 0;
				completed = true;
				break;
			}
		}
		spin_unlock(&channel->rx_lock);
		if (completed)
			complete(&channel->wait);
	}
	return IRQ_HANDLED;
}

int acpm_ipc_request_channel(struct device_node *np, ipc_callback handler,
			     unsigned int *id, unsigned int *size)
{
	struct acpm_ipc_channel *channel;

	if (handler)
		return -EOPNOTSUPP;
	channel = acpm_ipc_find_channel(np);
	if (IS_ERR(channel))
		return PTR_ERR(channel);
	if (id)
		*id = channel->id;
	if (size)
		*size = channel->tx.size;
	return 0;
}
EXPORT_SYMBOL_GPL(acpm_ipc_request_channel);

int acpm_ipc_release_channel(struct device_node *np, unsigned int channel_id)
{
	return 0;
}
EXPORT_SYMBOL_GPL(acpm_ipc_release_channel);

int acpm_ipc_send_data(unsigned int channel_id, struct ipc_config *cfg)
{
	return acpm_send_data(channel_id, cfg);
}
EXPORT_SYMBOL_GPL(acpm_ipc_send_data);

int acpm_ipc_send_data_sync(unsigned int channel_id, struct ipc_config *cfg)
{
	return acpm_send_data(channel_id, cfg);
}
EXPORT_SYMBOL_GPL(acpm_ipc_send_data_sync);

int acpm_ipc_set_ch_mode(struct device_node *np, bool polling)
{
	struct acpm_ipc_channel *channel = acpm_ipc_find_channel(np);
	u32 mask;

	if (IS_ERR(channel))
		return PTR_ERR(channel);
	mutex_lock(&channel->lock);
	mask = readl(acpm_ipc->intr + ACPM_INTMR1);
	if (polling) {
		mask |= BIT(channel->id);
		acpm_ipc->polling_mask |= BIT(channel->id);
	} else {
		mask &= ~BIT(channel->id);
		acpm_ipc->polling_mask &= ~BIT(channel->id);
	}
	writel(mask, acpm_ipc->intr + ACPM_INTMR1);
	channel->polling = polling;
	mutex_unlock(&channel->lock);
	return 0;
}
EXPORT_SYMBOL_GPL(acpm_ipc_set_ch_mode);

static int acpm_ipc_probe(struct platform_device *pdev)
{
	struct device_node *np = pdev->dev.of_node;
	struct acpm_ipc_info *ipc;
	struct resource *res;
	u32 initdata_base;
	int ret;

	if (!np)
		return -ENODEV;
	ipc = devm_kzalloc(&pdev->dev, sizeof(*ipc), GFP_KERNEL);
	if (!ipc)
		return -ENOMEM;
	ipc->dev = &pdev->dev;

	res = platform_get_resource(pdev, IORESOURCE_MEM, 0);
	if (!res)
		return -EINVAL;
	ipc->intr = devm_ioremap_resource(&pdev->dev, res);
	if (IS_ERR(ipc->intr))
		return PTR_ERR(ipc->intr);
	res = platform_get_resource(pdev, IORESOURCE_MEM, 1);
	if (!res)
		return -EINVAL;
	ipc->sram = devm_ioremap_resource(&pdev->dev, res);
	if (IS_ERR(ipc->sram))
		return PTR_ERR(ipc->sram);
	ipc->sram_size = resource_size(res);

	ret = of_property_read_u32(np, "initdata-base", &initdata_base);
	if (ret)
		return ret;
	ret = acpm_channels_init(ipc, initdata_base);
	if (ret)
		return ret;

	ipc->irq = platform_get_irq(pdev, 0);
	if (ipc->irq < 0)
		return ipc->irq;
	ret = devm_request_threaded_irq(ipc->dev, ipc->irq, acpm_ipc_irq,
					acpm_ipc_irq_thread, IRQF_ONESHOT,
					dev_name(ipc->dev), ipc);
	if (ret)
		return ret;

	acpm_ipc = ipc;
	dev_info(ipc->dev, "ACPM IPC initialized with %u channels\n",
		 ipc->num_channels);
	return 0;
}

static void acpm_ipc_remove(struct platform_device *pdev)
{
	acpm_ipc = NULL;
}

static const struct of_device_id acpm_ipc_of_match[] = {
	{ .compatible = "samsung,exynos-acpm-ipc" },
	{ }
};
MODULE_DEVICE_TABLE(of, acpm_ipc_of_match);

static struct platform_driver acpm_ipc_driver = {
	.probe = acpm_ipc_probe,
	.remove = acpm_ipc_remove,
	.driver = {
		.name = "exynos-acpm-ipc",
		.of_match_table = acpm_ipc_of_match,
	},
};

static int __init acpm_ipc_init(void)
{
	return platform_driver_register(&acpm_ipc_driver);
}
fs_initcall(acpm_ipc_init);

MODULE_LICENSE("GPL");
