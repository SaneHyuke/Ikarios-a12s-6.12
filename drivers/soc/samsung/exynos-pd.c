// SPDX-License-Identifier: GPL-2.0
#include <linux/array_size.h>
#include <linux/arm-smccc.h>
#include <linux/delay.h>
#include <linux/io.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/pm_domain.h>
#include <linux/regmap.h>
#include <linux/sizes.h>
#include <linux/soc/samsung/exynos-pmu.h>
#include <linux/string.h>

#include <soc/samsung/exynos-pd.h>

#define DPU_PMU_CONFIG			0x2000
#define DPU_PMU_STATUS			0x2004
#define DPU_PMU_STATUS_MASK		BIT(0)
#define DPU_CMU_BASE			0x13000000
#define DPU_SYSREG_BASE			0x13020000
#define DPU_DPP_BASE			0x13050000
#define DPU_DMA_BASE			0x130b0000
#define EXYNOS850_SMC_PD_ONOFF		0x82000410
#define EXYNOS850_SMC_WAKEUP_PD_DOWN	1
#define EXYNOS850_SMC_TZPC_GROUP		2
#define DPU_DEFAULT_SMC_ID		0x13010204
#define DPU_POLL_US			5000

#define G3D_PMU_CONFIG			0x1d00
#define G3D_PMU_STATUS			0x1d04
#define G3D_PMU_STATUS_MASK		BIT(0)
#define G3D_CMU_BASE			0x11400000
#define G3D_SYSREG_BASE			0x11420000
#define G3D_DEFAULT_SMC_ID		0x11410204
#define G3D_PLL_CON0_OFFSET		0x0100
#define G3D_PLL_CON3_OFFSET		0x010c
#define G3D_PLL_LOCK_MASK			BIT(29)
#define G3D_PLL_ENABLE_MASK		BIT(31)
#define G3D_PLL_MUX_MASK			BIT(4)
#define G3D_SAVE_REG_COUNT		22
#define G3D_PLL_CON3_SAVE_INDEX		9

struct dpu_save_reg {
	void __iomem *base;
	u32 offset;
	u32 value;
};

struct dpu_pd {
	struct exynos_pm_domain pd;
	struct regmap *pmureg;
	void __iomem *cmu;
	void __iomem *sysreg;
	void __iomem *dpp;
	void __iomem *dma;
	struct dpu_save_reg regs[19];
	bool restore_valid;
};

struct g3d_save_reg {
	void __iomem *base;
	u32 offset;
	u32 mask;
	u32 value;
};

struct g3d_pd {
	struct exynos_pm_domain pd;
	struct regmap *pmureg;
	void __iomem *cmu;
	void __iomem *sysreg;
	struct g3d_save_reg regs[G3D_SAVE_REG_COUNT];
	bool restore_valid;
};

static struct exynos_pm_domain *dpu_domain;
static struct exynos_pm_domain *g3d_domain;

static int dpu_pmu_read(struct dpu_pd *dpu, u32 offset, u32 *value)
{
	return regmap_read(dpu->pmureg, offset, value);
}

static int dpu_pmu_write(struct dpu_pd *dpu, u32 offset, u32 mask, u32 value)
{
	return regmap_update_bits(dpu->pmureg, offset, mask, value);
}

static int dpu_wait_status(struct dpu_pd *dpu, bool on)
{
	u32 value;
	int ret;
	int i;

	for (i = 0; i < DPU_POLL_US; i++) {
		ret = dpu_pmu_read(dpu, DPU_PMU_STATUS, &value);
		if (ret)
			return ret;
		if (!!(value & DPU_PMU_STATUS_MASK) == on)
			return 0;
		udelay(1);
	}

	return -ETIMEDOUT;
}

