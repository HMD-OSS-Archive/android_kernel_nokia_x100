/*
 * file abov_sar.c
 * brief abov Driver for two channel SAP using
 *
 * Driver for the ABOV
 * Copyright (c) 2015-2016 ABOV Corp
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#define DRIVER_NAME "abov_sar"
#define INPUT_REPORT_TYPE_KEY

#include <linux/module.h>
#include <linux/slab.h>
#include <linux/i2c.h>
#include <linux/delay.h>
#include <linux/input.h>
#include <linux/of.h>
#include <linux/of_gpio.h>
#include <linux/gpio.h>
#include <linux/device.h>
#include <linux/interrupt.h>
#include <linux/regulator/consumer.h>
#include <linux/power_supply.h>
#include <asm/uaccess.h>
#include <asm/atomic.h>
#include <linux/async.h>
#include <linux/firmware.h>
#include "abov_sar.h" 


#define SLEEP(x)	mdelay(x)

#define C_I2C_FIFO_SIZE 8

#define I2C_MASK_FLAG	(0x00ff)

#define LOG_TAG "<ABOV_LOG>"

#define LOG_INFO(fmt, args...)  pr_info(LOG_TAG "[INFO]" "<%s><%d>"fmt, __func__, __LINE__, ##args)
#define LOG_DBG(fmt, args...)	pr_debug(LOG_TAG "[DBG]" "<%s><%d>"fmt, __func__, __LINE__, ##args)
#define LOG_ERR(fmt, args...)   pr_err(LOG_TAG "[ERR]" "<%s><%d>"fmt, __func__, __LINE__, ##args)

static int mEnabled;
pabovXX_t abov_sar_ptr;

static u8 checksum_h;
static u8 checksum_h_bin;
static u8 checksum_l;
static u8 checksum_l_bin;




/**
 * struct abov
 * Specialized struct containing input event data, platform data, and
 * last cap state read if needed.
 */
typedef struct abov {
	pbuttonInformation_t pbuttonInformation;
	pabov_platform_data_t hw; /* specific platform data settings */
} abov_t, *pabov_t;

static void ForcetoTouched(pabovXX_t this)
{
	pabov_t pDevice = NULL;
	struct input_dev *input_ch0 = NULL;
	struct input_dev *input_ch1 = NULL;
	struct _buttonInfo *pCurrentButton  = NULL;

	pDevice = this->pDevice;
	if (this && pDevice) {
		LOG_DBG("ForcetoTouched()\n");

		pCurrentButton = pDevice->pbuttonInformation->buttons;
		input_ch0 = pDevice->pbuttonInformation->input_ch0;
		input_ch1 = pDevice->pbuttonInformation->input_ch1;
		pCurrentButton->state = S_NEARLY;
		if (mEnabled) {
			input_report_abs(input_ch0, ABS_DISTANCE, 1);
			input_sync(input_ch0);
			input_report_abs(input_ch1, ABS_DISTANCE, 1);
			input_sync(input_ch1);
		}
		LOG_DBG("Leaving ForcetoTouched()\n");
	}
}

/**
 * fn static int write_register(pabovXX_t this, u8 address, u8 value)
 * brief Sends a write register to the device
 * param this Pointer to main parent struct
 * param address 8-bit register address
 * param value   8-bit register value to write to address
 * return Value from i2c_master_send
 */
static int write_register(pabovXX_t this, u8 address, u8 value)
{
	struct i2c_client *i2c = 0;
	char buffer[2];
	int returnValue = 0;

	buffer[0] = address;
	buffer[1] = value;
	returnValue = -ENOMEM;
	if (this && this->bus) {
		i2c = this->bus;

		returnValue = i2c_master_send(i2c, buffer, 2);
		LOG_DBG("write_register Addr: 0x%x Val: 0x%x Return: %d\n",
				address, value, returnValue);
	}
	if (returnValue < 0) {
		ForcetoTouched(this);
		LOG_ERR("Write_register-ForcetoTouched()\n");
	}
	return returnValue;
}

/**
 * fn static int read_register(pabovXX_t this, u8 address, u8 *value)
 * brief Reads a register's value from the device
 * param this Pointer to main parent struct
 * param address 8-Bit address to read from
 * param value Pointer to 8-bit value to save register value to
 * return Value from i2c_smbus_read_byte_data if < 0. else 0
 */
static int read_register(pabovXX_t this, u8 address, u8 *value)
{
	struct i2c_client *i2c = 0;
	s32 returnValue = 0;

	if (this && value && this->bus) {
		i2c = this->bus;
		returnValue = i2c_smbus_read_byte_data(i2c, address);
		LOG_DBG("read_register Addr: 0x%x Return: 0x%x\n",
				address, returnValue);
	}

	if (returnValue >= 0) {
		*value = returnValue;
		return 0;
	} else {
			ForcetoTouched(this);
			LOG_ERR("read_register-ForcetoTouched()\n");
			return returnValue;
	}
	return returnValue;
}

/**
 * brief sysfs show function for manual calibration which currently just
 * returns register value.
 */
static ssize_t calibrate_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	u8 reg_value = 0;
	pabovXX_t this = dev_get_drvdata(dev);
	
	LOG_DBG("Reading IRQSTAT_REG\n");
	read_register(this, ABOV_IRQSTAT_REG, &reg_value);

	return scnprintf(buf, PAGE_SIZE, "%d\n", reg_value);
}

/* brief sysfs store function for manual calibration */
static ssize_t calibrate_store(struct device *dev,
		struct device_attribute *attr,
		const char *buf, size_t count)
{
	pabovXX_t this = dev_get_drvdata(dev);
	unsigned long val;

	if (kstrtoul(buf, 0, &val))
		return -EINVAL;
	if (val) {
		LOG_DBG("Performing manual calibration()\n");
		write_register(this, ABOV_RECALI_REG, 0x01);
	}
	return count;
}

static DEVICE_ATTR(calibrate, 0644, calibrate_show,
		calibrate_store);
static struct attribute *abov_attributes[] = {
	&dev_attr_calibrate.attr,
	NULL,
};
static struct attribute_group abov_attr_group = {
	.attrs = abov_attributes,
};

/**
 * fn static int initialize(pabovXX_t this)
 * brief Performs all initialization needed to configure the device
 * param this Pointer to main parent struct
 * return Last used command's return value (negative if error)
 */
