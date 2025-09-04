/*
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * version 2 as published by the Free Software Foundation.
 */
#ifndef ABOV_SAR_H
#define ABOV_SAR_H

#include <linux/device.h>
#include <linux/slab.h>
#include <linux/interrupt.h>

/*
 *  I2C Registers
 */
#define ABOV_IRQSTAT_REG			0x00 
#define ABOV_VERSION_REG		    0x01
#define ABOV_MODELNO_REG		    0x02
#define ABOV_VENDOR_ID_REG		    0x03
#define ABOV_CTRL_MODE_REG			0x07
#define ABOV_CTRL_CHANNEL_REG		0x08
#define ABOV_CH0_DIFF_MSB_REG       0x34
#define ABOV_CH0_DIFF_LSB_REG       0x35
#define ABOV_CH1_DIFF_MSB_REG       0x36
#define ABOV_CH1_DIFF_LSB_REG       0x37
#define ABOV_CH0_CAP_MSB_REG        0x18
#define ABOV_CH0_CAP_LSB_REG        0x19
#define ABOV_CH1_CAP_MSB_REG        0x1A
#define ABOV_CH1_CAP_LSB_REG        0x1B
#define ABOV_REF0_CAP_MSB_REG       0x1E
#define ABOV_REF0_CAP_LSB_REG       0x1F
#define ABOV_REF1_CAP_MSB_REG       0x20
#define ABOV_REF1_CAP_LSB_REG       0x21
#define ABOV_RECALI_REG				0xFB

/* run mode */
#define ABOV_CTRL_MODE_ACTIVE		0x00
#define ABOV_CTRL_MODE_SLEEP		0x01
#define ABOV_CTRL_MODE_STOP			0x02

/* input report type: Key value , define by user*/
#define KEY_VALUE_CH0_RELEASE       0x296
#define KEY_VALUE_CH0_DETECT        0x297
#define KEY_VALUE_CH1_RELEASE       0x298
#define KEY_VALUE_CH1_DETECT        0x299

/* input report type: ABS value, define by user */
#define ABS_VALUE_RELEASE           0
#define ABS_VALUE_DETECT            1

/* enable body state mask */
#define ABOV_TCHCMPSTAT_TCHSTAT0_FLAG   0x01
#define ABOV_TCHCMPSTAT_TCHSTAT1_FLAG   0x02

/* check state */
#define S_FAR 		0
#define S_NEARLY   	1


enum boot_mode {
	NORMAL_MODE,
	BOOTLOADER_MODE,
	UNKONOW_MODE,
};


/**************************************
* define platform data
*
**************************************/
struct _buttonInfo {
	/* Mask to look for on Touch Status */
	int mask;
	/* Current state of button. */
	int state;
};

struct _totalButtonInformation {
	struct _buttonInfo *buttons;
	int buttonSize;
	struct input_dev *input_ch0;
	struct input_dev *input_ch1;
};
typedef struct _totalButtonInformation *pbuttonInformation_t;


static struct _buttonInfo pabovButtons[] = {
	{	
		.mask = ABOV_TCHCMPSTAT_TCHSTAT0_FLAG,
		.state = S_FAR,		
	},
	{ 	
		.mask = ABOV_TCHCMPSTAT_TCHSTAT1_FLAG,
		.state = S_FAR,
	},
};

struct abov_platform_data {
	struct regulator *cap_vdd;
	struct regulator *cap_svdd;
	bool cap_vdd_en;
	bool cap_svdd_en;
	unsigned irq_gpio;
	/* used for custom setting for channel and scan period */
	int cap_channel_ch0;
	int cap_channel_ch1;

	const char *cap_ch0_name;
	const char *cap_ch1_name;

	pbuttonInformation_t pbuttonInformation;
	const char *fw_name;

	int (*get_is_nirq_low)(unsigned irq_gpio);
};
typedef struct abov_platform_data *pabov_platform_data_t;

/***************************************
* define data struct/interrupt
* @pdev: pdev common device struction for linux
* @dworker: work struct for worker function
* @board: constant pointer to platform data
* @mutex: mutex for interrupt process
* @bus: either i2c_client or spi_client
* @pDevice: device specific struct pointer
* @read_flag : used for dump specified register
* @irq: irq number used
* @irqTimeout: msecs only set if useIrqTimer is true
* @irq_disabled: whether irq should be ignored
* @irq_gpio: irq gpio number
* @useIrqTimer: older models need irq timer for pen up cases
* @read_reg: record reg address which want to read
* @init: (re)initialize device
* @get_nirq_low: get whether nirq is low (platform data)
* @statusFunc: array of functions to call for corresponding status bit
***************************************/
struct fw_update {
	struct work_struct worker;
	bool force_update;
};

typedef struct abovXX abovXX_t, *pabovXX_t;
struct abovXX {
	struct device *pdev;
	struct delayed_work dworker;
	struct abov_platform_data *board;
	struct mutex mutex;
	void *bus;
	void *pDevice;
	int read_flag;
	int irq;
	int irqTimeout;
	/* interrupt check flag */
	int int_state;
	char irq_disabled;
	/* whether irq should be ignored.. cases if enable/disable irq is not used
	 * or does not work properly */
	u8 useIrqTimer;
	u8 read_reg;

	bool loading_fw;
	struct fw_update fw_update_work;

	/* Function Pointers */
	int (*init)(pabovXX_t this);
	/* since we are trying to avoid knowing registers, create a pointer to a
	 * common read register which would be to read what the interrupt source
	 * is from
	 */
	int (*get_nirq_low)(unsigned irq_gpio);
	void (*statusFunc)(pabovXX_t this);
};
#endif
