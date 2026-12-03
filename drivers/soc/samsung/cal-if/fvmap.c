#include <linux/types.h>
#include <linux/cpufreq.h>
#include <linux/kobject.h>
#include <linux/mutex.h>
#include <dt-bindings/clock/exynos8895.h>
#include <linux/kernel.h>
#include <linux/slab.h>
#include <linux/io.h>
#include <linux/debugfs.h>
#include <linux/uaccess.h>
#include <soc/samsung/cal-if.h>

#include "fvmap.h"
#include "cmucal.h"
#include "vclk.h"
#include "ra.h"
#include "acpm_dvfs.h"

#define FVMAP_SIZE		(SZ_8K)

void __iomem *fvmap_base;
void __iomem *sram_fvmap_base;

int init_margin_table[10];

int set_mif_volt;
int set_int_volt;
int set_cpucl0_volt;
int set_cpucl1_volt;
int set_g3d_volt;
int set_intcam_volt;
int set_cam_volt;
int set_disp_volt;
int set_g3dm_volt;
int set_cp_volt;

static int __init get_mif_volt(char *str)
{
	get_option(&str, &set_mif_volt);
	init_margin_table[0] = set_mif_volt;
	return 0;
}
early_param("mif", get_mif_volt);

static int __init get_int_volt(char *str)
{
	get_option(&str, &set_int_volt);
	init_margin_table[1] = set_int_volt;
	return 0;
}
early_param("int", get_int_volt);

static int __init get_cpucl0_volt(char *str)
{
	get_option(&str, &set_cpucl0_volt);
	init_margin_table[2] = set_cpucl0_volt;
	return 0;
}
early_param("big", get_cpucl0_volt);

static int __init get_cpucl1_volt(char *str)
{
	get_option(&str, &set_cpucl1_volt);
	init_margin_table[3] = set_cpucl1_volt;
	return 0;
}
early_param("lit", get_cpucl1_volt);

static int __init get_g3d_volt(char *str)
{
	get_option(&str, &set_g3d_volt);
	init_margin_table[4] = set_g3d_volt;
	return 0;
}
early_param("g3d", get_g3d_volt);

static int __init get_intcam_volt(char *str)
{
	get_option(&str, &set_intcam_volt);
	init_margin_table[5] = set_intcam_volt;
	return 0;
}
early_param("intcam", get_intcam_volt);

static int __init get_cam_volt(char *str)
{
	get_option(&str, &set_cam_volt);
	init_margin_table[6] = set_cam_volt;
	return 0;
}
early_param("cam", get_cam_volt);

static int __init get_disp_volt(char *str)
{
	get_option(&str, &set_disp_volt);
	init_margin_table[7] = set_disp_volt;
	return 0;
}
early_param("disp", get_disp_volt);

static int __init get_g3dm_volt(char *str)
{
	get_option(&str, &set_g3dm_volt);
	init_margin_table[8] = set_g3dm_volt;
	return 0;
}
early_param("g3dm", get_g3dm_volt);

static int __init get_cp_volt(char *str)
{
	get_option(&str, &set_cp_volt);
	init_margin_table[9] = set_cp_volt;
	return 0;
}
early_param("cp", get_cp_volt);

int fvmap_set_raw_voltage_table(unsigned int id, int uV)
{
	struct fvmap_header *fvmap_header;
	struct rate_volt_header *fv_table;
	int num_of_lv;
	int idx, i;

	idx = GET_IDX(id);

	fvmap_header = sram_fvmap_base;
	fv_table = sram_fvmap_base + fvmap_header[idx].o_ratevolt;
	num_of_lv = fvmap_header[idx].num_of_lv;

	for (i = 0; i < num_of_lv; i++)
		fv_table->table[i].volt += uV;

	return 0;
}

int fvmap_get_voltage_table(unsigned int id, unsigned int *table)
{
	struct fvmap_header *fvmap_header = fvmap_base;
	struct rate_volt_header *fv_table;
	int idx, i;
	int num_of_lv;

	if (!IS_ACPM_VCLK(id))
		return 0;

	idx = GET_IDX(id);

	fvmap_header = fvmap_base;
	fv_table = fvmap_base + fvmap_header[idx].o_ratevolt;
	num_of_lv = fvmap_header[idx].num_of_lv;

	for (i = 0; i < num_of_lv; i++)
		table[i] = fv_table->table[i].volt;

	return num_of_lv;

}

