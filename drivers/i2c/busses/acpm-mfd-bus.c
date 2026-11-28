// SPDX-License-Identifier: GPL-2.0
#include <linux/errno.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/slab.h>
#include <linux/string.h>

static u32 exynos_acpm_mfd_bus_func(struct i2c_adapter *adapter)
{
	return 0;
}

static const struct i2c_algorithm exynos_acpm_mfd_bus_algorithm = {
	.functionality = exynos_acpm_mfd_bus_func,
};

static int exynos_acpm_mfd_bus_probe(struct platform_device *pdev)
{
	struct device_node *np = pdev->dev.of_node;
	struct i2c_adapter *adapter;
	int ret;

	if (!np)
		return -ENODEV;
	adapter = devm_kzalloc(&pdev->dev, sizeof(*adapter), GFP_KERNEL);
	if (!adapter)
		return -ENOMEM;

	strscpy(adapter->name, "exynos-acpm-mfd-bus", sizeof(adapter->name));
	adapter->owner = THIS_MODULE;
	adapter->algo = &exynos_acpm_mfd_bus_algorithm;
	adapter->dev.parent = &pdev->dev;
	adapter->dev.of_node = np;
	adapter->nr = -1;

	ret = i2c_add_adapter(adapter);
	if (ret)
		return ret;
	platform_set_drvdata(pdev, adapter);
	return 0;
}

static void exynos_acpm_mfd_bus_remove(struct platform_device *pdev)
{
	struct i2c_adapter *adapter = platform_get_drvdata(pdev);

	i2c_del_adapter(adapter);
}

static const struct of_device_id exynos_acpm_mfd_bus_match[] = {
	{ .compatible = "samsung,exynos-acpm-mfd-bus" },
	{ }
};
MODULE_DEVICE_TABLE(of, exynos_acpm_mfd_bus_match);

static struct platform_driver exynos_acpm_mfd_bus_driver = {
	.probe = exynos_acpm_mfd_bus_probe,
	.remove = exynos_acpm_mfd_bus_remove,
	.driver = {
		.name = "exynos-acpm-mfd-bus",
		.of_match_table = exynos_acpm_mfd_bus_match,
	},
};

static int __init exynos_acpm_mfd_bus_init(void)
{
	return platform_driver_register(&exynos_acpm_mfd_bus_driver);
}
fs_initcall(exynos_acpm_mfd_bus_init);

static void __exit exynos_acpm_mfd_bus_exit(void)
{
	platform_driver_unregister(&exynos_acpm_mfd_bus_driver);
}
module_exit(exynos_acpm_mfd_bus_exit);

MODULE_LICENSE("GPL");