static int initialize(pabovXX_t this)
{
	if (this) {
		LOG_DBG("Inside initialize().\n");
		/* prepare reset by disabling any irq handling */
		if(this->irq_disabled == 0) {
		   disable_irq(this->irq);
		   this->irq_disabled = 1;
		}
		write_register(this, ABOV_CTRL_MODE_REG, ABOV_CTRL_MODE_ACTIVE);
		write_register(this, ABOV_RECALI_REG, 0x01);
		msleep(300); /* make sure everything is running */
		/* re-enable interrupt handling */
		if(this->irq_disabled == 1) {
		   enable_irq(this->irq);
		   this->irq_disabled = 0;
		}
		/* make sure no interrupts are pending since enabling irq will only
		 * work on next falling edge */
		LOG_DBG("Exiting initialize().\n");
		return 0;
	}
	return -ENOMEM;
}

/**
 * brief Handle what to do when a touch occurs
 * param this Pointer to main parent struct
 */
static void touchProcess(pabovXX_t this)
{
	int counter = 0;
	u8 capsense_state = 0;
	int numberOfButtons = 0;
	pabov_t pDevice = NULL;
	struct _buttonInfo *buttons = NULL;
	struct input_dev *input_ch0 = NULL;
	struct input_dev *input_ch1 = NULL;
	struct _buttonInfo *pCurrentButton  = NULL;
	struct abov_platform_data *board;

	pDevice = this->pDevice;
	board = this->board;
	if (this && pDevice) {
		LOG_DBG("Inside touchProcess()\n");
		read_register(this, ABOV_IRQSTAT_REG, &capsense_state);

		buttons = pDevice->pbuttonInformation->buttons;
		input_ch0 = pDevice->pbuttonInformation->input_ch0;
		input_ch1 = pDevice->pbuttonInformation->input_ch1;
		numberOfButtons = pDevice->pbuttonInformation->buttonSize;
		if (unlikely((buttons == NULL) || (input_ch0 == NULL) || (input_ch1 == NULL))) {
			LOG_ERR("ERROR!! buttons or input NULL!!!\n");
			return;
		}
		for (counter = 0; counter < numberOfButtons; counter++) {
			pCurrentButton = &buttons[counter];
			if (pCurrentButton == NULL) {
				LOG_ERR("ERR!current button index: %d NULL!\n",
						counter);
				return; /* ERRORR!!!! */
			}
			switch (pCurrentButton->state) {
			case S_FAR:
				if ((capsense_state & pCurrentButton->mask) == pCurrentButton->mask) {
					LOG_DBG("CH%d State=Nearly.\n", counter);
					if (board->cap_channel_ch0 == counter) {
						#ifdef INPUT_REPORT_TYPE_KEY
						input_report_key(input_ch0, KEY_VALUE_CH0_DETECT, 1);
						input_report_key(input_ch0, KEY_VALUE_CH0_DETECT, 0);
						#else
						input_report_abs(input_ch0, ABS_DISTANCE, 1);
						#endif
						input_sync(input_ch0);
					} else if (board->cap_channel_ch1 == counter) {
						#ifdef INPUT_REPORT_TYPE_KEY
						input_report_key(input_ch1, KEY_VALUE_CH1_DETECT, 1);
						input_report_key(input_ch1, KEY_VALUE_CH1_DETECT, 0);
						#else
						input_report_abs(input_ch1, ABS_DISTANCE, 1);
						#endif
						input_sync(input_ch1);
					}
					pCurrentButton->state = S_NEARLY;
				} else {
					LOG_DBG("CH%d still in Far State.\n", counter);
				}
				break;
			case S_NEARLY:
				if ((capsense_state & pCurrentButton->mask) == pCurrentButton->mask) {
					LOG_DBG("CH%d still in Nearly State.\n", counter);
				} else{
					LOG_DBG("CH%d State= Far.\n", counter);
					if (board->cap_channel_ch0 == counter) {
						#ifdef INPUT_REPORT_TYPE_KEY
						input_report_key(input_ch0, KEY_VALUE_CH0_RELEASE, 1);
						input_report_key(input_ch0, KEY_VALUE_CH0_RELEASE, 0);
						#else
						input_report_abs(input_ch0, ABS_DISTANCE, 0);
						#endif
						input_sync(input_ch0);
					} else if (board->cap_channel_ch1 == counter) {
						#ifdef INPUT_REPORT_TYPE_KEY
						input_report_key(input_ch1, KEY_VALUE_CH1_RELEASE, 1);
						input_report_key(input_ch1, KEY_VALUE_CH1_RELEASE, 0);
						#else					
						input_report_abs(input_ch1, ABS_DISTANCE, 0);
						#endif
						input_sync(input_ch1);
					}
					pCurrentButton->state = S_FAR;
				}
				break;
			default: 
				break;
			};
		}
		LOG_DBG("Leaving touchProcess()\n");
	}
}

static int abov_get_nirq_state(unsigned irq_gpio)
{
	if (irq_gpio) {
		return !gpio_get_value(irq_gpio);
	} else {
		LOG_ERR("abov irq_gpio is not set.");
		return -EINVAL;
	}
}

static struct _totalButtonInformation abovButtonInformation = {
	.buttons = pabovButtons,
	.buttonSize = ARRAY_SIZE(pabovButtons),
};

static void abov_platform_data_of_init(struct i2c_client *client,
		pabov_platform_data_t pplatData)
{
	struct device_node *np = client->dev.of_node;
	u32 cap_channel_ch0,cap_channel_ch1;
	int ret;

	client->irq = of_get_gpio(np, 0);
	pplatData->irq_gpio = client->irq;
	LOG_INFO("read dts: client->irq = %d\n", client->irq);

	ret = of_property_read_u32(np, "cap,use_channel_ch0", &cap_channel_ch0);
	ret = of_property_read_string(np, "ch0_name", &pplatData->cap_ch0_name);
	ret = of_property_read_u32(np, "cap,use_channel_ch1", &cap_channel_ch1);
	ret = of_property_read_string(np, "ch1_name", &pplatData->cap_ch1_name);
	pplatData->cap_channel_ch0 = (int)cap_channel_ch0;
	pplatData->cap_channel_ch1 = (int)cap_channel_ch1;

	pplatData->get_is_nirq_low = abov_get_nirq_state;

	pplatData->pbuttonInformation = &abovButtonInformation;

	ret = of_property_read_string(np, "label", &pplatData->fw_name);
	if (ret < 0) {
		LOG_ERR("firmware name read error!\n");
		return;
	}
    LOG_INFO("read dts: firmware name is : %s\n", pplatData->fw_name);
}

