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

struct et5907 *et5907_chip_data;
EXPORT_SYMBOL(et5907_chip_data);

static int et5907_read_byte(struct et5907 *chip, u8 addr, u8 *data)
{
	int ret;
	unsigned int val;

	ret = regmap_read(chip->regmap, addr, &val);
	if (ret < 0) {
		dev_err(chip->dev, "failed to read 0x%.2x\n", addr);
		return ret;
	}

	*data = (u8)val;
	return 0;
}

static inline int et5907_write_byte(struct et5907 *chip, u8 addr, u8 data)
{
	return regmap_write(chip->regmap, addr, data);
}

#if 0
static ssize_t dump_reg_show(struct device *dev, struct device_attribute *attr, char *buf)
{
	int i = 0,ret,count;
	u8 reg_data;

	count = snprintf(buf, PAGE_SIZE, "dump all register data start\n");
	for (i = 0; i < ET5907_MAX_REGISTER ; i++) {
		ret = et5907_read_byte(et5907_chip_data, (ET5907_REG_CHIP_REV + i), &reg_data);
		if (ret) {
			dev_err(et5907_chip_data->dev, "read register=0x%02x fail\n",ET5907_REG_CHIP_REV + i);
			count += snprintf(buf + count, PAGE_SIZE, "reg = 0x%02X\n", ET5907_REG_CHIP_REV + i);
		} else {
			count += snprintf(buf + count, PAGE_SIZE, "reg = 0x%02x reg_data = 0x%02x\n", ET5907_REG_CHIP_REV + i,reg_data);
		}
	}
	count += snprintf(buf + count, PAGE_SIZE, "dump all register data end\n");
	return count;
}

static int shex_to_int(const char *hex_buf, int size)
{
	int i;
	int base = 1;
	int value = 0;
	char single;

	for (i = size - 1; i >= 0; i--) {
		single = hex_buf[i];

		if ((single >= '0') && (single <= '9')) {
			value += (single - '0') * base;
		} else if ((single >= 'a') && (single <= 'z')) {
			value += (single - 'a' + 10) * base;
		} else if ((single >= 'A') && (single <= 'Z')) {
			value += (single - 'A' + 10) * base;
		} else {
			return -EINVAL;
		}

		base *= 16;
	}
	return value;
}

/************************************************************************
 * * Name: dump_reg_store
 * * Brief:  read/write register
 * * Input: device, device attribute, char buf, char count
 * * Output: print register value
 * * Return: char count
 * example:echo 0324 > #/reg_dump
 * reg:0x03
 * data:0x24
 * echo 03 > #/reg_dump
 * read reg 0x03 data:xxxx
 * ***********************************************************************/
static ssize_t dump_reg_store(struct device *dev, struct device_attribute *attr, const char *buf, size_t count)
{
	ssize_t cmd_length = 0;

	cmd_length = count - 1;

	if (rw_buf.opbuf) {
		kfree(rw_buf.opbuf);
		rw_buf.opbuf = NULL;
	}

	dev_err(et5907_chip_data->dev,"cmd len: %d, buf: %s", (int)cmd_length, buf);

	if (2 == cmd_length) {
		rw_buf.type = RWREG_OP_READ;
		rw_buf.len = 1;

		rw_buf.reg = shex_to_int(buf, 2);
	} else if (4 == cmd_length) {
		rw_buf.type = RWREG_OP_WRITE;
		rw_buf.len = 1;
		rw_buf.reg = shex_to_int(buf, 2);
		rw_buf.val = shex_to_int(buf + 2, 2);

	} else {
		dev_err(et5907_chip_data->dev,"Invalid cmd buffer");
		return -EINVAL;
	}

	if (rw_buf.len < 0) {
		dev_err(et5907_chip_data->dev,"cmd buffer error!");

	} else {
		if (RWREG_OP_READ == rw_buf.type) {
			if (rw_buf.len == 1) {
				u8 reg, val;
				reg = rw_buf.reg & 0xFF;
				rw_buf.ret = et5907_read_byte(et5907_chip_data, reg, &val);
				rw_buf.val = val;
			} else {
				//u8 reg;
				//reg = rw_buf.reg & 0xFF;
				//rw_buf.ret = et5907_read_byte(et5907_chip_data, &reg, 1, rw_buf.opbuf, rw_buf.len);
				//rw_buf.ret = et5907_read_byte(et5907_chip_data, reg, &val);
			}

			if (rw_buf.ret < 0) {
				dev_err(et5907_chip_data->dev,"Could not read 0x%02x", rw_buf.reg);
			} else {
				dev_err(et5907_chip_data->dev,"read reg=0x%02x, reg_value=0x%02x %d bytes successful", rw_buf.reg, rw_buf.val, rw_buf.len);
				rw_buf.ret = 0;
			}

		} else {
			if (rw_buf.len == 1) {
				u8 reg, val;
				reg = rw_buf.reg & 0xFF;
				val = rw_buf.val & 0xFF;
				rw_buf.ret = et5907_write_byte(et5907_chip_data, reg, val);;
			} else {
				//rw_buf.ret = et5907_write_byte(client, rw_buf.opbuf, rw_buf.len);
				//rw_buf.ret = et5907_write_byte(et5907_chip_data, reg, val);;
			}
			if (rw_buf.ret < 0) {
				dev_err(et5907_chip_data->dev,"Could not write 0x%02x", rw_buf.reg);

			} else {
				dev_err(et5907_chip_data->dev,"Write reg=0x%02x,data=0x%02x %d bytes successful", rw_buf.reg, rw_buf.val, rw_buf.len);
				rw_buf.ret = 0;
			}
		}
	}

	return count;
}

