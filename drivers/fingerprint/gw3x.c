// SPDX-License-Identifier: GPL-2.0
/*
 * Goodix GW36x fingerprint sensor driver.
 * Ported from the Samsung A12s 4.19 driver for Linux 6.12.
 */

#include <dt-bindings/gpio/gpio.h>
#include <linux/delay.h>
#include <linux/fs.h>
#include <linux/gpio/consumer.h>
#include <linux/gpio.h>
#include <linux/of_gpio.h>
#include <linux/init.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/netlink.h>
#include <linux/of.h>
#include <net/net_namespace.h>
#include <net/netlink.h>
#include <linux/pinctrl/consumer.h>
#include <linux/pm_wakeup.h>
#include <linux/poll.h>
#include <linux/regulator/consumer.h>
#include <linux/sched/signal.h>
#include <linux/slab.h>
#include <linux/spi/spi.h>
#include <linux/uaccess.h>

#include "gw3x.h"

#undef pr_fmt
#define pr_fmt(fmt) "goodix_fp: " fmt

static struct class *fingerprint_class;
static LIST_HEAD(device_list);
static DEFINE_MUTEX(device_list_lock);

static ssize_t bfs_values_show(struct device *dev,
			       struct device_attribute *attr, char *buf)
{
	struct gf_device *gf_dev = dev_get_drvdata(dev);

	return sysfs_emit(buf, "\"FP_SPICLK\":\"%u\"\n", gf_dev->spi_speed);
}

static ssize_t type_check_show(struct device *dev,
			       struct device_attribute *attr, char *buf)
{
	struct gf_device *gf_dev = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", gf_dev->sensortype);
}

static ssize_t vendor_show(struct device *dev,
			   struct device_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "GOODIX\n");
}

static ssize_t name_show(struct device *dev, struct device_attribute *attr,
			 char *buf)
{
	struct gf_device *gf_dev = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%s\n", gf_dev->chipid);
}

static ssize_t adm_show(struct device *dev, struct device_attribute *attr,
			char *buf)
{
	return sysfs_emit(buf, "1\n");
}

static ssize_t position_show(struct device *dev,
			     struct device_attribute *attr, char *buf)
{
	struct gf_device *gf_dev = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%s\n", gf_dev->position);
}

static ssize_t intcnt_show(struct device *dev, struct device_attribute *attr,
			   char *buf)
{
	struct gf_device *gf_dev = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", gf_dev->interrupt_count);
}

static ssize_t intcnt_store(struct device *dev, struct device_attribute *attr,
			    const char *buf, size_t count)
{
	struct gf_device *gf_dev = dev_get_drvdata(dev);

	if (sysfs_streq(buf, "c"))
		gf_dev->interrupt_count = 0;
	return count;
}

static ssize_t resetcnt_show(struct device *dev,
			     struct device_attribute *attr, char *buf)
{
	struct gf_device *gf_dev = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", gf_dev->reset_count);
}

static ssize_t resetcnt_store(struct device *dev,
			      struct device_attribute *attr, const char *buf,
			      size_t count)
{
	struct gf_device *gf_dev = dev_get_drvdata(dev);

	if (sysfs_streq(buf, "c"))
		gf_dev->reset_count = 0;
	return count;
}

static DEVICE_ATTR_RO(bfs_values);
static DEVICE_ATTR_RO(type_check);
static DEVICE_ATTR_RO(vendor);
static DEVICE_ATTR_RO(name);
static DEVICE_ATTR_RO(adm);
static DEVICE_ATTR_RO(position);
static DEVICE_ATTR_RW(intcnt);
static DEVICE_ATTR_RW(resetcnt);

static struct attribute *fp_attrs[] = {
	&dev_attr_bfs_values.attr,
	&dev_attr_type_check.attr,
	&dev_attr_vendor.attr,
	&dev_attr_name.attr,
	&dev_attr_adm.attr,
	&dev_attr_position.attr,
	&dev_attr_intcnt.attr,
	&dev_attr_resetcnt.attr,
	NULL,
};

static const struct attribute_group fp_attr_group = {
	.attrs = fp_attrs,
};

static int gw3x_enable_irq(struct gf_device *gf_dev)
{
	int ret;

	if (gf_dev->irq_enabled)
		return 0;
	enable_irq(gf_dev->irq);
	ret = enable_irq_wake(gf_dev->irq);
	if (ret) {
		disable_irq(gf_dev->irq);
		return ret;
	}
	gf_dev->irq_enabled = true;
	return 0;
}

