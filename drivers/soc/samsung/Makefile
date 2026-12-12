# SPDX-License-Identifier: GPL-2.0

obj-$(CONFIG_EXYNOS_ASV_ARM)	+= exynos5422-asv.o
obj-$(CONFIG_EXYNOS_CHIPID)	+= exynos_chipid.o
exynos_chipid-y			+= exynos-chipid.o exynos-asv.o

obj-$(CONFIG_EXYNOS_USI)	+= exynos-usi.o
obj-$(CONFIG_EXYNOS_CHIPID_V2)	+= exynos-chipid_v2.o

obj-$(CONFIG_EXYNOS_PMU)	+= exynos-pmu.o
obj-$(CONFIG_EXYNOS_PD)	+= exynos-pd.o
obj-$(CONFIG_EXYNOS_PD_EL3)	+= exynos-el3_mon.o
obj-$(CONFIG_EXYNOS_ACPM)	+= exynos_acpm.o
exynos_acpm-y := acpm/acpm_ipc.o acpm/acpm_mfd.o
exynos_acpm-$(CONFIG_EXYNOS_ACPM_DVFS) += acpm/acpm_dvfs.o

obj-$(CONFIG_EXYNOS_PMU_ARM_DRIVERS)	+= exynos3250-pmu.o exynos4-pmu.o \
					exynos5250-pmu.o exynos5420-pmu.o
obj-$(CONFIG_EXYNOS_REGULATOR_COUPLER) += exynos-regulator-coupler.o

obj-$(CONFIG_EXYNOS_MODEM_IF) += cpif/
obj-$(CONFIG_CAL_IF)		+= cal-if/
obj-$(CONFIG_ECT)			+= ect_parser/

obj-$(CONFIG_SAMSUNG_PM_CHECK)	+= s3c-pm-check.o
