
#ifndef __ET5907_REGISTERS_H__
#define __ET5907_REGISTERS_H__

/* Regulator Registers */
#define	ET5907_REG_CHIP_ID				0x00
#define	ET5907_REG_CHIP_ID_DEFAULT		0x01
#define	ET5907_REG_CHIP_REV				0x01
#define	ET5907_REG_CURR_LIMT			0x02
#define	ET5907_REG_LDO1_VOUT			0x04
#define	ET5907_REG_LDO2_VOUT			0x05
#define	ET5907_REG_LDO3_VOUT			0x06
#define	ET5907_REG_LDO4_VOUT			0x07
#define	ET5907_REG_LDO5_VOUT			0x08
#define	ET5907_REG_LDO6_VOUT			0x09
#define	ET5907_REG_LDO7_VOUT			0x0A

#define	ET5907_REG_LDO1_SEQ				0x0B
#define	ET5907_REG_LDO2_SEQ				0x0B
#define	ET5907_REG_LDO3_SEQ				0x0C
#define	ET5907_REG_LDO4_SEQ				0x0C
#define	ET5907_REG_LDO5_SEQ				0x0D
#define	ET5907_REG_LDO6_SEQ				0x0D
#define	ET5907_REG_LDO7_SEQ				0x0E

#define	ET5907_REG_LDO_EN				0x03
#define	ET5907_REG_SEQ_CONF				0x0F

#define	ET5907_MAX_REGISTER				0x10

#define ET5907_MAX_REGULATORS	7

#define ET5907_CURR_ILIM_MASK		0x01

#define ET5907_LDO_VOUT_MASK		0xFF

#define ET5907_LDO1_VOUT_MASK		0x64
#define ET5907_LDO2_VOUT_MASK		0x64
#define ET5907_LDO3_VOUT_MASK		0xA0
#define ET5907_LDO4_VOUT_MASK		0xA0
#define ET5907_LDO5_VOUT_MASK		0xA0
#define ET5907_LDO6_VOUT_MASK		0xA0
#define ET5907_LDO7_VOUT_MASK		0xA0

#define MAX_REG_NAME			20

/* ET5907 REGULATOR IDs */
enum {
	/* LDOs */
	ET5907_ID_LDO1,
	ET5907_ID_LDO2,
	ET5907_ID_LDO3,
	ET5907_ID_LDO4,
	ET5907_ID_LDO5,
	ET5907_ID_LDO6,
	ET5907_ID_LDO7
};

enum {
	RWREG_OP_READ = 0,
	RWREG_OP_WRITE = 1,
};

static struct rwreg_operation_t {
	int type;			/*  0: read, 1: write */
	u8 reg;				/*  register */
	int len;			/*  read/write length */
	u8 val;				/*  length = 1; read: return value, write: op return */
	int ret;			/*  0: success, otherwise: fail */
	char *opbuf;		/*  length >= 1, read return value, write: op return */
} rw_buf;

typedef struct et5907_config_ldo_voltage {
	u8 reg;
	u8 reg_value;
} et5907_config_match;

static et5907_config_match et5907_ldo_table[] = {
	{.reg = ET5907_REG_LDO1_VOUT , .reg_value = ET5907_LDO1_VOUT_MASK},
	{.reg = ET5907_REG_LDO2_VOUT , .reg_value = ET5907_LDO2_VOUT_MASK},
	{.reg = ET5907_REG_LDO3_VOUT , .reg_value = ET5907_LDO3_VOUT_MASK},
	{.reg = ET5907_REG_LDO4_VOUT , .reg_value = ET5907_LDO4_VOUT_MASK},
	{.reg = ET5907_REG_LDO5_VOUT , .reg_value = ET5907_LDO5_VOUT_MASK},
	{.reg = ET5907_REG_LDO6_VOUT , .reg_value = ET5907_LDO6_VOUT_MASK},
	{.reg = ET5907_REG_LDO7_VOUT , .reg_value = ET5907_LDO7_VOUT_MASK},
};

struct et5907_regulator {
	struct regulator_desc desc;
	/* Current limiting */
	unsigned	n_current_limits;
	const int	*current_limits;
	unsigned char limit_mask;
	unsigned char conf;		/* curr limits register */

	struct device		*dev;
	struct regmap		*regmap;
	struct regulator_dev	*rdev;
	struct device_node	*of_node;


};

struct et5907 {
	struct device *dev;
	struct regmap *regmap;
	struct regulator_dev *rdev[ET5907_MAX_REGULATORS];
	int enable_gpio;
};


static const int et5907_ldo1_2_curr_limits[] = {
	1200000, 1400000
};

static const int et5907_ldo3_4_curr_limits[] = {
	480000, 620000
};

static const int et5907_ldo5_6_curr_limits[] = {
	480000, 620000
};

static const int et5907_ldo7_curr_limits[] = {
	480000, 620000
};

static const struct regmap_config et5907_regmap_config = {
	.reg_bits = 8,
	.val_bits = 8,
	.max_register=ET5907_MAX_REGISTER,
};

/*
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
*/
#endif	/* __ET5907_REGISTERS_H__ */