int fvmap_get_raw_voltage_table(unsigned int id)
{
	struct fvmap_header *fvmap_header;
	struct rate_volt_header *fv_table;
	int idx, i;
	int num_of_lv;
	unsigned int table[20];

	idx = GET_IDX(id);

	fvmap_header = sram_fvmap_base;
	fv_table = sram_fvmap_base + fvmap_header[idx].o_ratevolt;
	num_of_lv = fvmap_header[idx].num_of_lv;

	for (i = 0; i < num_of_lv; i++)
		table[i] = fv_table->table[i].volt;

	for (i = 0; i < num_of_lv; i++)
		printk("dvfs id : %d  %d Khz : %d uv\n", ACPM_VCLK_TYPE | id, fv_table->table[i].rate, table[i]);

	return 0;
}

#ifdef CONFIG_HADES_EXYNOS8895_OC
#define HADES_VOLT_STEP_UV 6250

static DEFINE_MUTEX(hades_fvmap_lock);

static struct rate_volt *hades_volt_rows(unsigned int id, unsigned int *count,
				       unsigned int *offset)
{
	struct fvmap_header *header = fvmap_base;
	unsigned int idx = GET_IDX(id);

	if (!header || !sram_fvmap_base || !IS_ACPM_VCLK(id) ||
	    idx >= cmucal_get_list_size(ACPM_VCLK_TYPE))
		return NULL;

	*count = header[idx].num_of_lv;
	*offset = header[idx].o_ratevolt;
	if (!*count || *offset > FVMAP_SIZE ||
	    !IS_ALIGNED(*offset, sizeof(unsigned int)) ||
	    *count > (FVMAP_SIZE - *offset) / sizeof(struct rate_volt))
		return NULL;

	return (void *)header + *offset;
}

/*
 * A2N R66 provides voltages for the Exynos8895 G3D overclock levels.
 * Seed zero-voltage SRAM slots before taking the Linux snapshot.
 */
static void hades_fvmap_seed_g3d(unsigned int id)
{
	static const struct rate_volt fallback[] = {
		{ 683000, 750000 },
		{ 764000, 800000 },
		{ 839000, 850000 },
	};
	struct rate_volt __iomem *live;
	unsigned long max_rate;
	unsigned int count, offset, rate, volt, i, j;

	if (id != ACPM_DVFS_G3D || !hades_volt_rows(id, &count, &offset))
		return;

	max_rate = cal_dfs_get_max_freq(id);
	live = sram_fvmap_base + offset;
	for (i = 0; i < count; i++) {
		rate = readl(&live[i].rate);
		if (rate > max_rate || readl(&live[i].volt))
			continue;

		for (j = 0; j < ARRAY_SIZE(fallback); j++) {
			if (rate != fallback[j].rate)
				continue;

			volt = fallback[j].volt;
			writel(volt, &live[i].volt);
			if (readl(&live[i].volt) == volt)
				pr_info("hades-oc: G3D %u kHz FVMAP seeded at %u uV\n",
					rate, volt);
			else
				pr_warn("hades-oc: G3D %u kHz FVMAP write did not stick\n",
					rate);
			break;
		}
	}
}

/* Match the ECT clock list to firmware slots by frequency. */
int hades_fvmap_match_rates(unsigned int id, struct dvfs_rate_volt *table,
			   unsigned int entries)
{
	struct rate_volt *rows;
	unsigned int count, offset, i, j;

	mutex_lock(&hades_fvmap_lock);
	rows = hades_volt_rows(id, &count, &offset);
	if (!rows) {
		mutex_unlock(&hades_fvmap_lock);
		return 0;
	}

	for (i = 0; i < entries; i++) {
		table[i].volt = 0;
		for (j = 0; j < count; j++) {
			if (rows[j].rate == table[i].rate) {
				table[i].volt = rows[j].volt;
				break;
			}
		}
	}
	mutex_unlock(&hades_fvmap_lock);
	return entries;
}
#endif