static int dpu_tzpc_control(struct dpu_pd *dpu, bool on)
{
	struct arm_smccc_res res;

	arm_smccc_smc(EXYNOS850_SMC_PD_ONOFF, on ? EXYNOS850_SMC_WAKEUP_PD_DOWN : 0,
		      dpu->pd.need_smc, EXYNOS850_SMC_TZPC_GROUP, 0, 0, 0, 0, &res);
	if (res.a0)
		return -EIO;

	return 0;
}

static void dpu_save_registers(struct dpu_pd *dpu)
{
	int i;

	for (i = 0; i < ARRAY_SIZE(dpu->regs); i++)
		dpu->regs[i].value = readl(dpu->regs[i].base + dpu->regs[i].offset);
	dpu->restore_valid = true;
}

static void dpu_restore_registers(struct dpu_pd *dpu)
{
	int i;

	if (!dpu->restore_valid)
		return;

	for (i = 0; i < ARRAY_SIZE(dpu->regs); i++)
		writel(dpu->regs[i].value, dpu->regs[i].base + dpu->regs[i].offset);

	writel((readl(dpu->cmu + 0x3030) & ~0x7) | 0x6, dpu->cmu + 0x3030);
	dpu->restore_valid = false;
}

static int exynos_dpu_power_on(struct generic_pm_domain *genpd)
{
	struct dpu_pd *dpu = container_of(genpd, struct dpu_pd, pd.genpd);
	int ret;

	mutex_lock(&dpu->pd.access_lock);

	ret = dpu_pmu_write(dpu, DPU_PMU_CONFIG, DPU_PMU_STATUS_MASK,
			    DPU_PMU_STATUS_MASK);
	if (ret)
		goto out;

	ret = dpu_wait_status(dpu, true);
	if (ret)
		goto out;

	ret = dpu_tzpc_control(dpu, true);
	if (ret)
		goto out;

	dpu_restore_registers(dpu);
out:
	mutex_unlock(&dpu->pd.access_lock);
	return ret;
}

static int exynos_dpu_power_off(struct generic_pm_domain *genpd)
{
	struct dpu_pd *dpu = container_of(genpd, struct dpu_pd, pd.genpd);
	int ret;

	mutex_lock(&dpu->pd.access_lock);

	dpu_save_registers(dpu);
	ret = dpu_tzpc_control(dpu, false);
	if (ret)
		goto out;

	writel((readl(dpu->cmu + 0x3030) & ~0x7) | 0x2, dpu->cmu + 0x3030);

	ret = dpu_pmu_write(dpu, DPU_PMU_CONFIG, DPU_PMU_STATUS_MASK, 0);
	if (ret)
		goto out;

	ret = dpu_wait_status(dpu, false);
out:
	mutex_unlock(&dpu->pd.access_lock);
	return ret;
}

static int exynos_dpu_check_status(struct exynos_pm_domain *pd)
{
	struct dpu_pd *dpu = container_of(pd, struct dpu_pd, pd);
	u32 value;
	int ret;

	ret = dpu_pmu_read(dpu, DPU_PMU_STATUS, &value);
	if (ret)
		return ret;

	return !!(value & DPU_PMU_STATUS_MASK);
}

static int exynos_dpu_init_regs(struct dpu_pd *dpu)
{
	static const u32 cmu_offsets[] = {
		0x1800, 0x0600, 0x3038, 0x3034, 0x3030, 0x302c, 0x3028,
		0x3024, 0x3020, 0x301c, 0x3018, 0x3014, 0x0800,
	};
	int i = 0;

	for (; i < ARRAY_SIZE(cmu_offsets); i++) {
		dpu->regs[i].base = dpu->cmu;
		dpu->regs[i].offset = cmu_offsets[i];
	}

	dpu->regs[i].base = dpu->sysreg;
	dpu->regs[i++].offset = 0x0104;
	dpu->regs[i].base = dpu->dpp;
	dpu->regs[i++].offset = 0x4a54;
	dpu->regs[i].base = dpu->dma;
	dpu->regs[i++].offset = 0x1058;
	dpu->regs[i].base = dpu->dma;
	dpu->regs[i++].offset = 0x2058;
	dpu->regs[i].base = dpu->dma;
	dpu->regs[i++].offset = 0x3058;
	dpu->regs[i].base = dpu->dma;
	dpu->regs[i++].offset = 0x4058;

	return i == ARRAY_SIZE(dpu->regs) ? 0 : -EINVAL;
}