static void gw3x_disable_irq(struct gf_device *gf_dev)
{
	if (!gf_dev->irq_enabled)
		return;
	disable_irq_wake(gf_dev->irq);
	disable_irq(gf_dev->irq);
	gf_dev->irq_enabled = false;
}

static void gw3x_netlink_send(struct gf_device *gf_dev, int command)
{
	struct sk_buff *skb;
	struct nlmsghdr *nlh;
	u8 command8 = command;
	int ret;

	if (!gf_dev->nl_sk || !gf_dev->pid)
		return;
	skb = nlmsg_new(sizeof(command8), GFP_ATOMIC);
	if (!skb)
		return;
	nlh = nlmsg_put(skb, 0, 0, 0, sizeof(command8), 0);
	if (!nlh) {
		kfree_skb(skb);
		return;
	}
	memcpy(nlmsg_data(nlh), &command8, sizeof(command8));
	ret = netlink_unicast(gf_dev->nl_sk, skb, gf_dev->pid, MSG_DONTWAIT);
	if (ret)
		dev_dbg(gf_dev->dev, "netlink send failed: %d\n", ret);
}

static void gw3x_netlink_recv(struct sk_buff *skb)
{
	struct gf_device *gf_dev;
	struct nlmsghdr *nlh;
	u32 pid;

	mutex_lock(&device_list_lock);
	gf_dev = list_empty(&device_list) ? NULL :
		list_first_entry(&device_list, struct gf_device, device_entry);
	mutex_unlock(&device_list_lock);
	if (!gf_dev)
		return;

	nlh = nlmsg_hdr(skb);
	if (!nlmsg_ok(nlh, skb->len) || nlh->nlmsg_len < NLMSG_HDRLEN)
		return;
	pid = nlh->nlmsg_pid;
	WRITE_ONCE(gf_dev->pid, pid);
	dev_dbg(gf_dev->dev, "native fingerprint pid: %u\n", pid);
}

static int gw3x_netlink_init(struct gf_device *gf_dev)
{
	struct netlink_kernel_cfg cfg = {};

	cfg.input = gw3x_netlink_recv;
	gf_dev->nl_sk = netlink_kernel_create(&init_net, GF_NETLINK_ROUTE, &cfg);
	return gf_dev->nl_sk ? 0 : -ENOMEM;
}

static void gw3x_netlink_destroy(struct gf_device *gf_dev)
{
	if (gf_dev->nl_sk) {
		netlink_kernel_release(gf_dev->nl_sk);
		gf_dev->nl_sk = NULL;
	}
}

static irqreturn_t gw3x_irq(int irq, void *data)
{
	struct gf_device *gf_dev = data;

	__pm_wakeup_event(gf_dev->wake_lock,
			  msecs_to_jiffies(WAKELOCK_HOLD_TIME_MS));
	gf_dev->interrupt_count++;
	gw3x_netlink_send(gf_dev, GF_NETLINK_IRQ);
	return IRQ_HANDLED;
}

static void gw3x_gpio_set(struct gpio_desc *desc, bool active_low, int value)
{
	gpiod_set_value(desc, active_low ? !value : value);
}

static int gw3x_set_power(struct gf_device *gf_dev, bool on)
{
	int ret = 0;

	if (on == gf_dev->ldo_onoff)
		return 0;
	if (on) {
		if (gf_dev->pins_poweron)
			ret = pinctrl_select_state(gf_dev->pinctrl,
						   gf_dev->pins_poweron);
		if (!ret && gf_dev->pwr_gpio)
			gw3x_gpio_set(gf_dev->pwr_gpio, gf_dev->pwr_active_low, 1);
		if (!ret && gf_dev->regulator)
			ret = regulator_enable(gf_dev->regulator);
		if (!ret && gf_dev->reset_gpio) {
			usleep_range(11000, 11050);
			gw3x_gpio_set(gf_dev->reset_gpio, gf_dev->reset_active_low, 1);
		}
	} else {
		if (gf_dev->reset_gpio) {
			gw3x_gpio_set(gf_dev->reset_gpio, gf_dev->reset_active_low, 0);
			usleep_range(11000, 11050);
		}
		if (gf_dev->pwr_gpio)
			gw3x_gpio_set(gf_dev->pwr_gpio, gf_dev->pwr_active_low, 0);
		if (gf_dev->regulator)
			ret = regulator_disable(gf_dev->regulator);
		if (!ret && gf_dev->pins_poweroff)
			ret = pinctrl_select_state(gf_dev->pinctrl,
						   gf_dev->pins_poweroff);
	}
	if (!ret)
		gf_dev->ldo_onoff = on;
	return ret;
}

