#include "ybimu.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc != 3 || (strcmp(argv[2], "imu") && strcmp(argv[2], "mag"))) {
        fprintf(stderr, "Usage: %s /dev/ybimu0 imu|mag\n", argv[0]);
        return 1;
    }
    int fd = ybimu_open(argv[1]);
    if (fd < 0) {
        perror("ybimu_open");
        return 1;
    }
    int state = !strcmp(argv[2], "imu") ? ybimu_calibrate_imu(fd) : ybimu_calibrate_mag(fd);
    if (state < 0)
        perror("calibration");
    else
        printf("Device calibration status: %d\n", state);
    ybimu_close(fd);
    return state < 0;
}