static ssize_t sar_diff_ch0_show(struct class *class,
		struct class_attribute *attr,
		char *buf)
{
	pabovXX_t this = abov_sar_ptr;
	u8 reg_value_msb;
	u8 reg_value_lsb;
	u16 ch0_diff;

	LOG_INFO("[CH0] Reading diff value\n");
	read_register(this, ABOV_CH0_DIFF_MSB_REG, &reg_value_msb);
	read_register(this, ABOV_CH0_DIFF_LSB_REG, &reg_value_lsb);	
	ch0_diff= (reg_value_msb << 8) | reg_value_lsb; 
	
	return  sprintf(buf, "CH0_diff=%d\n", ch0_diff);
}
static CLASS_ATTR_RO(sar_diff_ch0);

static ssize_t sar_diff_ch1_show(struct class *class,
		struct class_attribute *attr,
		char *buf)
{
	pabovXX_t this = abov_sar_ptr;
	u8 reg_value_msb;
	u8 reg_value_lsb;
	u16 ch1_diff;

	LOG_INFO("[CH1] Reading diff value\n");
	read_register(this, ABOV_CH1_DIFF_MSB_REG, &reg_value_msb);
	read_register(this, ABOV_CH1_DIFF_LSB_REG, &reg_value_lsb);	
	ch1_diff= (reg_value_msb << 8) | reg_value_lsb; 
	
	return  sprintf(buf, "CH1_diff=%d\n", ch1_diff);
}
static CLASS_ATTR_RO(sar_diff_ch1);

static ssize_t sar_cap_ch0_show(struct class *class,
		struct class_attribute *attr,
		char *buf)
{
	pabovXX_t this = abov_sar_ptr;
	u8 reg_value_msb;
	u8 reg_value_lsb;
	u16 ch0_cap,ref0_cap;
	char *p = buf;

	LOG_INFO("[CH0] Reading cap value\n");
	read_register(this, ABOV_CH0_CAP_MSB_REG, &reg_value_msb);
	read_register(this, ABOV_CH0_CAP_LSB_REG, &reg_value_lsb);	
	ch0_cap = (reg_value_msb << 8) | reg_value_lsb; 
	p += snprintf(p, PAGE_SIZE, "CH0_Cap=%d\n", ch0_cap);
	
	read_register(this, ABOV_REF0_CAP_MSB_REG, &reg_value_msb);
	read_register(this, ABOV_REF0_CAP_LSB_REG, &reg_value_lsb);	
	ref0_cap = (reg_value_msb << 8) | reg_value_lsb; 
	p += snprintf(p, PAGE_SIZE, "REF0_Cap=%d\n", ref0_cap);
	
	return (p-buf);
}
static CLASS_ATTR_RO(sar_cap_ch0);

static ssize_t sar_cap_ch1_show(struct class *class,
		struct class_attribute *attr,
		char *buf)
{
	pabovXX_t this = abov_sar_ptr;
	u8 reg_value_msb;
	u8 reg_value_lsb;
	u16 ch1_cap,ref1_cap;
	char *p = buf;

	LOG_INFO("[CH1] Reading cap value\n");
	read_register(this, ABOV_CH1_CAP_MSB_REG, &reg_value_msb);
	read_register(this, ABOV_CH1_CAP_LSB_REG, &reg_value_lsb);	
	ch1_cap = (reg_value_msb << 8) | reg_value_lsb; 
	p += snprintf(p, PAGE_SIZE, "CH1_Cap=%d\n", ch1_cap);
	
	read_register(this, ABOV_REF1_CAP_MSB_REG, &reg_value_msb);
	read_register(this, ABOV_REF1_CAP_LSB_REG, &reg_value_lsb);	
	ref1_cap = (reg_value_msb << 8) | reg_value_lsb; 
	p += snprintf(p, PAGE_SIZE, "REF1_Cap=%d\n", ref1_cap);
	
	return (p-buf);
}
static CLASS_ATTR_RO(sar_cap_ch1);

static ssize_t sar_state_show(struct class *class,
		struct class_attribute *attr,
		char *buf)
{
	pabovXX_t this = abov_sar_ptr;
	u8 reg_value;
   
	LOG_DBG("Reading sar state\n");
	read_register(this, ABOV_IRQSTAT_REG, &reg_value);
	
	return snprintf(buf, 8, "%d\n", reg_value);
}
static CLASS_ATTR_RO(sar_state);

static ssize_t int_state_show(struct class *class,
		struct class_attribute *attr,
		char *buf)
{
	pabovXX_t this = abov_sar_ptr;
	int int_state;
	LOG_DBG("Reading INT line state\n");
	
	int_state = this->int_state;
	this->int_state = 0;
	
	return snprintf(buf, 8, "%d\n", int_state);
}
static CLASS_ATTR_RO(int_state);

static ssize_t enable_show(struct class *class,
		struct class_attribute *attr,
		char *buf)
{
	return snprintf(buf, 8, "%d\n", mEnabled);
}

static ssize_t enable_store(struct class *class,
		struct class_attribute *attr,
		const char *buf, size_t count)
{
	pabovXX_t this = abov_sar_ptr;
	pabov_t pDevice = NULL;
	struct input_dev *input_ch0 = NULL;
	struct input_dev *input_ch1 = NULL;

	pDevice = this->pDevice;
	input_ch0 = pDevice->pbuttonInformation->input_ch0;
	input_ch1 = pDevice->pbuttonInformation->input_ch1;

	if (!count || (this == NULL))
		return -EINVAL;

	if (!strncmp(buf, "1", 1) && (mEnabled == 0)) {
		LOG_INFO("enable cap sensor\n");
		initialize(this);
		
		input_report_abs(input_ch0, ABS_DISTANCE, 0);
		input_sync(input_ch0);
		input_report_abs(input_ch1, ABS_DISTANCE, 0);
		input_sync(input_ch1); 
		mEnabled = 1;
	} else if (!strncmp(buf, "0", 1) && (mEnabled == 1)) {
		LOG_INFO("disable cap sensor\n");

		write_register(this, ABOV_CTRL_MODE_REG, ABOV_CTRL_MODE_STOP);

		input_report_abs(input_ch0, ABS_DISTANCE, -1);
		input_sync(input_ch0);
		input_report_abs(input_ch1, ABS_DISTANCE, -1);
		input_sync(input_ch1);
		mEnabled = 0;
	} else {
		LOG_ERR("unknown enable symbol\n");
	}

	return count;
}

static CLASS_ATTR_RW(enable);

static ssize_t reg_show(struct class *class,
		struct class_attribute *attr,
		char *buf)
{
	u8 reg_value = 0, i;
	pabovXX_t this = abov_sar_ptr;
	char *p = buf;

	if (this->read_flag) {
		this->read_flag = 0;
		read_register(this, this->read_reg, &reg_value);
		p += snprintf(p, PAGE_SIZE, "(0x%02x)=0x%02x\n", this->read_reg, reg_value);
		return (p-buf);
	}

	for (i = 0; i < 0x50; i++) {
		read_register(this, i, &reg_value);
		p += snprintf(p, PAGE_SIZE, "(0x%02x)=0x%02x\n", i, reg_value);
	}

	for (i = 0x80; i < 0x90; i++) {
		read_register(this, i, &reg_value);
		p += snprintf(p, PAGE_SIZE, "(0x%02x)=0x%02x\n", i, reg_value);
	}

	return (p-buf);
}