static void fvmap_copy_from_sram(void __iomem *map_base, void __iomem *sram_base)
{
	struct fvmap_header *fvmap_header, *header;
	struct rate_volt_header *old, *new;
	struct clocks *clks;
	struct pll_header *plls;
	struct vclk *vclk;
	struct cmucal_clk *clk_node;
	unsigned int paddr_offset, fvaddr_offset;
	int size;
	int i, j;

	fvmap_header = map_base;
	header = sram_base;

	size = cmucal_get_list_size(ACPM_VCLK_TYPE);

	for (i = 0; i < size; i++) {
		/* load fvmap info */
		fvmap_header[i].dvfs_type = header[i].dvfs_type;
		fvmap_header[i].num_of_lv = header[i].num_of_lv;
		fvmap_header[i].num_of_members = header[i].num_of_members;
		fvmap_header[i].num_of_pll = header[i].num_of_pll;
		fvmap_header[i].num_of_mux = header[i].num_of_mux;
		fvmap_header[i].num_of_div = header[i].num_of_div;
		fvmap_header[i].gearratio = header[i].gearratio;
		fvmap_header[i].init_lv = header[i].init_lv;
		fvmap_header[i].num_of_gate = header[i].num_of_gate;
		fvmap_header[i].reserved[0] = header[i].reserved[0];
		fvmap_header[i].reserved[1] = header[i].reserved[1];
		fvmap_header[i].block_addr[0] = header[i].block_addr[0];
		fvmap_header[i].block_addr[1] = header[i].block_addr[1];
		fvmap_header[i].block_addr[2] = header[i].block_addr[2];
		fvmap_header[i].o_members = header[i].o_members;
		fvmap_header[i].o_ratevolt = header[i].o_ratevolt;
		fvmap_header[i].o_tables = header[i].o_tables;

		vclk = cmucal_get_node(ACPM_VCLK_TYPE | i);
		if (vclk == NULL)
			continue;
		pr_info("dvfs_type : %s - id : %x\n",
			vclk->name, fvmap_header[i].dvfs_type);
		pr_info("  num_of_lv      : %d\n", fvmap_header[i].num_of_lv);
		pr_info("  num_of_members : %d\n", fvmap_header[i].num_of_members);

#ifdef CONFIG_HADES_EXYNOS8895_OC
		hades_fvmap_seed_g3d(ACPM_VCLK_TYPE | i);
#endif
		old = sram_base + fvmap_header[i].o_ratevolt;
		new = map_base + fvmap_header[i].o_ratevolt;
		if (init_margin_table[i])
			cal_dfs_set_volt_margin(i | ACPM_VCLK_TYPE,
						init_margin_table[i]);

		for (j = 0; j < fvmap_header[i].num_of_lv; j++) {
			new->table[j].rate = old->table[j].rate;
			new->table[j].volt = old->table[j].volt;
			pr_info("  lv : [%7d], volt = %d uV\n",
				new->table[j].rate, new->table[j].volt);
		}

		for (j = 0; j < fvmap_header[i].num_of_pll; j++) {
			clks = sram_base + fvmap_header[i].o_members;
			plls = sram_base + clks->addr[j];
			clk_node = cmucal_get_node(vclk->list[j]);
			if (clk_node == NULL)
				continue;
			paddr_offset = clk_node->paddr & 0xFFFF;
			fvaddr_offset = plls->addr & 0xFFFF;
			if (paddr_offset == fvaddr_offset)
				continue;

			clk_node->paddr += fvaddr_offset - paddr_offset;
			clk_node->pll_con0 += fvaddr_offset - paddr_offset;
			if (clk_node->pll_con1)
				clk_node->pll_con1 += fvaddr_offset - paddr_offset;
		}
	}
}

int fvmap_init(void __iomem *sram_base)
{
	void __iomem *map_base;

	map_base = kzalloc(FVMAP_SIZE, GFP_KERNEL);

	fvmap_base = map_base;
	sram_fvmap_base = sram_base;
	pr_info("%s:fvmap initialize %pK\n", __func__, sram_base);
	fvmap_copy_from_sram(map_base, sram_base);

	if (IS_ENABLED(CONFIG_VDD_AUTO_CAL))
		exynos_acpm_vdd_auto_calibration(1);

	return 0;
}

#ifdef CONFIG_HADES_EXYNOS8895_OC
ssize_t hades_volt_table_show(unsigned int id, char *buf)
{
	unsigned long max_rate = cal_dfs_get_max_freq(id);
	unsigned long min_rate = cal_dfs_get_min_freq(id);
	unsigned int count, offset, i;
	struct rate_volt *rows;
	ssize_t len = 0;

	mutex_lock(&hades_fvmap_lock);
	rows = hades_volt_rows(id, &count, &offset);
	if (!rows || !max_rate) {
		len = -ENODEV;
		goto out;
	}

	for (i = 0; i < count; i++) {
		if (rows[i].rate > max_rate || rows[i].rate < min_rate)
			continue;
		len += scnprintf(buf + len, PAGE_SIZE - len, "%u %u\n",
				rows[i].rate, rows[i].volt);
	}
out:
	mutex_unlock(&hades_fvmap_lock);
	return len;
}
EXPORT_SYMBOL_GPL(hades_volt_table_show);

