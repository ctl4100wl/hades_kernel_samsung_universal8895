#include <linux/module.h>
#include <linux/exynos-ss.h>
#include <soc/samsung/ect_parser.h>
#include <soc/samsung/cal-if.h>
#include <dt-bindings/clock/exynos8895.h>

#include "pwrcal-env.h"
#include "pwrcal-rae.h"
#include "cmucal.h"
#include "ra.h"
#include "acpm_dvfs.h"
#include "fvmap.h"
#include "asv.h"

#include "pmucal_system.h"
#include "pmucal_local.h"
#include "pmucal_cpu.h"
#include "pmucal_rae.h"

unsigned int cal_clk_is_enabled(unsigned int id)
{
	return 0;
}

unsigned long cal_dfs_get_max_freq(unsigned int id)
{
	return vclk_get_max_freq(id);
}

unsigned long cal_dfs_get_min_freq(unsigned int id)
{
	return vclk_get_min_freq(id);
}

unsigned int cal_dfs_get_lv_num(unsigned int id)
{
	return vclk_get_lv_num(id);
}

unsigned long cal_dfs_get_hw_max_freq(unsigned int id)
{
	return vclk_get_hw_max_freq(id);
}

int cal_dfs_set_max_freq(unsigned int id, unsigned int freq)
{
	return vclk_set_max_freq(id, freq);
}

#ifdef CONFIG_HADES_EXYNOS8895_OC
#define HADES_OC_MAX_LEVELS	32

struct hades_oc_domain {
	const char *name;
	unsigned int id;
	unsigned int target;
};

static unsigned int __init hades_oc_snap_to_level(unsigned int id,
						  unsigned int target)
{
	unsigned long rates[HADES_OC_MAX_LEVELS];
	unsigned int best = 0;
	int num, i;

	num = cal_dfs_get_lv_num(id);
	if (num <= 0 || num > HADES_OC_MAX_LEVELS)
		return 0;
	if (cal_dfs_get_rate_table(id, rates) != num)
		return 0;

	for (i = 0; i < num; i++)
		if (rates[i] <= target && rates[i] > best)
			best = rates[i];

	return best;
}

static void __init hades_oc_unlock_domains(void)
{
	struct hades_oc_domain domains[] = {
		{ "little", ACPM_DVFS_CPUCL1, CONFIG_HADES_OC_LITTLE_MAX_KHZ },
		{ "big", ACPM_DVFS_CPUCL0, CONFIG_HADES_OC_BIG_MAX_KHZ },
		{ "gpu", ACPM_DVFS_G3D, CONFIG_HADES_OC_G3D_MAX_KHZ },
	};
	int i;

	for (i = 0; i < ARRAY_SIZE(domains); i++) {
		unsigned int stock = cal_dfs_get_max_freq(domains[i].id);
		unsigned int hw = cal_dfs_get_hw_max_freq(domains[i].id);
		unsigned int target;
		int ret;

		if (!stock || !hw) {
			pr_warn("hades-oc: %s DVFS table unavailable\n",
				domains[i].name);
			continue;
		}

		target = hades_oc_snap_to_level(domains[i].id,
					      min(domains[i].target, hw));
		if (!target) {
			pr_warn("hades-oc: %s target unavailable\n",
				domains[i].name);
			continue;
		}

		ret = cal_dfs_set_max_freq(domains[i].id, target);
		if (ret) {
			pr_err("hades-oc: %s ceiling %u kHz failed: %d\n",
			       domains[i].name, target, ret);
			continue;
		}

		pr_info("hades-oc: %s ceiling %u -> %u kHz (ECT max %u)\n",
			domains[i].name, stock, target, hw);
	}
}
#else
static inline void hades_oc_unlock_domains(void) { }
#endif

int cal_dfs_get_bigturbo_max_freq(unsigned int *table)
{
	return vclk_get_bigturbo_table(table);
}

int cal_dfs_set_rate(unsigned int id, unsigned long rate)
{
	struct vclk *vclk;
	int ret;

	if (IS_ACPM_VCLK(id)) {
		ret = exynos_acpm_set_rate(GET_IDX(id), rate);
		if (!ret) {
			vclk = cmucal_get_node(id);
			if (vclk)
				vclk->vrate = rate;
		}
	} else {
		ret = vclk_set_rate(id, rate);
	}

	return ret;
}

int cal_dfs_set_rate_switch(unsigned int id, unsigned long switch_rate)
{
	int ret = 0;

	ret = vclk_set_rate_switch(id, switch_rate);

	return ret;
}

int cal_dfs_set_rate_restore(unsigned int id, unsigned long switch_rate)
{
	int ret = 0;

	ret = vclk_set_rate_restore(id, switch_rate);

	return ret;
}

unsigned long cal_dfs_cached_get_rate(unsigned int id)
{
	int ret;

	ret = vclk_get_rate(id);

	return ret;
}

unsigned long cal_dfs_get_rate(unsigned int id)
{
	int ret;

	ret = vclk_recalc_rate(id);

	return ret;
}