static ssize_t reg_store(struct class *class,
		struct class_attribute *attr,
		const char *buf, size_t count)
{
	pabovXX_t this = abov_sar_ptr;
	unsigned int val, reg, opt;
    if (sscanf(buf, "%x,%x,%x", &reg, &val, &opt) == 3) {
		LOG_DBG("%s, read reg = 0x%02x\n", __func__, *(u8 *)&reg);
		this->read_reg = *((u8 *)&reg);
		this->read_flag = 1;
	} else if (sscanf(buf, "%x,%x", &reg, &val) == 2) {
		LOG_DBG("%s,reg = 0x%02x, val = 0x%02x\n",
				__func__, *(u8 *)&reg, *(u8 *)&val);
		write_register(this, *((u8 *)&reg), *((u8 *)&val));
	}

	return count;
}


static CLASS_ATTR_RW(reg);

static struct class capsense_class = {
	.name			= "capsense",
	.owner			= THIS_MODULE,
};

static int _i2c_adapter_block_write(struct i2c_client *client, u8 *data, u8 len)
{
	u8 buffer[C_I2C_FIFO_SIZE];
	u8 left = len;
	u8 offset = 0;
	u8 retry = 0;

	struct i2c_msg msg = {
		.addr = client->addr & I2C_MASK_FLAG,
		.flags = 0,
		.buf = buffer,
	};

	if (data == NULL || len < 1) {
		LOG_ERR("Invalid : data is null or len=%d\n", len);
		return -EINVAL;
	}

	while (left > 0) {
		retry = 0;
		if (left >= C_I2C_FIFO_SIZE) {
			msg.buf = &data[offset];
			msg.len = C_I2C_FIFO_SIZE;
			left -= C_I2C_FIFO_SIZE;
			offset += C_I2C_FIFO_SIZE;
		} else {
			msg.buf = &data[offset];
			msg.len = left;
			left = 0;
		}

		while (i2c_transfer(client->adapter, &msg, 1) != 1) {
			retry++;
			if (retry > 10) {
				LOG_ERR("OUT : fail - addr:%#x len:%d \n", client->addr, msg.len);
				return -EIO;
			}
		}
	}
	return 0;
}

static int abov_tk_check_busy(struct i2c_client *client)
{
	int ret, count = 0;
	unsigned char val = 0x00;

	do {
		ret = i2c_master_recv(client, &val, sizeof(val));
		if (val & 0x01) {
			count++;
			if (count > 1000) {
				LOG_INFO("%s: val = 0x%x\r\n", __func__, val);
				return ret;
			}
		} else {
			break;
		}
	} while (1);

	return ret;
}

static int abov_tk_fw_write(struct i2c_client *client, unsigned char *addrH,
						unsigned char *addrL, unsigned char *val)
{
	int length = 36, ret = 0;
	unsigned char buf[36] = {0, };

	buf[0] = 0xAC;
	buf[1] = 0x7A;
	memcpy(&buf[2], addrH, 1);
	memcpy(&buf[3], addrL, 1);
	memcpy(&buf[4], val, 32);
	ret = _i2c_adapter_block_write(client, buf, length);
	if (ret < 0) {
		LOG_ERR("Firmware write fail ...\n");
		return ret;
	}

	SLEEP(3);
	abov_tk_check_busy(client);

	return 0;
}

static int abov_tk_reset_for_bootmode(struct i2c_client *client)
{
	int ret, retry_count = 10;
	unsigned char buf[2] = {0, };

retry:
	buf[0] = 0xF0;
	buf[1] = 0xAA;
	ret = i2c_master_send(client, buf, 2);
	if (ret < 0) {
		LOG_DBG("write fail(retry:%d)\n", retry_count);
		if (retry_count-- > 0) {
			goto retry;
		}
		return -EIO;
	} else {
		LOG_INFO("success reset & boot mode\n");
		return 0;
	}
}

static int abov_tk_fw_mode_enter(struct i2c_client *client)
{
	int ret = 0;
	unsigned char buf[2] = {0, };

	buf[0] = 0xAC;
	buf[1] = 0x5B;
	ret = i2c_master_send(client, buf, 2);
	if (ret != 2) {
		LOG_ERR("SEND : fail - addr:0x%02x data:0x%02x 0x%02x... ret:%d\n", client->addr, buf[0], buf[1], ret);
		return -EIO;
	}
	LOG_INFO("SEND : succ - addr:0x%02x data:0x%02x 0x%02x... ret:%d\n", client->addr, buf[0], buf[1], ret);
	SLEEP(5);

	ret = i2c_master_recv(client, buf, 1);
	if ((buf[0] != 0x39) && (buf[0] != 0x3A)) {
		LOG_ERR("Enter fw mode fail,device id:0x%02x\n", buf[0]);
		return -EIO;
	}

	LOG_INFO("Enter fw mode success ... device id:0x%02x\n", buf[0]);

	return 0;
}

static int abov_tk_fw_mode_exit(struct i2c_client *client)
{
	int ret = 0;
	unsigned char buf[2] = {0, };

	buf[0] = 0xAC;
	buf[1] = 0xE1;
	ret = i2c_master_send(client, buf, 2);
	if (ret != 2) {
		LOG_ERR("SEND : fail - addr:0x%02x data:0x%02x 0x%02x ... ret:%d\n", client->addr, buf[0], buf[1], ret);
		return -EIO;
	}
	LOG_INFO("SEND : succ - addr:0x%02x data:0x%02x 0x%02x ... ret:%d\n", client->addr, buf[0], buf[1], ret);

	return 0;
}

static int abov_tk_flash_erase(struct i2c_client *client)
{
	int ret = 0;
	unsigned char buf[2] = {0, };

	buf[0] = 0xAC;
	buf[1] = 0x2E;

	ret = i2c_master_send(client, buf, 2);
	if (ret != 2) {
		LOG_ERR("SEND : fail - addr:0x%02x data:0x%02x 0x%02x ... ret:%d\n", client->addr, buf[0], buf[1], ret);
		return -EIO;
	}

	LOG_INFO("SEND : succ - addr:0x%02x data:0x%02x 0x%02x ... ret:%d\n", client->addr, buf[0], buf[1], ret);

	return 0;
}

