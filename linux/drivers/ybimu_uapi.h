/* SPDX-License-Identifier: GPL-2.0 WITH Linux-syscall-note */
#ifndef YBIMU_UAPI_H
#define YBIMU_UAPI_H
#include <linux/ioctl.h>
#include <linux/types.h>

/* Wire bytes, little endian. No native pointers or implicit padding. */
struct ybimu_frame {
	__u8 raw[18], quaternion[16], euler[12], baro[16];
};
#define YB_GET_VERSION _IOR('Y', 1, __u8[3])
#define YB_GET_RAW     _IOR('Y', 2, __u8[18])
#define YB_GET_QUAT    _IOR('Y', 3, __u8[16])
#define YB_GET_EULER   _IOR('Y', 4, __u8[12])
#define YB_GET_BARO    _IOR('Y', 5, __u8[16])
#define YB_SET_ALGO    _IOW('Y', 6, __s32)
#define YB_SET_RATE    _IOW('Y', 7, __s32)
#define YB_CAL_IMU     _IO('Y', 8)
#define YB_CAL_MAG     _IO('Y', 9)
#define YB_CAL_TEMP    _IOW('Y', 10, __s32)
#define YB_RESET_DATA  _IO('Y', 11)
#endif