int cal_dfs_get_rate_table(unsigned int id, unsigned long *table)
{
	int ret;

	ret = vclk_get_rate_table(id, table);

	return ret;
}

int cal_clk_setrate(unsigned int id, unsigned long rate)
{
	int ret = -EINVAL;

	ret = vclk_set_rate(id, rate);

	return ret;
}

unsigned long cal_clk_getrate(unsigned int id)
{
	int ret = 0;

	ret = vclk_recalc_rate(id);

	return ret;
}

int cal_clk_enable(unsigned int id)
{
	int ret = 0;

	ret = vclk_set_enable(id);

	return ret;
}

int cal_clk_disable(unsigned int id)
{
	int ret = 0;

	ret = vclk_set_disable(id);

	return ret;
}

int cal_qch_init(unsigned int id, unsigned int use_qch)
{
	int ret = 0;

	ret = ra_set_qch(id, use_qch, 0, 0);

	return ret;
}

unsigned int cal_dfs_get_boot_freq(unsigned int id)
{
	return vclk_get_boot_freq(id);
}

unsigned int cal_dfs_get_resume_freq(unsigned int id)
{
	return vclk_get_resume_freq(id);
}

int cal_pd_control(unsigned int id, int on)
{
	unsigned int index;

	if ((id & 0xFFFF0000) != BLKPWR_MAGIC)
		return -1;

	index = id & 0x0000FFFF;

	if (on)
		return pmucal_local_enable(index);
	else
		return pmucal_local_disable(index);
}

int cal_pd_status(unsigned int id)
{
	unsigned int index;

	if ((id & 0xFFFF0000) != BLKPWR_MAGIC)
		return -1;

	index = id & 0x0000FFFF;

	return pmucal_local_is_enabled(index);
}

int cal_pm_enter(int mode)
{
	return pmucal_system_enter(mode);
}

int cal_pm_exit(int mode)
{
	return pmucal_system_exit(mode);
}

int cal_pm_earlywakeup(int mode)
{
	return pmucal_system_earlywakeup(mode);
}

int cal_cpu_enable(unsigned int cpu)
{
	return pmucal_cpu_enable(cpu);
}

int cal_cpu_disable(unsigned int cpu)
{
	return pmucal_cpu_disable(cpu);
}

int cal_cpu_status(unsigned int cpu)
{
	return pmucal_cpu_is_enabled(cpu);
}

int cal_cluster_enable(unsigned int cluster)
{
	return pmucal_cpu_cluster_enable(cluster);
}

int cal_cluster_disable(unsigned int cluster)
{
	return pmucal_cpu_cluster_disable(cluster);
}

int cal_cluster_status(unsigned int cluster)
{
	return pmucal_cpu_cluster_is_enabled(cluster);
}

int cal_dfs_get_asv_table(unsigned int id, unsigned int *table)
{
	return fvmap_get_voltage_table(id, table);
}

void cal_dfs_set_volt_margin(unsigned int id, int volt)
{
	if (IS_ACPM_VCLK(id))
		exynos_acpm_set_volt_margin(id, volt);
}

int cal_dfs_get_rate_asv_table(unsigned int id,
					struct dvfs_rate_volt *table)
{
	unsigned long rate[48];
	unsigned int volt[48];
	int num_of_entry;
	int idx;

	num_of_entry = cal_dfs_get_rate_table(id, rate);
	if (num_of_entry == 0)
		return 0;

#ifdef CONFIG_HADES_EXYNOS8895_OC
	if (id == ACPM_DVFS_G3D) {
		for (idx = 0; idx < num_of_entry; idx++)
			table[idx].rate = rate[idx];

		return hades_fvmap_match_rates(id, table, num_of_entry);
	}
#endif

	if (num_of_entry != cal_dfs_get_asv_table(id, volt))
		return 0;

	for (idx = 0; idx < num_of_entry; idx++) {
		table[idx].rate = rate[idx];
		table[idx].volt = volt[idx];
	}

	return num_of_entry;
}

int cal_asv_get_ids_info(unsigned int id)
{
	return asv_get_ids_info(id);
}

int cal_asv_get_grp(unsigned int id)
{
	return asv_get_grp(id);
}

int cal_asv_get_tablever(void)
{
	return asv_get_table_ver();
}

int __init cal_if_init(void *dev)
{
	static int cal_initialized;
	int ret;

	if (cal_initialized == 1)
		return 0;

	ect_parse_binary_header();

	vclk_initialize();

	/*
	 * Raise only the ECT frequency ceilings before cpufreq and Mali read
	 * their tables. Voltage data remains owned by firmware.
	 */
	hades_oc_unlock_domains();

	if (cal_data_init)
		cal_data_init();

	ret = pmucal_rae_init();
	if (ret < 0)
		return ret;

	ret = pmucal_system_init();
	if (ret < 0)
		return ret;

	ret = pmucal_local_init();
	if (ret < 0)
		return ret;

	ret = pmucal_cpu_init();
	if (ret < 0)
		return ret;

	exynos_acpm_set_device(dev);

	cal_initialized = 1;

	return 0;
}