static int abov_tk_i2c_read_checksum(struct i2c_client *client)
{
	unsigned char checksum[6] = {0, };
	unsigned char buf[6] = {0, };
	int ret;

	checksum_h = 0;
	checksum_l = 0;

	buf[0] = 0xAC;
	buf[1] = 0x9E;
	buf[2] = 0x00;
	buf[3] = 0x00;
	buf[4] = checksum_h_bin;
	buf[5] = checksum_l_bin;
	ret = i2c_master_send(client, buf, 6);

	if (ret != 6) {
		LOG_ERR("SEND : fail - addr:0x%02x len:%d ... ret:%d\n", client->addr, 6, ret);
		return -EIO;
	}
	SLEEP(5);

	buf[0] = 0x00;
	ret = i2c_master_send(client, buf, 1);
	if (ret != 1) {
		LOG_ERR("SEND : fail - addr:0x%02x data:0x%02x ... ret:%d\n", client->addr, buf[0], ret);
		return -EIO;
	}
	SLEEP(5);

	ret = i2c_master_recv(client, checksum, 6);
	if (ret < 0) {
		LOG_ERR("Read checksum fail ... \n");
		return -EIO;
	}

	checksum_h = checksum[4];
	checksum_l = checksum[5];

	return 0;
}

static int _abov_fw_update(struct i2c_client *client, const u8 *image, u32 size)
{
	int ret, ii = 0;
	int count;
	unsigned short address;
	unsigned char addrH, addrL;
	unsigned char data[32] = {0, };

	LOG_INFO("%s: call in\r\n", __func__);

	if (abov_tk_reset_for_bootmode(client) < 0) {
		LOG_ERR("don't reset(enter boot mode)!");
		return -EIO;
	}

	SLEEP(45);

	for (ii = 0; ii < 10; ii++) {
		if (abov_tk_fw_mode_enter(client) < 0) {
			LOG_ERR("don't enter the download mode! %d", ii);
			SLEEP(40);
			continue;
		}
		break;
	}

	if (10 <= ii) {
		return -EAGAIN;
	}

	if (abov_tk_flash_erase(client) < 0) {
		LOG_ERR("don't erase flash data!");
		return -EIO;
	}

	SLEEP(1400);

	address = 0x800;
	count = size / 32;

	for (ii = 0; ii < count; ii++) {
		/* first 32byte is header */
		addrH = (unsigned char)((address >> 8) & 0xFF);
		addrL = (unsigned char)(address & 0xFF);
		memcpy(data, &image[ii * 32], 32);
		ret = abov_tk_fw_write(client, &addrH, &addrL, data);
		if (ret < 0) {
			LOG_ERR("fw_write.. ii = 0x%x err\r\n", ii);
			return ret;
		}

		address += 0x20;
		memset(data, 0, 32);
	}

	ret = abov_tk_i2c_read_checksum(client);
	ret = abov_tk_fw_mode_exit(client);
	if ((checksum_h == checksum_h_bin) && (checksum_l == checksum_l_bin)) {
		LOG_INFO("Firmware update success.\n");
	} else {
		LOG_ERR("Firmware update fail. checksum=0x%02x%02x,checksum_bin=0x%02x%02x\n",
			checksum_h, checksum_h_bin, checksum_l, checksum_l_bin);
		ret = -1;
	}
	SLEEP(100);

	return ret;
}

static int abov_fw_update(bool force)
{
	int update_loop;
	pabovXX_t this = abov_sar_ptr;
	struct i2c_client *client = this->bus;
	int rc;
	bool fw_upgrade = false;
	const struct firmware *fw = NULL;
	char fw_name[32] = {0};
	u8 fw_version = 0, fw_file_version = 0;
	u8 fw_modelno = 0, fw_file_modelno = 0;

	strcpy(fw_name, this->board->fw_name);
	strlcat(fw_name, ".BIN", NAME_MAX);
	rc = request_firmware(&fw, fw_name, this->pdev);
	if (rc < 0) {
		read_register(this, ABOV_VERSION_REG, &fw_version);
		read_register(this, ABOV_MODELNO_REG, &fw_modelno);
		LOG_ERR("Request firmware failed - %s (%d),current fw info inside IC:Version=0x%02x,ModelNo=0x%02x\n",
				this->board->fw_name, rc, fw_version, fw_modelno);
		return rc;
	}

    if (force == false) {
		read_register(this, ABOV_VERSION_REG, &fw_version);
		read_register(this, ABOV_MODELNO_REG, &fw_modelno);
		LOG_INFO("Version in sensor is:0x%02x ,ModelNo in sensor is:0x%02x\n", fw_version ,fw_modelno);
    }

	fw_file_modelno = fw->data[1];
	fw_file_version = fw->data[5];
	checksum_h_bin = fw->data[8];
	checksum_l_bin = fw->data[9];
	
	LOG_INFO("Version in file is:0x%02x ,ModelNo in file is:0x%02x\n" , fw_file_version ,fw_file_modelno);

	if ((force) || (fw_version < fw_file_version) ||(fw_modelno != fw_file_modelno)) {
		LOG_INFO("Firmware is not latest,going to fw upgrade...\n");
		fw_upgrade = true;
	} else {
		LOG_INFO("Firmware is latest,exiting fw upgrade...\n");
		fw_upgrade = false;
		rc = -EIO;
		goto rel_fw;
	}

	if (fw_upgrade) {
		for (update_loop = 0; update_loop < 10; update_loop++) {
			rc = _abov_fw_update(client, &fw->data[32], fw->size-32);
			if (rc < 0)
				LOG_ERR("retry : %d times!\n", update_loop);
			else {
				break;
			}
		}
		if (update_loop >= 10) {
			rc = -EIO;
		}
	}

rel_fw:
	release_firmware(fw);
	return rc;
}

static ssize_t force_update_fw_show(struct class *class,
		struct class_attribute *attr,
		char *buf)
{
	u8 fw_version = 0;
	pabovXX_t this = abov_sar_ptr;

	read_register(this, ABOV_VERSION_REG, &fw_version);

	return snprintf(buf, 17, "F/W Version:0x%02x\n", fw_version);
}

static ssize_t force_update_fw_store(struct class *class,
		struct class_attribute *attr,
		const char *buf, size_t count)
{
	pabovXX_t this = abov_sar_ptr;
	unsigned long val;
	int rc;

	if (count > 2)
		return -EINVAL;

	rc = kstrtoul(buf, 10, &val);
	if (rc != 0)
		return rc;

 	if(this->irq_disabled == 0) {
		disable_irq(this->irq);
		this->irq_disabled = 1;
	}

	mutex_lock(&this->mutex);
	if (!this->loading_fw  && val) {
		this->loading_fw = true;
		abov_fw_update(true);
		this->loading_fw = false;
	}
	mutex_unlock(&this->mutex);

	if(this->irq_disabled == 1) {
		enable_irq(this->irq);
		this->irq_disabled = 0;
	}

	return count;
}
static CLASS_ATTR_RW(force_update_fw);