static void gw3x_reset(struct gf_device *gf_dev, u8 delay_ms)
{
	if (!gf_dev->reset_gpio)
		return;
	gw3x_gpio_set(gf_dev->reset_gpio, gf_dev->reset_active_low, 0);
	usleep_range(3000, 3050);
	gw3x_gpio_set(gf_dev->reset_gpio, gf_dev->reset_active_low, 1);
	usleep_range(delay_ms * 1000, delay_ms * 1000 + 50);
	gf_dev->reset_count++;
}

static long gw3x_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
{
	struct gf_device *gf_dev = filp->private_data;
	u32 value;
	u8 netlink_route = GF_NETLINK_ROUTE;
	int ret = 0;

	if (_IOC_TYPE(cmd) != GF_IOC_MAGIC)
		return -ENOTTY;
	if (IS_ERR((void __user *)arg))
		return -EINVAL;

	switch (cmd) {
	case GF_IOC_INIT:
		if (copy_to_user((void __user *)arg, &netlink_route,
				 sizeof(netlink_route)))
			return -EFAULT;
		gf_dev->system_status = 1;
		break;
	case GF_IOC_EXIT:
		gw3x_disable_irq(gf_dev);
		gf_dev->system_status = 0;
		break;
	case GF_IOC_RESET:
		gw3x_reset(gf_dev, 0);
		break;
	case GF_IOC_ENABLE_IRQ:
		ret = gw3x_enable_irq(gf_dev);
		break;
	case GF_IOC_DISABLE_IRQ:
		gw3x_disable_irq(gf_dev);
		break;
	case GF_IOC_ENABLE_SPI_CLK:
	case GF_IOC_DISABLE_SPI_CLK:
	case GF_IOC_SPEEDUP:
	case GF_IOC_SET_LOCKSCREEN:
	case GF_IOC_ENTER_SLEEP_MODE:
	case GF_IOC_REMOVE:
		break;
	case GF_IOC_ENABLE_POWER:
		ret = gw3x_set_power(gf_dev, true);
		break;
	case GF_IOC_DISABLE_POWER:
		ret = gw3x_set_power(gf_dev, false);
		break;
	case GF_IOC_POWER_CONTROL:
		if (copy_from_user(&value, (void __user *)arg, sizeof(value)))
			return -EFAULT;
		ret = gw3x_set_power(gf_dev, !!value);
		break;
	case GF_IOC_GET_FW_INFO: {
		u8 firmware_info = 1;

		if (copy_to_user((void __user *)arg, &firmware_info,
				 sizeof(firmware_info)))
			return -EFAULT;
		break;
	}
	case GF_IOC_TRANSFER_RAW_CMD:
		mutex_lock(&gf_dev->buf_lock);
		ret = gw3x_ioctl_transfer_raw(gf_dev, arg);
		mutex_unlock(&gf_dev->buf_lock);
		break;
	case GF_IOC_GET_ORIENT:
		if (copy_to_user((void __user *)arg, &gf_dev->orient,
				 sizeof(gf_dev->orient)))
			return -EFAULT;
		break;
	default:
		return -ENOTTY;
	}
	return ret;
}

#ifdef CONFIG_COMPAT
static long gw3x_compat_ioctl(struct file *filp, unsigned int cmd,
			      unsigned long arg)
{
	struct gf_device *gf_dev = filp->private_data;
	int ret;

	if (cmd == GF_IOC_TRANSFER_RAW_CMD) {
		mutex_lock(&gf_dev->buf_lock);
		ret = gw3x_compat_ioctl_transfer_raw(gf_dev, arg);
		mutex_unlock(&gf_dev->buf_lock);
		return ret;
	}
	return gw3x_ioctl(filp, cmd, (unsigned long)compat_ptr(arg));
}
#endif