static int g3d_pmu_read(struct g3d_pd *g3d, u32 offset, u32 *value)
{
	return regmap_read(g3d->pmureg, offset, value);
}

static int g3d_wait_status(struct g3d_pd *g3d, bool on)
{
	u32 value;
	int ret;
	int i;

	for (i = 0; i < DPU_POLL_US; i++) {
		ret = g3d_pmu_read(g3d, G3D_PMU_STATUS, &value);
		if (ret)
			return ret;
		if (!!(value & G3D_PMU_STATUS_MASK) == on)
			return 0;
		udelay(1);
	}

	return -ETIMEDOUT;
}

static int g3d_wait_pll_lock(struct g3d_pd *g3d)
{
	int i;

	for (i = 0; i < DPU_POLL_US; i++) {
		if (readl(g3d->cmu + G3D_PLL_CON3_OFFSET) & G3D_PLL_LOCK_MASK)
			return 0;
		udelay(1);
	}

	return -ETIMEDOUT;
}

static int g3d_tzpc_control(struct g3d_pd *g3d, bool on)
{
	struct arm_smccc_res res;

	arm_smccc_smc(EXYNOS850_SMC_PD_ONOFF, on ? EXYNOS850_SMC_WAKEUP_PD_DOWN : 0,
		      g3d->pd.need_smc, EXYNOS850_SMC_TZPC_GROUP, 0, 0, 0, 0, &res);
	if (res.a0)
		return -EIO;

	return 0;
}

static void g3d_save_registers(struct g3d_pd *g3d)
{
	int i;

	for (i = 0; i < ARRAY_SIZE(g3d->regs); i++)
		g3d->regs[i].value = readl(g3d->regs[i].base + g3d->regs[i].offset) &
				     g3d->regs[i].mask;
	g3d->restore_valid = true;
}

static void g3d_restore_register(const struct g3d_save_reg *reg)
{
	if (reg->mask == U32_MAX) {
		writel(reg->value, reg->base + reg->offset);
		return;
	}

	writel((readl(reg->base + reg->offset) & ~reg->mask) |
	       (reg->value & reg->mask), reg->base + reg->offset);
}

static int g3d_restore_registers(struct g3d_pd *g3d)
{
	int i;
	int ret;

	if (g3d->restore_valid) {
		for (i = 0; i < G3D_PLL_CON3_SAVE_INDEX; i++)
			g3d_restore_register(&g3d->regs[i]);
		g3d_restore_register(&g3d->regs[G3D_PLL_CON3_SAVE_INDEX]);
	}

	if (readl(g3d->cmu + G3D_PLL_CON3_OFFSET) & G3D_PLL_ENABLE_MASK) {
		ret = g3d_wait_pll_lock(g3d);
		if (ret)
			return ret;
		writel(readl(g3d->cmu + G3D_PLL_CON0_OFFSET) | G3D_PLL_MUX_MASK,
		       g3d->cmu + G3D_PLL_CON0_OFFSET);
	}

	if (g3d->restore_valid) {
		for (i = G3D_PLL_CON3_SAVE_INDEX + 1; i < ARRAY_SIZE(g3d->regs); i++)
			g3d_restore_register(&g3d->regs[i]);
		g3d->restore_valid = false;
	}

	return 0;
}