static void capsense_update_work(struct work_struct *work)
{
	pabovXX_t this = container_of(work, abovXX_t, fw_update_work.worker);
	int ret;

	LOG_DBG("%s: start update firmware\n", __func__);
	if(this->irq_disabled == 0) {
	    disable_irq(this->irq);
		this->irq_disabled = 1;
    }
	mutex_lock(&this->mutex);
	this->loading_fw = true;
	ret = abov_fw_update(this->fw_update_work.force_update);
	this->loading_fw = false;
	mutex_unlock(&this->mutex);
	if(this->irq_disabled == 1) {
		enable_irq(this->irq);
		this->irq_disabled = 0;
	}

	if(ret == 0){
		initialize(this);
	}
	LOG_DBG("%s: update firmware end\n", __func__);
}

static void abovXX_process_interrupt(pabovXX_t this, u8 nirqlow)
{
	if (!this) {
		pr_err("abovXX_worker_func, NULL abovXX_t\n");
		return;
	}
	/* since we are not in an interrupt don't need to disable irq. */
	this->statusFunc(this);
	if (unlikely(this->useIrqTimer && nirqlow)) {
		/* In case we need to send a timer for example on a touchscreen
		 * checking penup, perform this here
		 */
		cancel_delayed_work(&this->dworker);
		schedule_delayed_work(&this->dworker, msecs_to_jiffies(this->irqTimeout));
		LOG_INFO("Schedule Irq timer");
	}
}


static void abovXX_worker_func(struct work_struct *work)
{
	pabovXX_t this = 0;

	if (work) {
		this = container_of(work, abovXX_t, dworker.work);
		if (!this) {
			LOG_ERR("abovXX_worker_func, NULL abovXX_t\n");
			return;
		}
		if ((!this->get_nirq_low) || (!this->get_nirq_low(this->board->irq_gpio))) {
			/* only run if nirq is high */
			abovXX_process_interrupt(this, 0);
		}
	} else {
		LOG_ERR("abovXX_worker_func, NULL work_struct\n");
	}
}
static irqreturn_t abovXX_interrupt_thread(int irq, void *data)
{
	pabovXX_t this = 0;
	this = data;

	mutex_lock(&this->mutex);
	LOG_DBG("abovXX_irq\n");
	if ((!this->get_nirq_low) || this->get_nirq_low(this->board->irq_gpio)) {
		this->int_state = 1;
		abovXX_process_interrupt(this, 1);
	} else {
		LOG_ERR("abovXX_irq - nirq read high\n");
	}
	mutex_unlock(&this->mutex);
	return IRQ_HANDLED;
}

int abovXX_sar_init(pabovXX_t this)
{
	int err = 0;

	if (this && this->pDevice) {
		/* initialize worker function */
		INIT_DELAYED_WORK(&this->dworker, abovXX_worker_func);

		/* initialize mutex */
		mutex_init(&this->mutex);
		/* initailize interrupt reporting */
		this->irq_disabled = 0;
		err = request_threaded_irq(this->irq, NULL, abovXX_interrupt_thread,
				IRQF_TRIGGER_FALLING | IRQF_ONESHOT, this->pdev->driver->name,
				this);
		if (err) {
			LOG_ERR("irq %d busy?\n", this->irq);
			return err;
		}
		this->int_state = 0;
		LOG_INFO("registered with threaded irq (%d)\n", this->irq);
		/* call init function pointer (this should initialize all registers */
		if (this->init)
			return this->init(this);
		LOG_ERR("No init function!!!!\n");
	}
	return -ENOMEM;
}


/**
 * detect if abov exist or not
 * return 1 if chip exist else return 0
 */
char *panel_sarsensor_name = "sar not find";
static int abov_detect(struct i2c_client *client)
{
	s32 returnValue = 0, i;
	u8 address = ABOV_VENDOR_ID_REG;
	u8 value = 0xAB;

	if (client) {
		for (i = 0; i < 10; i++) {
			returnValue = i2c_smbus_read_byte_data(client, address);
			LOG_DBG("abov read_register for %d time Addr: 0x%02x Return: 0x%02x\n",
					i, address, returnValue);
			if (returnValue >= 0) {
				if (value == returnValue) {
					LOG_INFO("abov detect success!\n");
					strcpy(panel_sarsensor_name,"ABOVE");
					return NORMAL_MODE;
				}
			}
			msleep(10);
		}
		LOG_INFO("abov boot detect start\n");
		for (i = 0; i < 3; i++) {
				if(abov_tk_fw_mode_enter(client) == 0) {
					LOG_INFO("abov boot detect success!\n");
					return BOOTLOADER_MODE;
				}
		}
	}
	LOG_INFO("abov detect failed!!!\n");
		return UNKONOW_MODE;
}


/**
 * fn static int abov_probe(struct i2c_client *client, const struct i2c_device_id *id)
 * brief Probe function
 * param client pointer to i2c_client
 * param id pointer to i2c_device_id
 * return Whether probe was successful
 */
