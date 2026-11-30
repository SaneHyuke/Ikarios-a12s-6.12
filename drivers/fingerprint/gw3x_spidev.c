// SPDX-License-Identifier: GPL-2.0

#include <linux/compat.h>
#include <linux/err.h>
#include <linux/slab.h>
#include <linux/spi/spi.h>
#include <linux/uaccess.h>

#include "gw3x.h"

struct gf_ioc_transfer_raw_32 {
	u32 len;
	u32 read_buf;
	u32 write_buf;
	u32 high_time;
	u32 bits_per_word;
};

static void gw3x_set_delay(struct spi_transfer *xfer)
{
	xfer->delay.unit = SPI_DELAY_UNIT_USECS;
	xfer->delay.value = GW3X_SPI_TRANSFER_DELAY_US;
}

static int gw3x_spi_sync(struct gf_device *gf_dev, struct spi_message *msg)
{
	int ret = spi_sync(gf_dev->spi, msg);

	if (ret)
		dev_err(&gf_dev->spi->dev, "SPI transfer failed: %d\n", ret);
	return ret;
}

int gw3x_spi_read_bytes(struct gf_device *gf_dev, u16 addr, u32 len, u8 *buf)
{
	struct spi_transfer xfer[2];
	struct spi_message msg;
	int ret;

	if (!len || len > GW3X_TRANSFER_MAX_LEN - 5)
		return -EINVAL;

	gf_dev->spi_buffer[0] = 0xf0;
	gf_dev->spi_buffer[1] = addr >> 8;
	gf_dev->spi_buffer[2] = addr;
	gf_dev->spi_buffer[4] = 0xf1;

	spi_message_init(&msg);
	memset(xfer, 0, sizeof(xfer));
	xfer[0].tx_buf = gf_dev->spi_buffer;
	xfer[0].len = 3;
	gw3x_set_delay(&xfer[0]);
	spi_message_add_tail(&xfer[0], &msg);
	ret = gw3x_spi_sync(gf_dev, &msg);
	if (ret)
		return ret;

	spi_message_init(&msg);
	xfer[1].tx_buf = gf_dev->spi_buffer + 4;
	xfer[1].rx_buf = gf_dev->spi_buffer + 4;
	xfer[1].len = len + 1;
	gw3x_set_delay(&xfer[1]);
	spi_message_add_tail(&xfer[1], &msg);
	ret = gw3x_spi_sync(gf_dev, &msg);
	if (!ret)
		memcpy(buf, gf_dev->spi_buffer + 5, len);
	return ret;
}

int gw3x_spi_write_bytes(struct gf_device *gf_dev, u16 addr, u32 len,
			 const u8 *buf)
{
	struct spi_transfer xfer;
	struct spi_message msg;

	if (!len || len > GW3X_TRANSFER_MAX_LEN - 3)
		return -EINVAL;

	gf_dev->spi_buffer[0] = 0xf0;
	gf_dev->spi_buffer[1] = addr >> 8;
	gf_dev->spi_buffer[2] = addr;
	memcpy(gf_dev->spi_buffer + 3, buf, len);

	spi_message_init(&msg);
	memset(&xfer, 0, sizeof(xfer));
	xfer.tx_buf = gf_dev->spi_buffer;
	xfer.len = len + 3;
	gw3x_set_delay(&xfer);
	spi_message_add_tail(&xfer, &msg);
	return gw3x_spi_sync(gf_dev, &msg);
}

static int gw3x_transfer_raw(struct gf_device *gf_dev,
			     struct gf_ioc_transfer_raw *xraw)
{
	struct spi_transfer xfer;
	struct spi_message msg;

	if (!xraw->len || xraw->len > GW3X_TRANSFER_MAX_LEN)
		return -EINVAL;
	if (!xraw->read_buf && !xraw->write_buf)
		return -EINVAL;

	if (xraw->write_buf) {
		if (copy_from_user(gf_dev->tx_buf, (void __user *)xraw->write_buf,
				   xraw->len))
			return -EFAULT;
	} else {
		memset(gf_dev->tx_buf, 0, xraw->len);
	}

	memset(&xfer, 0, sizeof(xfer));
	xfer.tx_buf = xraw->write_buf ? gf_dev->tx_buf : NULL;
	xfer.rx_buf = xraw->read_buf ? gf_dev->rx_buf : NULL;
	xfer.len = xraw->len;
	spi_message_init(&msg);
	spi_message_add_tail(&xfer, &msg);
	if (gw3x_spi_sync(gf_dev, &msg))
		return -EIO;

	if (xraw->read_buf && copy_to_user((void __user *)xraw->read_buf,
					  gf_dev->rx_buf, xraw->len))
		return -EFAULT;
	return 0;
}

int gw3x_ioctl_transfer_raw(struct gf_device *gf_dev, unsigned long arg)
{
	struct gf_ioc_transfer_raw xraw;

	if (copy_from_user(&xraw, (void __user *)arg, sizeof(xraw)))
		return -EFAULT;
	return gw3x_transfer_raw(gf_dev, &xraw);
}

#ifdef CONFIG_COMPAT
int gw3x_compat_ioctl_transfer_raw(struct gf_device *gf_dev, unsigned long arg)
{
	struct gf_ioc_transfer_raw_32 xraw32;
	struct gf_ioc_transfer_raw xraw;

	if (copy_from_user(&xraw32, (void __user *)arg, sizeof(xraw32)))
		return -EFAULT;
	xraw.len = xraw32.len;
	xraw.read_buf = compat_ptr(xraw32.read_buf);
	xraw.write_buf = compat_ptr(xraw32.write_buf);
	xraw.high_time = xraw32.high_time;
	xraw.bits_per_word = xraw32.bits_per_word;
	return gw3x_transfer_raw(gf_dev, &xraw);
}
#endif
