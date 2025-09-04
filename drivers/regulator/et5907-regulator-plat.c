/*
 */

#include <linux/err.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/init.h>
#include <linux/slab.h>
#include <linux/device.h>
#include <linux/regmap.h>
#include <linux/interrupt.h>
#include <linux/notifier.h>
#include <linux/reboot.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/gpio.h>
#include <linux/of.h>
#include <linux/of_gpio.h>
#include <linux/of_device.h>
#include <linux/of_irq.h>
#include <linux/regulator/driver.h>
#include <linux/regulator/machine.h>
#include <linux/regulator/of_regulator.h>
#include <linux/string.h>
#include "et5907-regulator.h"

extern struct et5907 *et5907_chip_data;

#if 0
static int et5907_set_current_limit(struct regulator_dev *rdev, int min,
				    int max)
{
	return 0;
}

static int et5907_get_current_limit(struct regulator_dev *rdev)
{
	return 0;
}
#endif

#if 0
static int et5907_regulator_enable_regmap(struct regulator_dev *rdev)
{
	int ret;
	u8 reg_data = 0;
	ret = et5907_read_byte(et5907_chip_data, (u8)rdev->desc->enable_reg, &reg_data);
        dev_err(et5907_chip_data->dev,"%s:read reg=0x%02x error ret=%d\n",__func__,rdev->desc->enable_reg,ret);
	if (ret < 0){
		dev_err(et5907_chip_data->dev,"%s:read reg=0x%02x error ret=%d\n",__func__,rdev->desc->enable_reg,ret);
		return ret;
	}

	reg_data |= rdev->desc->enable_mask;
	dev_err(et5907_chip_data->dev,"%s:name=%s enable_reg=0x%02x,mask=0x%02x,reg_data=0x%02x\n",__func__,rdev->desc->name,rdev->desc->enable_reg,rdev->desc->enable_mask,reg_data);
	ret = et5907_write_byte(et5907_chip_data,(u8)rdev->desc->enable_reg,reg_data);
	if (ret < 0){
		dev_err(et5907_chip_data->dev,"%s:write error ret=%d\n",__func__,ret);
	}

	return ret;
}

static int et5907_regulator_disable_regmap(struct regulator_dev *rdev)
{
	int ret;
	u8 reg_data = 0;
	ret = et5907_read_byte(et5907_chip_data, (u8)rdev->desc->enable_reg, &reg_data);
	if (ret < 0){
		dev_err(et5907_chip_data->dev,"%s:read reg=0x%02x error ret=%d\n",__func__,rdev->desc->enable_reg,ret);
		return ret;
	}
	reg_data &= ~rdev->desc->enable_mask;
	dev_err(et5907_chip_data->dev,"%s:name=%s,enable_reg=0x%02x,mask=0x%02x,reg_data=0x%02x\n",__func__,rdev->desc->name,rdev->desc->enable_reg,rdev->desc->enable_mask,reg_data);

	ret = et5907_write_byte(et5907_chip_data,(u8)rdev->desc->enable_reg,reg_data);
	if (ret < 0){
		dev_err(et5907_chip_data->dev,"%s:write error ret=%d\n",__func__,ret);
	}

	return ret;
}

static int et5907_regulator_is_enabled_regmap(struct regulator_dev *rdev)
{
	int ret;
	u8 reg_data;
	ret = et5907_read_byte(et5907_chip_data, (u8)rdev->desc->enable_reg, &reg_data);
	if (ret < 0){
		dev_err(et5907_chip_data->dev,"%s:read reg=0x%02x error ret=%d\n",__func__,rdev->desc->enable_reg,ret);
		return ret;
	}
	dev_err(et5907_chip_data->dev,"%s: name= %s,enable_reg=0x%02x,mask=0x%02x,reg_data=0x%02x\n",__func__,rdev->desc->name,rdev->desc->enable_reg,rdev->desc->enable_mask,reg_data);

	return (reg_data & rdev->desc->enable_mask);
}

static int et5907_regulator_set_voltage_sel_regmap(struct regulator_dev *rdev,unsigned int selector)
{

	int ret;
	dev_err(et5907_chip_data->dev,"%s:rdev->desc->vsel_reg=0x%02x,mask=0x%02x,selector=0x%x\n",__func__,rdev->desc->vsel_reg,rdev->desc->vsel_mask,selector);

	ret = et5907_write_byte(et5907_chip_data,(u8)rdev->desc->vsel_reg,(u8)selector);
	if (ret < 0){
		dev_err(et5907_chip_data->dev,"%s:write error ret=%d\n",__func__,ret);
	}
	return ret;
}

