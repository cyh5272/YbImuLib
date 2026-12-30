#include "ybimu.h"
#include "../../drivers/ybimu_uapi.h"
#include <assert.h>
#include <errno.h>
#include <unistd.h>

int main(void)
{
    struct ybimu_frame f = {
        .raw = {0xff, 0x7f, [6] = 1, 0x80, [12] = 0xff, 0x7f},
        .quaternion = {0, 0, 0x80, 0x3f},
        .euler = {0xdb, 0x0f, 0xc9, 0x3f},
        .baro = {[6] = 0xc8, 0x41},
    };
    int p[2];
    ybimu_data_t d;
    assert(pipe(p) == 0);
    assert(write(p[1], &f, sizeof(f)) == sizeof(f));
    assert(ybimu_read(p[0], &d) == 0);
    assert(d.accel[0] == 16 && d.gyro[0] < -34.90f && d.gyro[0] > -34.91f);
    assert(d.mag[0] == 800 && d.quaternion[0] == 1 && d.temperature == 25);
    assert(d.roll > 89.99f && d.roll < 90.01f);
    assert(write(p[1], &f, 1) == 1);
    close(p[1]);
    assert(ybimu_read(p[0], &d) == -1 && errno == EIO);
    assert(ybimu_get_mag(p[0], d.mag) == -1 && errno == ENOTTY);
    close(p[0]);
    return 0;
}