static unsigned int gw3x_poll(struct file *filp, poll_table *wait)
{
	return EPOLLOUT;
}

static int gw3x_open(struct inode *inode, struct file *filp)
{
	struct gf_device *gf_dev = NULL;
	struct gf_device *iter;
	int ret = -ENXIO;

	mutex_lock(&device_list_lock);
	list_for_each_entry(iter, &device_list, device_entry) {
		if (iter->devno == inode->i_rdev) {
			gf_dev = iter;
			break;
		}
	}
	mutex_unlock(&device_list_lock);
	if (gf_dev) {
		filp->private_data = gf_dev;
		nonseekable_open(inode, filp);
		ret = 0;
	}
	return ret;
}

static int gw3x_release(struct inode *inode, struct file *filp)
{
	struct gf_device *gf_dev = filp->private_data;

	gw3x_disable_irq(gf_dev);
	return 0;
}

static const struct file_operations gw3x_fops = {
	.owner = THIS_MODULE,
	.read = NULL,
	.write = NULL,
	.unlocked_ioctl = gw3x_ioctl,
#ifdef CONFIG_COMPAT
	.compat_ioctl = gw3x_compat_ioctl,
#endif
	.open = gw3x_open,
	.release = gw3x_release,
	.poll = gw3x_poll,
};

static void gw3x_gpio_free_action(void *data)
{
	struct gpio_desc *desc = data;

	gpio_free(desc_to_gpio(desc));
}

static struct gpio_desc *gw3x_request_gpio(struct device *dev,
					   struct device_node *np,
					   const char *property, bool output,
					   bool required, bool *active_low)
{
	struct gpio_desc *desc;
	u32 flags;
	int gpio;
	int ret;

	if (!of_find_property(np, property, NULL))
		return required ? ERR_PTR(-EINVAL) : NULL;
	gpio = of_get_named_gpio(np, property, 0);
	if (!gpio_is_valid(gpio))
		return ERR_PTR(gpio);
	if (active_low) {
		*active_low = false;
		if (!of_property_read_u32_index(np, property, 2, &flags))
			*active_low = !!(flags & GPIO_ACTIVE_LOW);
	}
	ret = gpio_request(gpio, "goodix_fp");
	if (ret)
		return ERR_PTR(ret);
	desc = gpio_to_desc(gpio);
	if (!desc) {
		gpio_free(gpio);
		return ERR_PTR(-EINVAL);
	}
	ret = devm_add_action_or_reset(dev, gw3x_gpio_free_action, desc);
	if (ret)
		return ERR_PTR(ret);
	ret = output ? gpiod_direction_output(desc, active_low ? 1 : 0) :
		       gpiod_direction_input(desc);
	if (ret)
		return ERR_PTR(ret);
	return desc;
}

