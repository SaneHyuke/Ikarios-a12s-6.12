/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __SOC_SAMSUNG_EXYNOS_PD_H
#define __SOC_SAMSUNG_EXYNOS_PD_H

#include <linux/kconfig.h>
#include <linux/mutex.h>
#include <linux/pm_domain.h>

struct device_node;

struct exynos_pm_domain {
	struct generic_pm_domain genpd;
	const char *name;
	struct device_node *of_node;
	int (*check_status)(struct exynos_pm_domain *pd);
	struct mutex access_lock;
	unsigned int need_smc;
};

#if IS_ENABLED(CONFIG_EXYNOS_PD)
struct exynos_pm_domain *exynos_pd_lookup_name(const char *domain_name);
int exynos_pd_status(struct exynos_pm_domain *pd);
int exynos_pd_booton_rel(const char *pd_name);
#else
static inline struct exynos_pm_domain *exynos_pd_lookup_name(const char *domain_name)
{
	return NULL;
}

static inline int exynos_pd_status(struct exynos_pm_domain *pd)
{
	return 1;
}

static inline int exynos_pd_booton_rel(const char *pd_name)
{
	return 0;
}
#endif

#endif