/* dump et5907 reg data*/
static DEVICE_ATTR(dump_reg, S_IRUGO | S_IWUSR, dump_reg_show, dump_reg_store);

/* add your attr in here*/
static struct attribute *et5907_attributes[] = {
	       &dev_attr_dump_reg.attr,
	       NULL
};

static struct attribute_group et5907_attribute_group = {
	       .attrs = et5907_attributes
};
#endif
/**just debug et5907**/
#if 0
static int et5907_config_output_voltage(struct et5907 *et5907_chip_data)
{
	int i;
	int ret;
	for(i = 0; i < ET5907_MAX_REGULATORS; i++) {
		ret = et5907_write_byte(et5907_chip_data, et5907_ldo_table[i].reg, et5907_ldo_table[i].reg_value);
		if (ret) {
			dev_err(et5907_chip_data->dev,"Failed to write ldo[i]=%s reg=0x%02x, value=0x%02x\n",
					i,et5907_ldo_table[i].reg, et5907_ldo_table[i].reg_value);
			return ret;
		}

		dev_dbg(et5907_chip_data->dev,"write ldo[%d] reg=0x%02x, value=0x%02x\n",
				i,et5907_ldo_table[i].reg, et5907_ldo_table[i].reg_value);
	}
	ret = et5907_write_byte(et5907_chip_data, ET5907_REG_LDO_EN, 0XFF);
	if (ret) {
		dev_err(et5907_chip_data->dev, "Failed to write enable ldo%d\n",i);
		return ret;
	}

	return 0;
};

#endif

/*
 * I2C driver interface functions
 */
static int et5907_i2c_probe(struct i2c_client *i2c,
		const struct i2c_device_id *id)
{

	struct et5907 *chip;
	int error;
	u8 otpid;
	struct device_node *np = i2c->dev.of_node;
#if 0

	struct regulator_init_data *init_data = dev_get_platdata(&i2c->dev);
	struct regulator_config config = { };
	int  i;
	config.dev = chip->dev;
	config.regmap = chip->regmap;

#endif


	pr_err("%s:entry\n",__func__);
	
	chip = devm_kzalloc(&i2c->dev, sizeof(struct et5907), GFP_KERNEL);
	if (!chip)
		return -ENOMEM;

	chip->enable_gpio = of_get_named_gpio(np, "et5907-enable-gpios", 0);
	if (!gpio_is_valid(chip->enable_gpio))
		return -ENOMEM;

	chip->dev = &i2c->dev;
	error = gpio_request(chip->enable_gpio, "et5907-EN");
	if (error) {
		dev_err(chip->dev, "%s:gpio request err: %d\n", __func__,error);
		return error;
	}
	gpio_direction_output(chip->enable_gpio, 0x0);
	/* Always set enable GPIO high. */
	gpio_set_value(chip->enable_gpio,1);

	chip->regmap = devm_regmap_init_i2c(i2c, &et5907_regmap_config);
	if (IS_ERR(chip->regmap)) {
		error = PTR_ERR(chip->regmap);
		dev_err(chip->dev, "Failed to allocate register map: %d\n",
			error);
		return error;
	}

error = et5907_read_byte(chip, ET5907_REG_LDO1_VOUT, &otpid);
pr_err("%s:entry otpid:%0x\n",__func__, otpid);

	error = et5907_read_byte(chip, ET5907_REG_CHIP_ID, &otpid);
	if (error) {
		dev_err(chip->dev, "Failed to read OTP ID\n");
		goto exit;
	}
	
	pr_err("%s:entry otpid:%0x\n",__func__, otpid);
	if (ET5907_REG_CHIP_ID_DEFAULT != otpid)
		goto exit;

	et5907_chip_data = chip;
	i2c_set_clientdata(i2c, chip);
#if 0
	error = sysfs_create_group(&i2c->dev.kobj, &et5907_attribute_group);
	if (error) {
		dev_err(chip->dev,"sysfs_create_group() failed!!\n");
		goto sysfs_exit;
	} else {
		dev_err(chip->dev,"sysfs_create_group() succeeded!!\n");
	}
#endif
	of_platform_populate(chip->dev->of_node, NULL, NULL, chip->dev);
#if 0
	error = et5907_config_output_voltage(chip);
	if (error) {
		dev_err(chip->dev,"config et5907 ldo output error\n");
		goto output_voltage_error;
	}
#endif

#if 0

	for (i = 0; i < ET5907_MAX_REGULATORS; i++) {
		if (init_data)
			config.init_data = &init_data[i];

		config.driver_data = (void *)&et5907_regulator_info[i];
		chip->rdev[i] = devm_regulator_register(chip->dev,
			&et5907_regulator_info[i].desc, &config);
		if (IS_ERR(chip->rdev[i])) {
			dev_err(chip->dev,
				"Failed to register ET5907 regulator\n");
			return PTR_ERR(chip->rdev[i]);
		}
	}
#endif
	return 0;
//output_voltage_error:
#if 0
sysfs_exit:
	sysfs_remove_group(&i2c->dev.kobj, &et5907_attribute_group);
#endif
exit:
	if (gpio_is_valid(chip->enable_gpio))
		gpio_free(chip->enable_gpio);
	devm_kfree(&i2c->dev, chip);
	return error;
}

