// SPDX-License-Identifier: GPL-2.0
#include <linux/i2c.h>
#include "ybimu.h"

static int yb_i2c_read(struct device *dev, u8 reg, u8 *data, int len)
{
	struct i2c_client *client = to_i2c_client(dev);
	int n = reg == YB_RAW ? 6 : len;
	int i, ret;

	for (i = 0; i < len; i += n) {
		ret = i2c_smbus_read_i2c_block_data(client, reg + i, n, data + i);
		if (ret != n)
			return ret < 0 ? ret : -EIO;
		usleep_range(1000, 1500);
	}
	return 0;
}

static int yb_i2c_command(struct device *dev, u8 reg, int val, unsigned int ms)
{
	struct i2c_client *client = to_i2c_client(dev);
	u8 temp[] = { val, (u16)val >> 8 };
	unsigned long deadline;
	u8 state;
	int ret;

	if (reg == YB_TEMP)
		ret = i2c_smbus_write_i2c_block_data(client, reg, 2, temp);
	else
		ret = i2c_smbus_write_byte_data(client, reg, val);
	if (ret || !ms)
		return ret;
	deadline = jiffies + msecs_to_jiffies(ms);
	do {
		msleep(100);
		ret = yb_i2c_read(dev, reg, &state, 1);
		if (ret || state)
			return ret ? ret : state;
	} while (time_before(jiffies, deadline));
	return -ETIMEDOUT;
}

static int yb_i2c_probe(struct i2c_client *client)
{
	struct yb_device *yb;
	u8 version[3];
	int ret;

	if (!i2c_check_functionality(client->adapter, I2C_FUNC_SMBUS_I2C_BLOCK |
				      I2C_FUNC_SMBUS_WRITE_BYTE_DATA))
		return -EOPNOTSUPP;
	ret = yb_i2c_read(&client->dev, YB_VERSION, version, sizeof(version));
	if (ret)
		return ret;
	yb = devm_kzalloc(&client->dev, sizeof(*yb), GFP_KERNEL);
	if (!yb)
		return -ENOMEM;
	yb->read = yb_i2c_read;
	yb->command = yb_i2c_command;
	return yb_register(&client->dev, yb);
}

static const struct of_device_id yb_i2c_ids[] = {
	{ .compatible = "yahboom,ybimu-i2c" }, {}
};
MODULE_DEVICE_TABLE(of, yb_i2c_ids);

static struct i2c_driver yb_i2c_driver = {
	.driver = { .name = "ybimu-i2c", .of_match_table = yb_i2c_ids },
#if LINUX_VERSION_CODE < KERNEL_VERSION(6, 3, 0)
	.probe_new = yb_i2c_probe,
#else
	.probe = yb_i2c_probe,
#endif
};
module_i2c_driver(yb_i2c_driver);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("YB IMU I2C driver");
