
## Linux 内核驱动

[驱动](./linux/drivers/) 不依赖 Python。I²C 和 UART 可单独选择，共享核心模块。外部模块需要 CONFIG_MODULES；I²C 需要 CONFIG_I2C，UART 需要 CONFIG_SERIAL_DEV_BUS 和 CONFIG_SERIAL_DEV_CTRL_TTY，并开启对应的 SoC 控制器。

| 芯片 | 示例总线 | 内核架构示例 |
|---|---|---|
| RK3588、RK3588S、RK3576、RK3568、RK3566 | I2C3、UART5 | arm64 |
| RK3399 | I2C3、UART4 | arm64 |
| RK3562、RK3328 | I2C1、UART1 | arm64 |
| RK3288、RV1106、RV1103 | I2C1、UART1 | arm |

1. 从 [设备树模板](./linux/dts/) 选择对应片段，**另存为 `ybimu.dtsi`，不要覆盖 SDK 同名 SoC 文件**。示例总线不是板级接线保证。按 SDK 和原理图核对控制器标签、引脚复用和设备冲突，仅保留实际接线的节点。I²C 地址为 0x23；UART 为 115200 8N1，无流控，由 serdev 独占，不要选控制台。在板级 DTS 末尾添加 `#include "ybimu.dtsi"`，按 SDK 流程重编、部署 DTB 并重启。
2. 在项目根目录编译，替换为与板上内核版本、配置、符号表一致的构建目录和工具链前缀。32 位内核使用 `ARCH=arm` 和 SDK 提供的 ARM32 工具链，用户态程序需匹配板上根文件系统 ABI。

```bash
KDIR=/path/to/kernel-build
export CROSS_COMPILE=aarch64-linux-gnu-
# 默认构建内核支持的接口。仅 I²C 追加 CONFIG_YBIMU_UART=n，仅 UART 追加 CONFIG_YBIMU_I2C=n。
make -C "$KDIR" M="$PWD/linux/drivers" ARCH=arm64 modules
"${CROSS_COMPILE}gcc" -O2 -Wall linux/examples/read_imu.c -o linux/examples/read_imu
```

也可集成到内核：将 `linux/drivers/` 的内容放入内核 `drivers/ybimu/`，在 `drivers/Kconfig` 添加 `source "drivers/ybimu/Kconfig"`，在 `drivers/Makefile` 添加 `obj-y += ybimu/`。通过 menuconfig 选择 YBIMU_I2C 或 YBIMU_UART，自动选中核心。

3. 将核心、所选总线模块及 `read_imu` 复制到板上，在对应目录执行（root）：

```bash
insmod ./ybimu_core.ko
insmod ./ybimu_i2c.ko   # 使用 I²C 时加载
insmod ./ybimu_uart.ko  # 使用 UART 时加载
find /sys/devices -type d -name ybimu
# 用上一步找到的实际路径替换示例
D=/sys/bus/i2c/devices/3-0023/ybimu
cat "$D/version"
./read_imu "$D"
```

每个设备有独立的 `ybimu` sysfs 目录。`raw` 是加速度、角速度、磁场各 XYZ 三个小端 int16；`quaternion`、`euler`、`baro` 分别为 4、3、4 个小端 float32。均以十六进制文本输出，由 [read_imu.c](./linux/examples/read_imu.c) 换算。各组非同步采样，UART 每次等待下一帧，500 ms 无对应上报则超时。

可写属性：`algorithm` 写 6 或 9；仅 UART 的 `report_rate` 写 10–100 Hz；`calibrate_imu`、`calibrate_mag` 写 1，`calibrate_temp` 写百分之一摄氏度（例如 2530 表示 25.30°C）。校准同步等待，超时分别为 7、120、2 秒；`calibration_state` 返回最近的设备状态码或负 errno。`reset_user_data` 写 1 会清除用户配置，谨慎使用。

## 用户态 C/C++ SDK

重新构建并加载上述模块后，每个设备提供 `/dev/ybimuN`（默认权限 0600，编号按注册顺序分配）。可用 `readlink -f /sys/class/misc/ybimu0/device` 确认总线。原 sysfs 仍可用。

```bash
# 项目根目录，切换工具链前先 clean
make -C linux/sdk clean
make -C linux/sdk CROSS_COMPILE=aarch64-linux-gnu-
# 产物位于 build/sdk；将 test_imu 和 calibration 复制到板上，按权限运行
./test_imu /dev/ybimu0
# 仅在需要校准时执行：./calibration /dev/ybimu0 imu
```

示例静态链接 SDK。应用包含 [ybimu.h](./linux/sdk/include/ybimu.h)，编译时加 `-Ilinux/sdk/include`，链接时追加 `build/sdk/libybimu.a` 或 `-Lbuild/sdk -lybimu`（动态链接须部署 `libybimu.so`）。默认产物集中在 `build/sdk/`，可通过 `OUTPUT_DIR=/其他目录` 覆盖。见 [读取示例](./linux/examples/test_imu.c) 与 [校准示例](./linux/examples/calibration.c)。本机模拟测试：`make -C linux/sdk clean && make -C linux/sdk CROSS_COMPILE= check`。

`ybimu_open` 以读写模式打开并返回 fd。`ybimu_read` 阻塞读取 62 字节，按顺序采集各组而非同步快照；任一组缺失会失败，设备不提供气压时可单独调用 `ybimu_get_euler` 等分组接口。欧拉角单位为度。分组读取和配置使用 [ioctl 协议](./linux/drivers/ybimu_uapi.h)。校准返回设备状态码，其他读写成功返回 0，失败返回 -1 并设置 errno。上报频率仅 UART 支持。未实现异步就绪通知。

## Python Installation Steps (安装步骤)

unzip xxx.zip

cd xxx

sudo python3 setup.py install


sudo pip3 install pyserial
sudo pip3 install smbus2
