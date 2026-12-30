// SPDX-License-Identifier: GPL-2.0
#include <linux/serdev.h>
#include <linux/of.h>
#include "ybimu.h"

struct yb_uart {
	struct yb_device base;
	spinlock_t lock;
	struct completion done;
	u8 pending, reply[18], expected;
	u8 frame[40], used;
};

static u8 checksum(const u8 *p, int n)
{
	u8 sum = 0;

	while (n--)
		sum += *p++;
	return sum;
}

static void yb_frame(struct yb_uart *u)
{
	u8 *p = u->frame + 4;
	u8 func = u->frame[3], len = u->frame[2] - 5;

	if (func == YB_STATE) {
		if (len != 2 || (*p != YB_IMU && *p != YB_MAG && *p != YB_TEMP))
			return;
		func = *p++;
		len--;
	} else if (func != YB_RAW && func != YB_QUAT && func != YB_EULER &&
		   func != YB_BARO && func != YB_VERSION) {
		return;
	}
	spin_lock(&u->lock);
	if (func == u->pending && len == u->expected) {
		memcpy(u->reply, p, len);
		u->pending = 0;
		complete(&u->done);
	}
	spin_unlock(&u->lock);
}

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 6, 0)
static ssize_t yb_receive(struct serdev_device *ser, const u8 *data, size_t count)
#else
static int yb_receive(struct serdev_device *ser, const unsigned char *data, size_t count)
#endif
{
	struct yb_uart *u = serdev_device_get_drvdata(ser);
	u8 *f = u->frame;
	size_t i;

	for (i = 0; i < count; i++) {
		f[u->used++] = data[i];
		while (u->used) {
			int drop = 1;

			if (f[0] == 0x7e && (u->used < 2 || f[1] == 0x23)) {
				if (u->used < 3)
					break;
				if (f[2] >= 6 && f[2] <= sizeof(u->frame)) {
					if (u->used < f[2])
						break;
					if (checksum(f, f[2] - 1) == f[f[2] - 1]) {
						yb_frame(u);
						drop = f[2];
					}
				}
			}
			u->used -= drop;
			memmove(f, f + drop, u->used);
		}
	}
	return count;
}

static const struct serdev_device_ops yb_ops = {
	.receive_buf = yb_receive,
	.write_wakeup = serdev_device_write_wakeup,
};

static int yb_send(struct device *dev, u8 func, int val)
{
	u8 buf[8] = { 0x7e, 0x23, 7, func, val, 0x5f };
	int ret;

	if (func == YB_VERSION) {
		buf[3] = YB_REQUEST;
		buf[4] = YB_VERSION;
		buf[5] = 0;
	} else if (func == YB_TEMP) {
		buf[2] = 8;
		buf[5] = (u16)val >> 8;
		buf[6] = 0x5f;
	}
	buf[buf[2] - 1] = checksum(buf, buf[2] - 1);
	ret = serdev_device_write(to_serdev_device(dev), buf, buf[2], HZ);
	return ret == buf[2] ? 0 : (ret < 0 ? ret : -EIO);
}

/* The sysfs mutex serializes requests. Stream reads wait for a fresh frame. */
static int yb_wait(struct device *dev, u8 func, int val, u8 *out, int len,
		   unsigned int ms)
{
	struct yb_uart *u = dev_get_drvdata(dev);
	int ret = 0;

	spin_lock_bh(&u->lock);
	reinit_completion(&u->done);
	u->pending = func;
	u->expected = len;
	spin_unlock_bh(&u->lock);
	if (func == YB_VERSION || len == 1)
		ret = yb_send(dev, func, val);
	if (!ret && !wait_for_completion_timeout(&u->done, msecs_to_jiffies(ms)))
		ret = -ETIMEDOUT;
	spin_lock_bh(&u->lock);
	u->pending = 0;
	if (!ret)
		memcpy(out, u->reply, len);
	spin_unlock_bh(&u->lock);
	return ret;
}

static int yb_uart_read(struct device *dev, u8 func, u8 *out, int len)
{
	return yb_wait(dev, func, 0, out, len, 500);
}

static int yb_uart_command(struct device *dev, u8 func, int val, unsigned int ms)
{
	u8 state;
	int ret;

	if (!ms)
		return yb_send(dev, func, val);
	ret = yb_wait(dev, func, val, &state, 1, ms);
	return ret ? ret : state;
}

static int yb_uart_probe(struct serdev_device *ser)
{
	struct device *dev = &ser->dev;
	struct yb_uart *u;
	int ret;

	u = devm_kzalloc(dev, sizeof(*u), GFP_KERNEL);
	if (!u)
		return -ENOMEM;
	u->base.has_report_rate = true;
	u->base.read = yb_uart_read;
	u->base.command = yb_uart_command;
	spin_lock_init(&u->lock);
	init_completion(&u->done);
	serdev_device_set_drvdata(ser, u);
	serdev_device_set_client_ops(ser, &yb_ops);
	ret = devm_serdev_device_open(dev, ser);
	if (ret)
		return ret;
	if (!serdev_device_set_baudrate(ser, 115200))
		return -EIO;
	serdev_device_set_flow_control(ser, false);
	return yb_register(dev, &u->base);
}

static const struct of_device_id yb_uart_ids[] = {
	{ .compatible = "yahboom,ybimu-uart" }, {}
};
MODULE_DEVICE_TABLE(of, yb_uart_ids);

static struct serdev_device_driver yb_uart_driver = {
	.driver = { .name = "ybimu-uart", .of_match_table = yb_uart_ids },
	.probe = yb_uart_probe,
};
module_serdev_device_driver(yb_uart_driver);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("YB IMU UART driver");
