/* SPDX-License-Identifier: GPL-2.0 */
#ifndef YBIMU_H
#define YBIMU_H
#include <linux/device.h>
#include <linux/mutex.h>
#include <linux/module.h>
#include <linux/version.h>
#include <linux/delay.h>

enum {
	YB_VERSION = 0x01, YB_RAW = 0x04, YB_QUAT = 0x16, YB_EULER = 0x26,
	YB_BARO = 0x32, YB_RATE = 0x60, YB_ALGO = 0x61, YB_IMU = 0x70,
	YB_MAG = 0x71, YB_TEMP = 0x73, YB_REQUEST = 0x80, YB_STATE = 0x81,
	YB_RESET = 0xa0,
};

struct yb_device {
	struct mutex lock;
	int (*read)(struct device *, u8, u8 *, int);
	int (*command)(struct device *, u8, int, unsigned int);
	int calibration_state;
	bool has_report_rate;
};

int yb_register(struct device *dev, struct yb_device *yb);
#endif