#ifdef CONFIG_PM_SLEEP
static int et5907_suspend(struct device *dev)
{
	int rc = 0;
	struct et5907 *et5907_chip_data = dev_get_drvdata(dev);
	dev_err(et5907_chip_data->dev, "%s enter\n",__func__);
#if 0
	rc = et5907_write_byte(et5907_chip_data, ET5907_REG_LDO_EN, 0x40);
	if (rc) {
		dev_err(et5907_chip_data->dev, "Failed to write enable ldo\n");
	}
#endif
	return rc;
}

static int et5907_resume(struct device *dev)
{
	int rc = 0;
	struct et5907 *et5907_chip_data = dev_get_drvdata(dev);
	dev_err(et5907_chip_data->dev, "%s enter\n",__func__);
#if 0
	rc = et5907_write_byte(et5907_chip_data, ET5907_REG_LDO_EN, 0xFF);
	if (rc) {
		dev_err(et5907_chip_data->dev, "Failed to write enable ldo\n");
	}
#endif
	return rc;
}
#else
static int et5907_suspend(struct device *dev)
{
	return 0;
}
static int et5907_resume(struct device *dev)
{
	return 0;
}
#endif

static void et5907_i2c_shutdown(struct i2c_client *i2c)
{
	int rc = 0;
	struct et5907 *data = i2c_get_clientdata(i2c);
	rc = et5907_write_byte(data, ET5907_REG_LDO_EN, 0x00);
	if (rc) {
		dev_err(data->dev, "Failed to write disable ldo\n");
	}
}

static int et5907_i2c_remove(struct i2c_client *i2c)
{
	int rc = 0;
	struct et5907 *data = i2c_get_clientdata(i2c);
	rc = et5907_write_byte(data, ET5907_REG_LDO_EN, 0x00);
	if (rc) {
		dev_err(data->dev, "Failed to write disable ldo\n");
	}

	return 0;
}
static const struct dev_pm_ops et5907_pm_ops = {
	.suspend	= et5907_suspend,
	.resume		= et5907_resume,
};

static const struct i2c_device_id et5907_i2c_id[] = {
	{"et5907", 0},
	{},
};
MODULE_DEVICE_TABLE(i2c, et5907_i2c_id);

#ifdef CONFIG_OF
static const struct of_device_id et5907_dt_ids[] = {
	{ .compatible = "pmic,et5907", .data = &et5907_i2c_id[0] },
	{},
};
MODULE_DEVICE_TABLE(of, et5907_dt_ids);
#endif

static struct i2c_driver et5907_i2c_driver = {
	.driver = {
		.name = "et5907",
		.owner		= THIS_MODULE,
		.pm		= &et5907_pm_ops,
		.of_match_table = of_match_ptr(et5907_dt_ids),
	},
	.probe = et5907_i2c_probe,
	.remove = et5907_i2c_remove,
	.shutdown = et5907_i2c_shutdown,
	.id_table = et5907_i2c_id,
};

static int __init et5907_i2c_init(void)
{
	int ret = 0;

	ret = i2c_add_driver(&et5907_i2c_driver);
	if (ret) {
		pr_err("fail to add et5907 device into i2c\n");
		return ret;
	}

	return ret;
}

module_init(et5907_i2c_init);

static void __exit et5907_i2c_exit(void)
{
		i2c_del_driver(&et5907_i2c_driver);
}

module_exit(et5907_i2c_exit);

MODULE_AUTHOR("driver driver@diasemi.com>");
MODULE_DESCRIPTION("Regulator device driver for Powerventure ET5907");
MODULE_LICENSE("GPL");