static int abov_probe(struct i2c_client *client, const struct i2c_device_id *id)
{
	pabovXX_t this = 0;
	pabov_t pDevice = 0;
	pabov_platform_data_t pplatData = 0;
	bool isForceUpdate = false;
	int ret;
	struct input_dev *input_ch0 = NULL;
	struct input_dev *input_ch1 = NULL;

	LOG_INFO("abov_probe() start\n");
	if (!i2c_check_functionality(client->adapter,
			I2C_FUNC_SMBUS_READ_WORD_DATA))
		return -EIO;

	pplatData = kzalloc(sizeof(struct abov_platform_data), GFP_KERNEL);
	if (!pplatData) {
		LOG_ERR("platform data is required!\n");
		return -EINVAL;
	}
	abov_platform_data_of_init(client, pplatData);
	client->dev.platform_data = pplatData;

        pplatData->cap_vdd = regulator_get(&client->dev, "cap_vdd");
        if (IS_ERR(pplatData->cap_vdd)) {
                if (PTR_ERR(pplatData->cap_vdd) == -EPROBE_DEFER) {
                        ret = PTR_ERR(pplatData->cap_vdd);
                        goto err_vdd_error;
                }
                LOG_ERR("%s: Failed to get regulator\n", __func__);
        } else {
                ret = regulator_enable(pplatData->cap_vdd);

                if (ret) {
                        regulator_put(pplatData->cap_vdd);
                        LOG_ERR("%s: Error %d enable regulator\n",
                                         __func__, ret);
                        goto err_vdd_error;
                }
                pplatData->cap_vdd_en = true;
                LOG_INFO("cap_vdd regulator is %s\n",
                                 regulator_is_enabled(pplatData->cap_vdd) ?
                                 "on" : "off");
        }

	pplatData->cap_svdd = regulator_get(&client->dev, "cap_svdd");
        if (IS_ERR(pplatData->cap_svdd)) {
                if (PTR_ERR(pplatData->cap_svdd) == -EPROBE_DEFER) {
                        ret = PTR_ERR(pplatData->cap_svdd);
                        goto err_svdd_error;
                }
                LOG_ERR("%s: Failed to get regulator\n", __func__);
        } else {
                ret = regulator_enable(pplatData->cap_svdd);

                if (ret) {
                        regulator_put(pplatData->cap_svdd);
                        LOG_ERR("%s: Error %d enable regulator\n",
                                         __func__, ret);
                        goto err_svdd_error;
                }
                pplatData->cap_svdd_en = true;
                LOG_INFO("cap_svdd regulator is %s\n",
                                 regulator_is_enabled(pplatData->cap_svdd) ?
                                 "on" : "off");
        }

	/* detect if abov exist or not */
	ret = abov_detect(client);
	if (ret == UNKONOW_MODE) {
		ret = -ENODEV;
		goto err_chip_id_error;
	}
	if (ret == BOOTLOADER_MODE) {
		LOG_INFO("abov enter boot mode\n");
		isForceUpdate = true;
	}

	this = kzalloc(sizeof(abovXX_t), GFP_KERNEL); /* create memory for main struct */
	LOG_DBG("\t Initialized Main Memory: 0x%p\n", this);

	if (this) {
		/* In case we need to reinitialize data
		 * (e.q. if suspend reset device) */
		this->init = initialize;
		/* pointer to function from platform data to get pendown
		 * (1->NIRQ=0, 0->NIRQ=1) */
		this->get_nirq_low = pplatData->get_is_nirq_low;
		/* save irq in case we need to reference it */
		this->irq = gpio_to_irq(client->irq);
		/* do we need to create an irq timer after interrupt ? */
		this->useIrqTimer = 0;
		this->board = pplatData;
		/* Setup function to call on corresponding reg irq source bit */
		this->statusFunc = touchProcess;

		/* setup i2c communication */
		this->bus = client;
		i2c_set_clientdata(client, this);

		/* record device struct */
		this->pdev = &client->dev;

		/* create memory for device specific struct */
		this->pDevice = pDevice = kzalloc(sizeof(abov_t), GFP_KERNEL);
		LOG_DBG("\t Initialized Device Specific Memory: 0x%p\n",
				pDevice);
		abov_sar_ptr = this;
		if (pDevice) {
			/* for accessing items in user data (e.g. calibrate) */
			ret = sysfs_create_group(&client->dev.kobj, &abov_attr_group);

			/* Add Pointer to main platform data struct */
			pDevice->hw = pplatData;

			/* Initialize the button information initialized with keycodes */
			pDevice->pbuttonInformation = pplatData->pbuttonInformation;

			/* Create the input device */
			input_ch0 = input_allocate_device();
			if (!input_ch0) {
				ret = -ENOMEM;
				goto err_ch0_alloc;
			}

			/* Set all the keycodes */
			#ifdef INPUT_REPORT_TYPE_KEY
			__set_bit(EV_KEY, input_ch0->evbit);
			__set_bit(KEY_VALUE_CH0_RELEASE, input_ch0->keybit); 
			__set_bit(KEY_VALUE_CH0_DETECT, input_ch0->keybit); 			
			#else
			__set_bit(EV_ABS, input_ch0->evbit);
			input_set_abs_params(input_ch0, ABS_DISTANCE, -1, 100, 0, 0);
			#endif
			/* save the input pointer and finish initialization */
			pDevice->pbuttonInformation->input_ch0 = input_ch0;
			input_ch0->name = this->board->cap_ch0_name;
			if (input_register_device(input_ch0)) {
				LOG_ERR("add ch0 cap touch unsuccess\n");
				ret = -ENOMEM;
				goto err_ch0_register;
			}
			/* Create the input device */
			input_ch1 = input_allocate_device();
			if (!input_ch1) {
				ret = -ENOMEM;
				goto err_ch1_alloc;
			}
			/* Set all the keycodes */
			#ifdef INPUT_REPORT_TYPE_KEY
			__set_bit(EV_KEY, input_ch1->evbit);
			__set_bit(KEY_VALUE_CH1_RELEASE, input_ch1->keybit);
			__set_bit(KEY_VALUE_CH1_DETECT, input_ch1->keybit); 	
			#else			
			__set_bit(EV_ABS, input_ch1->evbit);
			input_set_abs_params(input_ch1, ABS_DISTANCE, -1, 100, 0, 0);
			#endif
			/* save the input pointer and finish initialization */
			pDevice->pbuttonInformation->input_ch1 = input_ch1;
			/* save the input pointer and finish initialization */
			input_ch1->name = this->board->cap_ch1_name;
			if (input_register_device(input_ch1)) {
				LOG_INFO("add ch1 cap touch unsuccess\n");
				ret = -ENOMEM;
				goto err_ch1_register;
			} 
		}

		ret = class_register(&capsense_class);
		if (ret < 0) {
			LOG_ERR("Create fsys class failed (%d)\n", ret);
			ret = -ENOMEM;
			goto err_class_register;
		}

		ret = class_create_file(&capsense_class, &class_attr_sar_diff_ch0);
        if (ret < 0) {
            LOG_DBG("Create sar_diff_ch0 file failed (%d)\n", ret);
            ret = -ENOMEM;
			goto err_class_creat;
        }

		ret = class_create_file(&capsense_class, &class_attr_sar_diff_ch1);
        if (ret < 0) {
            LOG_DBG("Create sar_diff_ch1 file failed (%d)\n", ret);
            ret = -ENOMEM;
			goto err_class_creat;
        }

		ret = class_create_file(&capsense_class, &class_attr_sar_cap_ch0);
        if (ret < 0) {
            LOG_DBG("Create sar_cap_ch0 file failed (%d)\n", ret);
            ret = -ENOMEM;
			goto err_class_creat;
        }

		ret = class_create_file(&capsense_class, &class_attr_sar_cap_ch1);
        if (ret < 0) {
            LOG_DBG("Create sar_cap_ch1 file failed (%d)\n", ret);
            ret = -ENOMEM;
			goto err_class_creat;
        }

		ret = class_create_file(&capsense_class, &class_attr_sar_state);
        if (ret < 0) {
            LOG_DBG("Create sar_state file failed (%d)\n", ret);
            ret = -ENOMEM;
			goto err_class_creat;
        }

		ret = class_create_file(&capsense_class, &class_attr_int_state);
        if (ret < 0) {
            LOG_DBG("Create int_state file failed (%d)\n", ret);
            ret = -ENOMEM;
			goto err_class_creat;
        }

		ret = class_create_file(&capsense_class, &class_attr_enable);
		if (ret < 0) {
			LOG_ERR("Create enable file failed (%d)\n", ret);
            ret = -ENOMEM;
			goto err_class_creat;
		}

		ret = class_create_file(&capsense_class, &class_attr_reg);
		if (ret < 0) {
			LOG_DBG("Create reg file failed (%d)\n", ret);
            ret = -ENOMEM;
			goto err_class_creat;
		}

		ret = class_create_file(&capsense_class, &class_attr_force_update_fw);
		if (ret < 0) {
			LOG_ERR("Create update_fw file failed (%d)\n", ret);
            ret = -ENOMEM;
			goto err_class_creat;
		}

		abovXX_sar_init(this);

		write_register(this, ABOV_CTRL_MODE_REG, ABOV_CTRL_MODE_STOP);
		mEnabled = 0;

		this->loading_fw = false;
		this->fw_update_work.force_update = isForceUpdate;
		INIT_WORK(&this->fw_update_work.worker, capsense_update_work);
		schedule_work(&this->fw_update_work.worker);
		
       LOG_INFO("abov_probe() end\n");
		return  0;
	}
	return -ENOMEM;

err_class_creat:
	LOG_ERR("%s unregister capsense class.\n", __func__);
	class_unregister(&capsense_class);

err_class_register:
	LOG_ERR("%s unregister ch1 device.\n", __func__);
	input_unregister_device(input_ch1);	

err_ch1_register:
    LOG_ERR("%s input free ch1 device.\n", __func__);
	input_free_device(input_ch1);

err_ch1_alloc:
	LOG_ERR("%s unregister ch0 device.\n", __func__);
	input_unregister_device(input_ch0);	

err_ch0_register:
    LOG_ERR("%s input free ch0 device.\n", __func__);
	input_free_device(input_ch0);

err_ch0_alloc:
    LOG_ERR("%s free this:.\n", __func__);
	kfree(this);

err_chip_id_error:
	LOG_ERR("%s sensor does not exist.\n", __func__);
	regulator_disable(pplatData->cap_svdd);
    regulator_put(pplatData->cap_svdd);	

err_svdd_error:
	LOG_ERR("%s svdd defer.\n", __func__);
	regulator_disable(pplatData->cap_vdd);
	regulator_put(pplatData->cap_vdd);

err_vdd_error:
	LOG_ERR("%s free pplatData.\n", __func__);
	kfree(pplatData);
	
	return ret;
}