static int et5907_regulator_get_voltage_sel_regmap(struct regulator_dev *rdev)
{
	int ret;
	u8 reg_data = 0;
	ret = et5907_read_byte(et5907_chip_data, (u8)rdev->desc->vsel_reg, &reg_data);
	if (ret < 0){
		dev_err(et5907_chip_data->dev,"%s:read reg=0x%02x error ret=%d\n",__func__,rdev->desc->vsel_reg,ret);
		return ret;
	}
	dev_err(et5907_chip_data->dev,"%s:rdev->desc->vsel_reg=0x%02x,mask=0x%02x,reg_data=0x%02x\n",__func__,rdev->desc->vsel_reg,rdev->desc->vsel_mask,reg_data);
	return reg_data;
}
int et5907_regulator_list_voltage_linear(struct regulator_dev *rdev,unsigned int selector)
{
	int ret = regulator_list_voltage_linear(rdev,selector);
	return ret;
}
#endif

static const struct regulator_ops et5907_ldo_ops = {
#if 0
	.enable = et5907_regulator_enable_regmap,
	.disable = et5907_regulator_disable_regmap,
	.is_enabled = et5907_regulator_is_enabled_regmap,
	.set_voltage_sel = et5907_regulator_set_voltage_sel_regmap,
	.get_voltage_sel = et5907_regulator_get_voltage_sel_regmap,
	.list_voltage = et5907_regulator_list_voltage_linear,
#else
	.enable = regulator_enable_regmap,
	.disable = regulator_disable_regmap,
	.is_enabled = regulator_is_enabled_regmap,
	.set_voltage_sel = regulator_set_voltage_sel_regmap,
	.get_voltage_sel = regulator_get_voltage_sel_regmap,
	.list_voltage = regulator_list_voltage_linear,
#endif
	//.set_current_limit = et5907_set_current_limit,
	//.get_current_limit = et5907_get_current_limit,
};