static int exynos_g3d_power_on(struct generic_pm_domain *genpd)
{
	struct g3d_pd *g3d = container_of(genpd, struct g3d_pd, pd.genpd);
	int ret;

	mutex_lock(&g3d->pd.access_lock);

	ret = regmap_update_bits(g3d->pmureg, G3D_PMU_CONFIG, G3D_PMU_STATUS_MASK,
				 G3D_PMU_STATUS_MASK);
	if (ret)
		goto out;
	ret = g3d_wait_status(g3d, true);
	if (ret)
		goto out;
	ret = g3d_tzpc_control(g3d, true);
	if (ret)
		goto out;
	ret = g3d_restore_registers(g3d);
out:
	mutex_unlock(&g3d->pd.access_lock);
	return ret;
}

static int exynos_g3d_power_off(struct generic_pm_domain *genpd)
{
	struct g3d_pd *g3d = container_of(genpd, struct g3d_pd, pd.genpd);
	int ret;

	mutex_lock(&g3d->pd.access_lock);

	g3d_save_registers(g3d);
	ret = g3d_tzpc_control(g3d, false);
	if (ret)
		goto out;

	ret = regmap_update_bits(g3d->pmureg, G3D_PMU_CONFIG, G3D_PMU_STATUS_MASK, 0);
	if (ret)
		goto out;
	ret = g3d_wait_status(g3d, false);
out:
	mutex_unlock(&g3d->pd.access_lock);
	return ret;
}

static int exynos_g3d_check_status(struct exynos_pm_domain *pd)
{
	struct g3d_pd *g3d = container_of(pd, struct g3d_pd, pd);
	u32 value;
	int ret;

	ret = g3d_pmu_read(g3d, G3D_PMU_STATUS, &value);
	if (ret)
		return ret;

	return !!(value & G3D_PMU_STATUS_MASK);
}

static int exynos_g3d_init_regs(struct g3d_pd *g3d)
{
	int i = 0;

	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->sysreg, .offset = 0x0300,
					     .mask = 0x7 };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->sysreg, .offset = 0x0304,
					     .mask = 0x7 };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->sysreg, .offset = 0x0308,
					     .mask = 0x7 };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->cmu, .offset = 0x0000,
					     .mask = U32_MAX };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->cmu, .offset = 0x0108,
					     .mask = U32_MAX };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->cmu, .offset = 0x0110,
					     .mask = U32_MAX };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->cmu, .offset = 0x1804,
					     .mask = U32_MAX };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->cmu, .offset = 0x1000,
					     .mask = U32_MAX };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->cmu, .offset = 0x0600,
					     .mask = U32_MAX };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->cmu, .offset = 0x010c,
					     .mask = U32_MAX };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->cmu, .offset = 0x0104,
					     .mask = U32_MAX };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->cmu, .offset = 0x0820,
					     .mask = U32_MAX };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->cmu, .offset = 0x302c,
					     .mask = U32_MAX };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->cmu, .offset = 0x3028,
					     .mask = U32_MAX };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->cmu, .offset = 0x3024,
					     .mask = U32_MAX };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->cmu, .offset = 0x3020,
					     .mask = U32_MAX };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->cmu, .offset = 0x301c,
					     .mask = U32_MAX };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->cmu, .offset = 0x3018,
					     .mask = U32_MAX };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->cmu, .offset = 0x3014,
					     .mask = U32_MAX };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->cmu, .offset = 0x3010,
					     .mask = U32_MAX };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->cmu, .offset = 0x0800,
					     .mask = 0x7 << 28 };
	g3d->regs[i++] = (struct g3d_save_reg){ .base = g3d->sysreg, .offset = 0x0104,
					     .mask = U32_MAX };

	return i == ARRAY_SIZE(g3d->regs) ? 0 : -EINVAL;
}