static int gw3x_get_resources(struct spi_device *spi, struct gf_device *gf_dev)
{
	struct device *dev = &spi->dev;
	struct device_node *np = dev->of_node;
	const char *regulator_name;
	int ret;

	gf_dev->pwr_gpio = gw3x_request_gpio(dev, np, "goodix,gpio_pwr",
					    true, false,
					    &gf_dev->pwr_active_low);
	if (IS_ERR(gf_dev->pwr_gpio))
		return PTR_ERR(gf_dev->pwr_gpio);
	gf_dev->reset_gpio = gw3x_request_gpio(dev, np, "goodix,gpio_reset",
					      true, true,
					      &gf_dev->reset_active_low);
	if (IS_ERR(gf_dev->reset_gpio))
		return PTR_ERR(gf_dev->reset_gpio);
	gf_dev->irq_gpio = gw3x_request_gpio(dev, np, "goodix,gpio_irq",
					    false, true, NULL);
	if (IS_ERR(gf_dev->irq_gpio))
		return PTR_ERR(gf_dev->irq_gpio);

	if (!of_property_read_string(np, "goodix,btp-regulator",
				     &regulator_name)) {
		gf_dev->regulator = devm_regulator_get_optional(dev, regulator_name);
		if (IS_ERR(gf_dev->regulator)) {
			ret = PTR_ERR(gf_dev->regulator);
			if (ret == -ENODEV)
				gf_dev->regulator = NULL;
			else
				return ret;
		}
	}

	if (of_property_read_string(np, "goodix,chip_id", &gf_dev->chipid))
		gf_dev->chipid = "GW36T1";
	if (of_property_read_string(np, "goodix,position", &gf_dev->position))
		gf_dev->position = "NA";
	of_property_read_u32(np, "goodix,orient", &gf_dev->orient);
	gf_dev->spi_speed = GW3X_SPI_BAUD_RATE;
	if (of_property_read_u32(np, "goodix,spiclk_speed",
				 &gf_dev->spi_speed) || !gf_dev->spi_speed)
		gf_dev->spi_speed = GW3X_SPI_BAUD_RATE;
	spi->max_speed_hz = gf_dev->spi_speed;
	ret = spi_setup(spi);
	if (ret)
		return ret;

	gf_dev->pinctrl = devm_pinctrl_get(dev);
	if (IS_ERR(gf_dev->pinctrl))
		return PTR_ERR(gf_dev->pinctrl);
	ret = pinctrl_select_state(gf_dev->pinctrl,
				   pinctrl_lookup_state(gf_dev->pinctrl,
							"default"));
	if (ret)
		return ret;
	gf_dev->pins_poweron = pinctrl_lookup_state(gf_dev->pinctrl,
						    "pins_poweron");
	if (IS_ERR(gf_dev->pins_poweron))
		gf_dev->pins_poweron = NULL;
	gf_dev->pins_poweroff = pinctrl_lookup_state(gf_dev->pinctrl,
						     "pins_poweroff");
	if (IS_ERR(gf_dev->pins_poweroff))
		gf_dev->pins_poweroff = NULL;
	return 0;
}

static int gw3x_alloc_buffers(struct gf_device *gf_dev)
{
	gf_dev->spi_buffer = kzalloc(GW3X_TRANSFER_MAX_LEN, GFP_KERNEL);
	gf_dev->tx_buf = kzalloc(GW3X_TRANSFER_MAX_LEN, GFP_KERNEL);
	gf_dev->rx_buf = kzalloc(GW3X_TRANSFER_MAX_LEN, GFP_KERNEL);
	if (!gf_dev->spi_buffer || !gf_dev->tx_buf || !gf_dev->rx_buf)
		return -ENOMEM;
	return 0;
}

static void gw3x_free_buffers(struct gf_device *gf_dev)
{
	kfree(gf_dev->spi_buffer);
	kfree(gf_dev->tx_buf);
	kfree(gf_dev->rx_buf);
}

static int gw3x_probe(struct spi_device *spi)
{
	struct gf_device *gf_dev;
	int ret;

	gf_dev = devm_kzalloc(&spi->dev, sizeof(*gf_dev), GFP_KERNEL);
	if (!gf_dev)
		return -ENOMEM;
	spi_set_drvdata(spi, gf_dev);
	gf_dev->spi = spi;
	gf_dev->dev = &spi->dev;
	gf_dev->sensortype = SENSOR_UNKNOWN;
	device_set_wakeup_capable(&spi->dev, true);
	device_set_wakeup_enable(&spi->dev, true);
	mutex_init(&gf_dev->buf_lock);
	INIT_LIST_HEAD(&gf_dev->device_entry);

	spi->mode = SPI_MODE_0;
	spi->max_speed_hz = GW3X_SPI_BAUD_RATE;
	spi->bits_per_word = 8;
	ret = spi_setup(spi);
	if (ret)
		return ret;

	ret = gw3x_get_resources(spi, gf_dev);
	if (ret)
		return ret;
	ret = gw3x_alloc_buffers(gf_dev);
	if (ret) {
		gw3x_free_buffers(gf_dev);
		return ret;
	}

	ret = alloc_chrdev_region(&gf_dev->devno, 0, 1, GF_DEV_NAME);
	if (ret)
		goto err_buffers;
	cdev_init(&gf_dev->cdev, &gw3x_fops);
	gf_dev->cdev.owner = THIS_MODULE;
	ret = cdev_add(&gf_dev->cdev, gf_dev->devno, 1);
	if (ret)
		goto err_chrdev;

	gf_dev->fp_device = device_create(fingerprint_class, &spi->dev,
					  gf_dev->devno, gf_dev, GF_DEV_NAME);
	if (IS_ERR(gf_dev->fp_device)) {
		ret = PTR_ERR(gf_dev->fp_device);
		goto err_cdev;
	}
	ret = sysfs_create_group(&gf_dev->fp_device->kobj, &fp_attr_group);
	if (ret)
		goto err_device;

	gf_dev->irq = gpiod_to_irq(gf_dev->irq_gpio);
	if (gf_dev->irq < 0) {
		ret = gf_dev->irq;
		goto err_sysfs;
	}
	ret = request_threaded_irq(gf_dev->irq, NULL, gw3x_irq,
				   IRQF_TRIGGER_RISING | IRQF_ONESHOT,
				   "goodix_fp_irq", gf_dev);
	if (ret)
		goto err_sysfs;
	gf_dev->irq_enabled = true;
	gw3x_disable_irq(gf_dev);

	gf_dev->wake_lock = wakeup_source_register(gf_dev->dev, "goodix_fp_irq");
	if (!gf_dev->wake_lock) {
		ret = -ENOMEM;
		goto err_irq;
	}
	ret = gw3x_netlink_init(gf_dev);
	if (ret)
		goto err_wakeup;

	mutex_lock(&device_list_lock);
	list_add_tail(&gf_dev->device_entry, &device_list);
	mutex_unlock(&device_list_lock);
	dev_info(gf_dev->dev, "Goodix GW36x fingerprint driver probed\n");
	return 0;

err_wakeup:
	wakeup_source_unregister(gf_dev->wake_lock);
err_irq:
	free_irq(gf_dev->irq, gf_dev);
err_sysfs:
	sysfs_remove_group(&gf_dev->fp_device->kobj, &fp_attr_group);
err_device:
	device_destroy(fingerprint_class, gf_dev->devno);
err_cdev:
	cdev_del(&gf_dev->cdev);
err_chrdev:
	unregister_chrdev_region(gf_dev->devno, 1);
err_buffers:
	gw3x_free_buffers(gf_dev);
	return ret;
}

