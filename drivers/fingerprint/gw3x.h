/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Goodix GW36x fingerprint sensor driver.
 *
 * Ported from the Samsung A12s 4.19 driver to the Linux 6.12 SPI,
 * GPIO descriptor, pinctrl and netlink APIs. The secure TEE path is not
 * provided; this driver uses the normal SPI controller.
 */

#ifndef GOODIX_GW3X_H
#define GOODIX_GW3X_H

#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/gpio/consumer.h>
#include <linux/interrupt.h>
#include <linux/mutex.h>
#include <linux/netlink.h>
#include <linux/notifier.h>
#include <linux/pinctrl/consumer.h>
#include <linux/regulator/consumer.h>
#include <linux/spi/spi.h>
#include <linux/timer.h>
#include <linux/types.h>
#include <linux/workqueue.h>

#define GF_DEV_NAME "goodix_fp"
#define GF_CLASS_NAME "goodix_fp"
#define GF_NETLINK_ROUTE 25
#define MAX_NL_MSG_LEN 16
#define WAKELOCK_HOLD_TIME_MS 1000
#define GW3X_SPI_BAUD_RATE 9600000
#define GW3X_TRANSFER_MAX_LEN (512 * 1024)
#define GW3X_SPI_TRANSFER_DELAY_US 5

#define GF_IOC_MAGIC 'g'

struct gf_ioc_transfer_raw {
	u32 len;
	u8 *read_buf;
	u8 *write_buf;
	u32 high_time;
	u32 bits_per_word;
};

#define GF_IOC_INIT _IOR(GF_IOC_MAGIC, 0, u8)
#define GF_IOC_EXIT _IO(GF_IOC_MAGIC, 1)
#define GF_IOC_RESET _IO(GF_IOC_MAGIC, 2)
#define GF_IOC_ENABLE_IRQ _IO(GF_IOC_MAGIC, 3)
#define GF_IOC_DISABLE_IRQ _IO(GF_IOC_MAGIC, 4)
#define GF_IOC_ENABLE_SPI_CLK _IOW(GF_IOC_MAGIC, 5, u32)
#define GF_IOC_DISABLE_SPI_CLK _IO(GF_IOC_MAGIC, 6)
#define GF_IOC_ENABLE_POWER _IO(GF_IOC_MAGIC, 7)
#define GF_IOC_DISABLE_POWER _IO(GF_IOC_MAGIC, 8)
#define GF_IOC_ENTER_SLEEP_MODE _IO(GF_IOC_MAGIC, 10)
#define GF_IOC_GET_FW_INFO _IOR(GF_IOC_MAGIC, 11, u8)
#define GF_IOC_REMOVE _IO(GF_IOC_MAGIC, 12)
#define GF_IOC_TRANSFER_RAW_CMD _IOWR(GF_IOC_MAGIC, 16, struct gf_ioc_transfer_raw)
#define GF_IOC_POWER_CONTROL _IOW(GF_IOC_MAGIC, 19, u32)
#define GF_IOC_SPEEDUP _IOW(GF_IOC_MAGIC, 20, u32)
#define GF_IOC_SET_LOCKSCREEN _IOW(GF_IOC_MAGIC, 21, u32)
#define GF_IOC_GET_ORIENT _IOR(GF_IOC_MAGIC, 22, u32)

enum gf_sensor_type {
	SENSOR_OOO = -2,
	SENSOR_UNKNOWN = -1,
	SENSOR_FAILED = 0,
	SENSOR_OK = 1,
};

enum gf_netlink_cmd {
	GF_NETLINK_TEST = 0,
	GF_NETLINK_IRQ = 1,
	GF_NETLINK_SCREEN_OFF,
	GF_NETLINK_SCREEN_ON,
};

struct gf_device {
	dev_t devno;
	struct cdev cdev;
	struct class *class;
	struct device *dev;
	struct device *fp_device;
	struct spi_device *spi;
	struct mutex list_lock;
	struct mutex buf_lock;
	struct list_head device_entry;
	struct sock *nl_sk;
	int pid;

	struct gpio_desc *pwr_gpio;
	struct gpio_desc *reset_gpio;
	struct gpio_desc *irq_gpio;
	bool pwr_active_low;
	bool reset_active_low;
	int irq;
	bool irq_enabled;
	struct pinctrl *pinctrl;
	struct pinctrl_state *pins_poweron;
	struct pinctrl_state *pins_poweroff;
	struct regulator *regulator;
	struct wakeup_source *wake_lock;

	u8 *spi_buffer;
	u8 *tx_buf;
	u8 *rx_buf;
	u8 system_status;
	u32 spi_speed;
	unsigned int orient;
	int sensortype;
	int reset_count;
	int interrupt_count;
	bool ldo_onoff;
	const char *chipid;
	const char *position;
};

int gw3x_spi_read_bytes(struct gf_device *gf_dev, u16 addr, u32 len, u8 *buf);
int gw3x_spi_write_bytes(struct gf_device *gf_dev, u16 addr, u32 len, const u8 *buf);
int gw3x_ioctl_transfer_raw(struct gf_device *gf_dev, unsigned long arg);
#ifdef CONFIG_COMPAT
int gw3x_compat_ioctl_transfer_raw(struct gf_device *gf_dev, unsigned long arg);
#endif

#endif