/**
 * fn static int abov_remove(struct i2c_client *client)
 * brief Called when device is to be removed
 * param client Pointer to i2c_client struct
 * return Value from abovXX_sar_remove()
 */
static int abov_remove(struct i2c_client *client)
{
	pabov_platform_data_t pplatData = 0;
	pabov_t pDevice = 0;
	pabovXX_t this = i2c_get_clientdata(client);

	pDevice = this->pDevice;
	if (this && pDevice) {
		input_unregister_device(pDevice->pbuttonInformation->input_ch0);
		input_unregister_device(pDevice->pbuttonInformation->input_ch1);

		if (this->board->cap_svdd_en) {
			regulator_disable(this->board->cap_svdd);
			regulator_put(this->board->cap_svdd);
		}

		if (this->board->cap_vdd_en) {
			regulator_disable(this->board->cap_vdd);
			regulator_put(this->board->cap_vdd);
		}

		sysfs_remove_group(&client->dev.kobj, &abov_attr_group);
		pplatData = client->dev.platform_data;
		kfree(this->pDevice);
		cancel_delayed_work_sync(&this->dworker); /* Cancel the Worker Func */
		free_irq(this->irq, this);
		kfree(this);
		return 0;
	}
	return -ENOMEM;
}

static int abov_suspend(struct device *dev)
{
	pabovXX_t this = dev_get_drvdata(dev);
	LOG_INFO("%s start.\n", __func__);
	
	if (this) {
		if (mEnabled)
			write_register(this, ABOV_CTRL_MODE_REG, ABOV_CTRL_MODE_SLEEP);
		else
			write_register(this, ABOV_CTRL_MODE_REG, ABOV_CTRL_MODE_STOP);
	}
	LOG_INFO("%s end.\n", __func__);
	return 0;
}

static int abov_resume(struct device *dev)
{
	pabovXX_t this = dev_get_drvdata(dev);
	LOG_INFO("%s start.\n", __func__);
	if (this) {
		if (mEnabled)
			write_register(this, ABOV_CTRL_MODE_REG, ABOV_CTRL_MODE_ACTIVE);
		else
			write_register(this, ABOV_CTRL_MODE_REG, ABOV_CTRL_MODE_STOP);		
	}
	LOG_INFO("%s end.\n", __func__);
	return 0;
}
static SIMPLE_DEV_PM_OPS(abov_pm_ops, abov_suspend, abov_resume);


#ifdef CONFIG_OF
static const struct of_device_id abov_match_tbl[] = {
	{ .compatible = "abov,abov_sar" },
	{ },
};
MODULE_DEVICE_TABLE(of, abov_match_tbl);
#endif

static struct i2c_device_id abov_idtable[] = {
	{ DRIVER_NAME, 0 },
	{ }
};
MODULE_DEVICE_TABLE(i2c, abov_idtable);

static struct i2c_driver abov_driver = {
	.driver = {
		.owner  = THIS_MODULE,
		.name   = DRIVER_NAME,
		.of_match_table = of_match_ptr(abov_match_tbl),
		.pm     = &abov_pm_ops,
	},
	.id_table = abov_idtable,
	.probe	  = abov_probe,
	.remove	  = abov_remove,
};
static int __init abov_init(void)
{
	return i2c_add_driver(&abov_driver);
}
static void __exit abov_exit(void)
{
	i2c_del_driver(&abov_driver);
}

module_init(abov_init);
module_exit(abov_exit);

MODULE_AUTHOR("ABOV Corp.");
MODULE_DESCRIPTION("ABOV Capacitive Touch Controller Driver");
MODULE_LICENSE("GPL");
MODULE_VERSION("1.0");