static void gw3x_remove(struct spi_device *spi)
{
	struct gf_device *gf_dev = spi_get_drvdata(spi);

	mutex_lock(&device_list_lock);
	list_del(&gf_dev->device_entry);
	mutex_unlock(&device_list_lock);
	gw3x_netlink_destroy(gf_dev);
	wakeup_source_unregister(gf_dev->wake_lock);
	free_irq(gf_dev->irq, gf_dev);
	gw3x_set_power(gf_dev, false);
	sysfs_remove_group(&gf_dev->fp_device->kobj, &fp_attr_group);
	device_destroy(fingerprint_class, gf_dev->devno);
	cdev_del(&gf_dev->cdev);
	unregister_chrdev_region(gf_dev->devno, 1);
	gw3x_free_buffers(gf_dev);
}

static int gw3x_suspend(struct device *dev)
{
	struct gf_device *gf_dev = dev_get_drvdata(dev);

	gw3x_disable_irq(gf_dev);
	return 0;
}

static int gw3x_resume(struct device *dev)
{
	return 0;
}

static const struct dev_pm_ops gw3x_pm_ops = {
	.suspend = gw3x_suspend,
	.resume = gw3x_resume,
};

static const struct of_device_id gw3x_of_match[] = {
	{ .compatible = "goodix,fingerprint" },
	{ }
};
MODULE_DEVICE_TABLE(of, gw3x_of_match);

static struct spi_driver gw3x_spi_driver = {
	.driver = {
		.name = GF_DEV_NAME,
		.of_match_table = gw3x_of_match,
		.pm = &gw3x_pm_ops,
	},
	.probe = gw3x_probe,
	.remove = gw3x_remove,
};

static int __init gw3x_module_init(void)
{
	int ret;

	fingerprint_class = class_create("goodix_fp");
	if (IS_ERR(fingerprint_class))
		return PTR_ERR(fingerprint_class);
	ret = spi_register_driver(&gw3x_spi_driver);
	if (ret)
		class_destroy(fingerprint_class);
	return ret;
}

static void __exit gw3x_module_exit(void)
{
	spi_unregister_driver(&gw3x_spi_driver);
	class_destroy(fingerprint_class);
}

module_init(gw3x_module_init);
module_exit(gw3x_module_exit);

MODULE_AUTHOR("Samsung Electronics Co. Ltd.");
MODULE_DESCRIPTION("Goodix GW36x fingerprint sensor driver");
MODULE_LICENSE("GPL");