static int exynos_g3d_probe(struct platform_device *pdev)
{
	struct device_node *np = pdev->dev.of_node;
	struct g3d_pd *g3d;
	u32 need_smc = G3D_DEFAULT_SMC_ID;
	int status;
	int ret;

	g3d = devm_kzalloc(&pdev->dev, sizeof(*g3d), GFP_KERNEL);
	if (!g3d)
		return -ENOMEM;

	g3d->pd.name = "pd-g3d";
	g3d->pd.of_node = np;
	g3d->pd.check_status = exynos_g3d_check_status;
	g3d->pd.genpd.name = g3d->pd.name;
	g3d->pd.genpd.power_on = exynos_g3d_power_on;
	g3d->pd.genpd.power_off = exynos_g3d_power_off;

	mutex_init(&g3d->pd.access_lock);
	of_property_read_u32(np, "samsung,need-smc", &need_smc);
	g3d->pd.need_smc = need_smc;

	g3d->pmureg = exynos_get_pmu_regmap();
	if (IS_ERR(g3d->pmureg))
		return PTR_ERR(g3d->pmureg);

	g3d->cmu = devm_ioremap(&pdev->dev, G3D_CMU_BASE, SZ_64K);
	if (!g3d->cmu)
		return -ENOMEM;
	g3d->sysreg = devm_ioremap(&pdev->dev, G3D_SYSREG_BASE, SZ_64K);
	if (!g3d->sysreg)
		return -ENOMEM;

	ret = exynos_g3d_init_regs(g3d);
	if (ret)
		return ret;

	status = exynos_g3d_check_status(&g3d->pd);
	if (status < 0)
		return status;

	ret = pm_genpd_init(&g3d->pd.genpd, NULL, !status);
	if (ret)
		return ret;

	ret = of_genpd_add_provider_simple(np, &g3d->pd.genpd);
	if (ret) {
		pm_genpd_remove(&g3d->pd.genpd);
		return ret;
	}

	g3d_domain = &g3d->pd;
	platform_set_drvdata(pdev, g3d);
	dev_info(&pdev->dev, "G3D power domain initialized (%s)\n",
		 status ? "on" : "off");
	return 0;
}

static void exynos_g3d_remove(struct platform_device *pdev)
{
	struct g3d_pd *g3d = platform_get_drvdata(pdev);

	of_genpd_del_provider(g3d->pd.of_node);
	pm_genpd_remove(&g3d->pd.genpd);
	g3d_domain = NULL;
}

static int exynos_dpu_probe(struct platform_device *pdev)
{
	struct device_node *np = pdev->dev.of_node;
	struct dpu_pd *dpu;
	u32 need_smc = DPU_DEFAULT_SMC_ID;
	bool boot_on;
	int status;
	int ret;

	dpu = devm_kzalloc(&pdev->dev, sizeof(*dpu), GFP_KERNEL);
	if (!dpu)
		return -ENOMEM;

	dpu->pd.name = "pd-dpu";
	dpu->pd.of_node = np;
	dpu->pd.check_status = exynos_dpu_check_status;
	dpu->pd.genpd.name = dpu->pd.name;
	dpu->pd.genpd.power_on = exynos_dpu_power_on;
	dpu->pd.genpd.power_off = exynos_dpu_power_off;

	mutex_init(&dpu->pd.access_lock);
	of_property_read_u32(np, "samsung,need-smc", &need_smc);
	dpu->pd.need_smc = need_smc;

	dpu->pmureg = exynos_get_pmu_regmap();
	if (IS_ERR(dpu->pmureg))
		return PTR_ERR(dpu->pmureg);

	dpu->cmu = devm_ioremap(&pdev->dev, DPU_CMU_BASE, SZ_64K);
	if (!dpu->cmu)
		return -ENOMEM;
	dpu->sysreg = devm_ioremap(&pdev->dev, DPU_SYSREG_BASE, SZ_64K);
	if (!dpu->sysreg)
		return -ENOMEM;
	dpu->dpp = devm_ioremap(&pdev->dev, DPU_DPP_BASE, SZ_64K);
	if (!dpu->dpp)
		return -ENOMEM;
	dpu->dma = devm_ioremap(&pdev->dev, DPU_DMA_BASE, SZ_64K);
	if (!dpu->dma)
		return -ENOMEM;

	ret = exynos_dpu_init_regs(dpu);
	if (ret)
		return ret;

	status = exynos_dpu_check_status(&dpu->pd);
	if (status < 0)
		return status;

	boot_on = of_property_read_bool(np, "pd-boot-on");
	if (boot_on && !status) {
		dev_err(&pdev->dev, "boot-on DPU domain is powered off\n");
		return -ENODEV;
	}
	if (boot_on)
		dpu->pd.genpd.flags |= GENPD_FLAG_ALWAYS_ON;

	ret = pm_genpd_init(&dpu->pd.genpd, NULL, !status);
	if (ret)
		return ret;

	ret = of_genpd_add_provider_simple(np, &dpu->pd.genpd);
	if (ret) {
		pm_genpd_remove(&dpu->pd.genpd);
		return ret;
	}

	dpu_domain = &dpu->pd;
	platform_set_drvdata(pdev, dpu);
	dev_info(&pdev->dev, "DPU power domain initialized (%s)\n",
		 status ? "on" : "off");
	return 0;
}