ssize_t hades_volt_table_store(unsigned int id, const char *buf, size_t len)
{
	unsigned int min_uv, max_uv, rate, uv, count, offset, i;
	struct rate_volt __iomem *live_rows;
	struct rate_volt *rows;
	ssize_t ret = -EINVAL;
	char input[40], *value, *rate_text;

	switch (id) {
	case ACPM_DVFS_CPUCL0:
		min_uv = 450000;
		max_uv = 1250000;
		break;
	case ACPM_DVFS_CPUCL1:
		min_uv = 600000;
		max_uv = 1100000;
		break;
	case ACPM_DVFS_G3D:
		min_uv = 600000;
		max_uv = 1300000;
		break;
	default:
		return -EOPNOTSUPP;
	}

	if (!len || len >= sizeof(input) || memchr(buf, '\0', len))
		return -EINVAL;
	memcpy(input, buf, len);
	input[len] = '\0';
	value = strim(input);
	rate_text = strsep(&value, " \t");
	if (!value || kstrtouint(rate_text, 10, &rate) ||
	    kstrtouint(skip_spaces(value), 10, &uv))
		return -EINVAL;

	if (uv < min_uv || uv > max_uv || rate < cal_dfs_get_min_freq(id) ||
	    rate > cal_dfs_get_max_freq(id))
		return -ERANGE;

	uv = DIV_ROUND_CLOSEST(uv, HADES_VOLT_STEP_UV) * HADES_VOLT_STEP_UV;

	mutex_lock(&hades_fvmap_lock);
	rows = hades_volt_rows(id, &count, &offset);
	if (!rows) {
		ret = -ENODEV;
		goto out;
	}

	live_rows = sram_fvmap_base + offset;
	for (i = 0; i < count; i++) {
		if (rows[i].rate != rate || readl(&live_rows[i].rate) != rate)
			continue;

		/* ACPM reads its SRAM voltage table when programming this rate. */
		writel(uv, &live_rows[i].volt);
		WRITE_ONCE(rows[i].volt, uv);
		ret = len;
		break;
	}
out:
	mutex_unlock(&hades_fvmap_lock);
	return ret;
}
EXPORT_SYMBOL_GPL(hades_volt_table_store);

static ssize_t cluster0_volt_table_show(struct kobject *kobj,
				       struct kobj_attribute *attr, char *buf)
{
	return hades_volt_table_show(ACPM_DVFS_CPUCL1, buf);
}

static ssize_t cluster0_volt_table_store(struct kobject *kobj,
					struct kobj_attribute *attr,
					const char *buf, size_t len)
{
	return hades_volt_table_store(ACPM_DVFS_CPUCL1, buf, len);
}

static ssize_t cluster1_volt_table_show(struct kobject *kobj,
				       struct kobj_attribute *attr, char *buf)
{
	return hades_volt_table_show(ACPM_DVFS_CPUCL0, buf);
}

static ssize_t cluster1_volt_table_store(struct kobject *kobj,
					struct kobj_attribute *attr,
					const char *buf, size_t len)
{
	return hades_volt_table_store(ACPM_DVFS_CPUCL0, buf, len);
}

static struct kobj_attribute cluster0_volt_table = __ATTR_RW(cluster0_volt_table);
static struct kobj_attribute cluster1_volt_table = __ATTR_RW(cluster1_volt_table);

static struct attribute *hades_cpu_voltage_attrs[] = {
	&cluster0_volt_table.attr,
	&cluster1_volt_table.attr,
	NULL,
};

static const struct attribute_group hades_cpu_voltage_group = {
	.attrs = hades_cpu_voltage_attrs,
};

static int __init hades_cpu_voltage_init(void)
{
	struct kobject *kobj;
	int ret;

	if (!fvmap_base || !cpufreq_global_kobject)
		return -ENODEV;

	kobj = kobject_create_and_add("mp-cpufreq", cpufreq_global_kobject);
	if (!kobj)
		return -ENOMEM;

	ret = sysfs_create_group(kobj, &hades_cpu_voltage_group);
	if (ret)
		kobject_put(kobj);

	return ret;
}
late_initcall(hades_cpu_voltage_init);
#endif
