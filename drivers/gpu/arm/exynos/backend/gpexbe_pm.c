/* SPDX-License-Identifier: GPL-2.0 */

/*
 * (C) COPYRIGHT 2021 Samsung Electronics Inc. All rights reserved.
 *
 * This program is free software and is provided to you under the terms of the
 * GNU General Public License version 2 as published by the Free Software
 * Foundation, and any use by you of this program is subject to the terms
 * of such GNU licence.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, you can access it online at
 * http://www.gnu.org/licenses/gpl-2.0.html.
 */

#include <errno.h>

#include <soc/samsung/exynos-pd.h>

#include <gpex_utils.h>
#include <gpexbe_devicetree.h>

#include <gpexbe_pm.h>

static struct exynos_pm_domain *exynos_pm_domain;

int gpexbe_pm_get_status(void)
{
	int status;

	if (!exynos_pm_domain)
		return 0;

	status = exynos_pd_status(exynos_pm_domain);
	return status > 0 ? 1 : 0;
}

struct exynos_pm_domain *gpexbe_pm_get_exynos_pm_domain(void)
{
	return exynos_pm_domain;
}

void gpexbe_pm_access_lock(void)
{
	if (exynos_pm_domain)
		mutex_lock(&exynos_pm_domain->access_lock);
}

void gpexbe_pm_access_unlock(void)
{
	if (exynos_pm_domain)
		mutex_unlock(&exynos_pm_domain->access_lock);
}

int gpexbe_pm_pd_control_up(void)
{
	/* IFPO is deprecated and is not enabled for S5E3830. */
	return -EOPNOTSUPP;
}

int gpexbe_pm_pd_control_down(void)
{
	/* IFPO is deprecated and is not enabled for S5E3830. */
	return -EOPNOTSUPP;
}

int gpexbe_pm_init(void)
{
	const char *g3d_genpd_name = gpexbe_devicetree_get_str(g3d_genpd_name);

	if (!g3d_genpd_name)
		return -EINVAL;

	exynos_pm_domain = exynos_pd_lookup_name(g3d_genpd_name);
	if (!exynos_pm_domain)
		return -EPROBE_DEFER;

	return 0;
}

void gpexbe_pm_term(void)
{
	exynos_pm_domain = NULL;
}
