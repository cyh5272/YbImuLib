#ifndef YBIMU_SDK_H
#define YBIMU_SDK_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float accel[3], gyro[3], mag[3]; /* XYZ: g, rad/s, device magnetic units */
    float quaternion[4];
    float roll, pitch, yaw; /* degrees */
    float height, temperature, pressure, pressure_contrast;
} ybimu_data_t;

int ybimu_open(const char *path);
int ybimu_close(int fd);
int ybimu_read(int fd, ybimu_data_t *data);
int ybimu_get_accel(int fd, float xyz[3]);
int ybimu_get_gyro(int fd, float xyz[3]);
int ybimu_get_mag(int fd, float xyz[3]);
int ybimu_get_euler(int fd, float degrees[3]);
int ybimu_get_quaternion(int fd, float q[4]);
int ybimu_get_baro(int fd, float baro[4]);
int ybimu_get_version(int fd, uint8_t version[3]);
int ybimu_set_algo_type(int fd, int32_t axes);
int ybimu_set_report_rate(int fd, int32_t hz);
/* Calibration returns the device status (>=0), or -1 with errno. */
int ybimu_calibrate_imu(int fd);
int ybimu_calibrate_mag(int fd);
int ybimu_calibrate_temp(int fd, int32_t centidegrees);
int ybimu_reset_user_data(int fd);
#ifdef __cplusplus
}
#endif
#endif
