#include "ybimu.h"
#include "../../drivers/ybimu_uapi.h"
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

_Static_assert(sizeof(float) == 4, "Requires float32");
static const float scales[] = {16.f / 32767, 34.906585f / 32767, 800.f / 32767};

static int invalid(void)
{
    errno = EINVAL;
    return -1;
}

static void vector(const uint8_t *raw, int axis, float *out)
{
    const uint8_t *p = raw + 6 * axis;
    for (int i = 0; i < 3; i++, p += 2)
        out[i] = (int16_t)(p[0] | (p[1] << 8)) * scales[axis];
}

static void floats(const uint8_t *p, float *out, int count)
{
    for (int i = 0; i < count; i++, p += 4) {
        uint32_t bits = p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24);
        memcpy(out + i, &bits, sizeof(bits));
        if (count == 3)
            out[i] *= 57.2957795f;
    }
}

int ybimu_open(const char *path)
{
    return path ? open(path, O_RDWR | O_CLOEXEC) : invalid();
}

int ybimu_close(int fd) { return close(fd); }

int ybimu_read(int fd, ybimu_data_t *data)
{
    struct ybimu_frame f;
    float e[3], b[4];
    if (!data)
        return invalid();
    ssize_t n = read(fd, &f, sizeof(f));
    if (n < 0)
        return -1;
    if ((size_t)n != sizeof(f)) {
        errno = EIO;
        return -1;
    }
    vector(f.raw, 0, data->accel);
    vector(f.raw, 1, data->gyro);
    vector(f.raw, 2, data->mag);
    floats(f.quaternion, data->quaternion, 4);
    floats(f.euler, e, 3);
    data->roll = e[0];
    data->pitch = e[1];
    data->yaw = e[2];
    floats(f.baro, b, 4);
    data->height = b[0];
    data->temperature = b[1];
    data->pressure = b[2];
    data->pressure_contrast = b[3];
    return 0;
}

static int get_vector(int fd, int axis, float *out)
{
    uint8_t raw[18];
    if (!out)
        return invalid();
    if (ioctl(fd, YB_GET_RAW, raw) < 0)
        return -1;
    vector(raw, axis, out);
    return 0;
}

static int get_floats(int fd, unsigned long cmd, float *out)
{
    uint8_t bytes[16];
    if (!out)
        return invalid();
    if (ioctl(fd, cmd, bytes) < 0)
        return -1;
    floats(bytes, out, _IOC_SIZE(cmd) / 4);
    return 0;
}

int ybimu_get_accel(int fd, float v[3]) { return get_vector(fd, 0, v); }
int ybimu_get_gyro(int fd, float v[3]) { return get_vector(fd, 1, v); }
int ybimu_get_mag(int fd, float v[3]) { return get_vector(fd, 2, v); }
int ybimu_get_euler(int fd, float v[3]) { return get_floats(fd, YB_GET_EULER, v); }
int ybimu_get_quaternion(int fd, float v[4]) { return get_floats(fd, YB_GET_QUAT, v); }
int ybimu_get_baro(int fd, float v[4]) { return get_floats(fd, YB_GET_BARO, v); }
int ybimu_get_version(int fd, uint8_t v[3]) { return v ? ioctl(fd, YB_GET_VERSION, v) : invalid(); }
int ybimu_set_algo_type(int fd, int32_t axes) { return ioctl(fd, YB_SET_ALGO, &axes); }
int ybimu_set_report_rate(int fd, int32_t hz) { return ioctl(fd, YB_SET_RATE, &hz); }
int ybimu_calibrate_imu(int fd) { return ioctl(fd, YB_CAL_IMU, 0UL); }
int ybimu_calibrate_mag(int fd) { return ioctl(fd, YB_CAL_MAG, 0UL); }
int ybimu_calibrate_temp(int fd, int32_t t) { return ioctl(fd, YB_CAL_TEMP, &t); }
int ybimu_reset_user_data(int fd) { return ioctl(fd, YB_RESET_DATA, 0UL); }