static void exynos_dpu_remove(struct platform_device *pdev)
{
	struct dpu_pd *dpu = platform_get_drvdata(pdev);

	of_genpd_del_provider(dpu->pd.of_node);
	pm_genpd_remove(&dpu->pd.genpd);
	dpu_domain = NULL;
}

struct exynos_pm_domain *exynos_pd_lookup_name(const char *domain_name)
{
	if (dpu_domain && !strcmp(domain_name, dpu_domain->name))
		return dpu_domain;
	if (g3d_domain && !strcmp(domain_name, g3d_domain->name))
		return g3d_domain;
	return NULL;
}
EXPORT_SYMBOL_GPL(exynos_pd_lookup_name);

int exynos_pd_status(struct exynos_pm_domain *pd)
{
	if (!pd || !pd->check_status)
		return -EINVAL;
	return pd->check_status(pd);
}
EXPORT_SYMBOL_GPL(exynos_pd_status);

int exynos_pd_booton_rel(const char *pd_name)
{
	struct exynos_pm_domain *pd = exynos_pd_lookup_name(pd_name);

	if (!pd)
		return -EINVAL;
	if (of_property_read_bool(pd->of_node, "pd-boot-on"))
		pd->genpd.flags &= ~GENPD_FLAG_ALWAYS_ON;
	return 0;
}
EXPORT_SYMBOL_GPL(exynos_pd_booton_rel);

static int exynos_pd_probe(struct platform_device *pdev)
{
	if (of_device_is_compatible(pdev->dev.of_node, "samsung,exynos850-g3d-pd"))
		return exynos_g3d_probe(pdev);

	return exynos_dpu_probe(pdev);
}

static void exynos_pd_remove(struct platform_device *pdev)
{
	if (of_device_is_compatible(pdev->dev.of_node, "samsung,exynos850-g3d-pd"))
		exynos_g3d_remove(pdev);
	else
		exynos_dpu_remove(pdev);
}

static const struct of_device_id exynos_pd_of_match[] = {
	{ .compatible = "samsung,exynos850-pd" },
	{ .compatible = "samsung,exynos850-g3d-pd" },
	{ }
};
MODULE_DEVICE_TABLE(of, exynos_pd_of_match);

static struct platform_driver exynos_pd_driver = {
	.probe = exynos_pd_probe,
	.remove = exynos_pd_remove,
	.driver = {
		.name = "exynos850-pd",
		.of_match_table = exynos_pd_of_match,
	},
};

static int __init exynos_pd_init(void)
{
	return platform_driver_register(&exynos_pd_driver);
}
fs_initcall(exynos_pd_init);

MODULE_LICENSE("GPL");
