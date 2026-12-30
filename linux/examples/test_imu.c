#include "ybimu.h"
#include <stdio.h>

int main(int argc, char **argv)
{
    ybimu_data_t d;
    int fd = ybimu_open(argc > 1 ? argv[1] : "/dev/ybimu0");
    if (fd < 0) {
        perror("ybimu_open");
        return 1;
    }
    int ret = ybimu_read(fd, &d);
    if (ret < 0)
        perror("ybimu_read");
    else
        printf("roll pitch yaw (deg): %.2f %.2f %.2f\n", d.roll, d.pitch, d.yaw);
    ybimu_close(fd);
    return ret < 0;
}