#define ET5907_LDO(chip, regl_name, min, step, max , limits_array ) \
{\
	.desc	=	{\
		.id = chip##_ID_##regl_name,\
		.name = __stringify(chip##_##regl_name),\
		.of_match = of_match_ptr(#regl_name),\
		.regulators_node = of_match_ptr("regulators"),\
		.type = REGULATOR_VOLTAGE,\
		.owner = THIS_MODULE,\
		.ops = &et5907_ldo_ops,\
		.min_uV = min, \
		.uV_step = step, \
		.n_voltages = (max - min) / step + 1, \
		.enable_reg = ET5907_REG_LDO_EN, \
		.enable_mask = 0x01 <<(chip##_ID_##regl_name), \
		.vsel_reg = ET5907_REG_##regl_name##_VOUT, \
		.vsel_mask = ET5907_LDO_VOUT_MASK, \
	},\
	.current_limits = limits_array,\
	.n_current_limits = ARRAY_SIZE(limits_array),\
	.limit_mask = ET5907_CURR_ILIM_MASK <<( (chip##_ID_##regl_name)), \
	.conf = ET5907_REG_CURR_LIMT,\
}



static struct et5907_regulator et5907_regulator_info[] = {
	ET5907_LDO(ET5907, LDO1, 600000, 6000, 1800000, et5907_ldo1_2_curr_limits),
	ET5907_LDO(ET5907, LDO2, 600000, 6000, 1800000, et5907_ldo1_2_curr_limits),
	ET5907_LDO(ET5907, LDO3, 1200000, 10000, 3750000, et5907_ldo3_4_curr_limits),
	ET5907_LDO(ET5907, LDO4, 1200000, 10000, 3750000, et5907_ldo3_4_curr_limits),
	ET5907_LDO(ET5907, LDO5, 1200000, 10000, 3750000, et5907_ldo5_6_curr_limits),
	ET5907_LDO(ET5907, LDO6, 1200000, 10000, 3750000, et5907_ldo5_6_curr_limits),
	ET5907_LDO(ET5907, LDO7, 1200000, 10000, 3750000, et5907_ldo7_curr_limits),
};


static int et5907_register_ldo(struct et5907_regulator *et5907_reg,
						const char *name)
{
	struct regulator_config reg_config = {};
	struct regulator_init_data *init_data;
	struct device *dev = et5907_reg->dev;
	struct device_node *reg_node = et5907_reg->of_node;
	int rc;


	init_data = of_get_regulator_init_data(dev, reg_node,
						&et5907_reg->desc);
	if (init_data == NULL) {
		pr_err("%s: failed to get regulator data\n", name);
		return -ENODATA;
	}
	if (!init_data->constraints.name) {
		pr_err("%s: regulator name missing\n", name);
		return -EINVAL;
	}

#if 0
	init_voltage = -EINVAL;
	of_property_read_u32(reg_node, "qcom,init-voltage", &init_voltage);

	/* configure the initial voltage for the regulator */
	if (init_voltage > 0) {

	}
#endif

	init_data->constraints.input_uV = init_data->constraints.max_uV;
	init_data->constraints.valid_ops_mask |= REGULATOR_CHANGE_STATUS | REGULATOR_CHANGE_VOLTAGE;
	reg_config.dev = dev;
	reg_config.init_data = init_data;
	reg_config.driver_data = et5907_reg;
	reg_config.of_node = reg_node;

	//et5907_reg->desc.name = init_data->constraints.name;

	et5907_reg->rdev = devm_regulator_register(dev, &et5907_reg->desc,
						&reg_config);

	if (IS_ERR(et5907_reg->rdev)) {
		rc = PTR_ERR(et5907_reg->rdev);
		pr_err("%s: failed to register regulator rc=%d\n",
				et5907_reg->desc.name, rc);
		return rc;
	}

	return 0;
}

/* PMIC probe and helper function */
static int et5907_parse_regulator(struct regmap *regmap, struct device *dev)
{
	int i, rc = 0;
	const char *name;
	struct device_node *child;
	struct et5907_regulator *et5907_reg;

    pr_err("%s:entry\n",__func__);
	/* parse each subnode and register regulator for regulator child */
	for_each_available_child_of_node(dev->of_node, child) {
		rc = of_property_read_string(child, "regulator-name", &name);
		if (rc)
			continue;

		/* get regulator data */
		for (i = 0; i < ET5907_MAX_REGULATORS; i++)
			if (!strcmp(et5907_regulator_info[i].desc.name, name))
				break;

		if (i == ET5907_MAX_REGULATORS) {
			pr_err("Invalid regulator name %s\n", name);
			continue;
		}
		et5907_reg = &et5907_regulator_info[i];
		et5907_reg->regmap = regmap;
		et5907_reg->of_node = child;
		et5907_reg->dev = dev;


		rc = et5907_register_ldo(et5907_reg, name);
		if (rc < 0) {
			pr_err("failed to register regulator %s rc=%d\n",
					name, rc);
			return rc;
		}
	}

	return 0;
}

static int et5907_regulator_probe(struct platform_device *pdev)
{
	int rc = 0;
	struct regmap *regmap;

    pr_err("%s:entry\n",__func__);
	regmap = dev_get_regmap(pdev->dev.parent, NULL);
	if (!regmap) {
		pr_err("parent regmap is missing\n");
		return -EINVAL;
	}

	rc = et5907_parse_regulator(regmap, &pdev->dev);
	if (rc < 0) {
		pr_err("failed to parse device tree rc=%d\n", rc);
		return rc;
	}

	return 0;
}

static const struct of_device_id et5907_regulator_match_table[] = {
	{
		.compatible	= "qcom,et5907-regulator",
	},
	{ },
};

static struct platform_driver et5907_regulator_driver = {
	.driver	= {
		.name		= "et5907-regulator",
		.owner		= THIS_MODULE,
		.of_match_table	= et5907_regulator_match_table,
	},
	.probe		= et5907_regulator_probe,
};

static int __init et5907_platform_init(void)
{
	int rc = 0;

	rc = platform_driver_register(&et5907_regulator_driver);
	if (rc) {
		pr_info("%s +%d, driver init failed\n", __func__, __LINE__);
		return rc;
	}

	return rc;
}

static void __exit et5907_platform_exit(void)
{
	platform_driver_unregister(&et5907_regulator_driver);
}

module_init(et5907_platform_init);
module_exit(et5907_platform_exit);

MODULE_AUTHOR("driver driver@diasemi.com>");
MODULE_DESCRIPTION("Regulator device driver for Powerventure ET5907");
MODULE_LICENSE("GPL");
