# YB IMU 当前系统内核编译、安装与测试

本文说明如何将 YB IMU 驱动编译为当前正在运行的 Linux 内核的外部模块（`.ko`），并进行临时加载、持久安装和设备测试。外部模块方式不会替换当前内核镜像，风险低于重新编译并安装整个内核。

## 1. 当前环境与适用范围

先确认系统和内核：

```bash
uname -m
uname -r
readlink -f "/lib/modules/$(uname -r)/build"
```

构建目录必须存在：

```bash
test -d "/lib/modules/$(uname -r)/build"
```

Ubuntu/Debian 缺少当前内核头文件时安装：

```bash
sudo -A apt update
sudo -A apt install "linux-headers-$(uname -r)" build-essential
```

本项目已在以下本机环境完成编译验证：

- 架构：`x86_64`
- 内核：`6.8.0-90-generic`
- 构建目录：`/usr/src/linux-headers-6.8.0-90-generic`

这只能证明模块可针对该内核成功构建。实际探测 YB IMU 还需要硬件、I²C/UART 控制器以及描述设备的固件节点。Rockchip 等 ARM 板通常使用设备树；普通 x86 PC 通常没有本项目所需的设备树节点，因此模块可以加载，但不会自动发现设备。

## 2. 编译前检查

检查内核是否启用了所需功能：

```bash
grep '^CONFIG_MODULES=' "/boot/config-$(uname -r)"
grep '^CONFIG_I2C=' "/boot/config-$(uname -r)"
grep -E '^CONFIG_SERIAL_DEV_(BUS|CTRL_TTY)=' "/boot/config-$(uname -r)"
```

- I²C 驱动需要 `CONFIG_MODULES=y` 和 `CONFIG_I2C=y` 或 `m`。
- UART 驱动需要 `CONFIG_MODULES=y`、`CONFIG_SERIAL_DEV_BUS=y` 或 `m`，并需要相应串口控制器支持 serdev。

## 3. 编译当前内核的模块

推荐使用项目提供的脚本，将最终产物集中保存到独立的 `build/kernel-modules/<内核版本>/` 目录，并自动清理驱动源码目录中的中间文件：

```bash
cd /home/zj/YbImuLib
YBIMU_BUS=i2c ./linux/build_current_kernel_modules.sh
```

`YBIMU_BUS` 可设置为 `i2c`、`uart` 或 `both`。输出目录也可指定：

```bash
OUTPUT_DIR=/tmp/ybimu-modules YBIMU_BUS=both \
    ./linux/build_current_kernel_modules.sh
```

默认输出包括 `.ko`、对应的 `.modinfo` 以及 `build-info.txt`。`build/` 已由项目忽略，不会误提交编译产物。

以下为脚本内部对应的手工编译方法。在项目根目录执行。不要直接进入 `linux/drivers` 运行普通 `make`；其中的 Makefile 是由内核 Kbuild 调用的。手工方法会暂时在 `linux/drivers` 中产生中间文件。

### 3.1 I²C 版本

```bash
cd /home/zj/YbImuLib

make -C "/lib/modules/$(uname -r)/build" \
    M="$PWD/linux/drivers" \
    CONFIG_YBIMU_I2C=m \
    CONFIG_YBIMU_UART=n \
    clean modules
```

应生成：

```text
linux/drivers/ybimu_core.ko
linux/drivers/ybimu_i2c.ko
```

### 3.2 UART 版本

```bash
cd /home/zj/YbImuLib

make -C "/lib/modules/$(uname -r)/build" \
    M="$PWD/linux/drivers" \
    CONFIG_YBIMU_I2C=n \
    CONFIG_YBIMU_UART=m \
    clean modules
```

应生成 `ybimu_core.ko` 和 `ybimu_uart.ko`。

### 3.3 同时编译两种总线

```bash
cd /home/zj/YbImuLib

make -C "/lib/modules/$(uname -r)/build" \
    M="$PWD/linux/drivers" \
    CONFIG_YBIMU_I2C=m \
    CONFIG_YBIMU_UART=m \
    clean modules
```

## 4. 验证编译结果

检查文件和 ELF 架构：

```bash
find linux/drivers -maxdepth 1 -name '*.ko' -print
file linux/drivers/ybimu_core.ko linux/drivers/ybimu_i2c.ko
```

检查模块对应的内核版本：

```bash
uname -r
modinfo -F vermagic linux/drivers/ybimu_core.ko
modinfo -F vermagic linux/drivers/ybimu_i2c.ko
```

`vermagic` 的开头应与 `uname -r` 完全一致。检查依赖和未解析符号：

```bash
modinfo linux/drivers/ybimu_core.ko
modinfo linux/drivers/ybimu_i2c.ko
nm -u linux/drivers/ybimu_core.ko
nm -u linux/drivers/ybimu_i2c.ko
```

内核模块存在由内核提供的未定义符号是正常的；最终应以 Kbuild 的 `MODPOST` 是否成功以及加载结果为准。

如果编译器提示名称不同，但编译器版本一致，通常只是命令名称差异。若主版本不同，应优先使用内核构建时使用的编译器。

## 5. 临时加载测试

先临时加载，确认没有问题后再持久安装。加载核心模块后再加载总线模块：

```bash
cd /home/zj/YbImuLib
sudo -A insmod linux/drivers/ybimu_core.ko
sudo -A insmod linux/drivers/ybimu_i2c.ko
```

UART 使用：

```bash
sudo -A insmod linux/drivers/ybimu_core.ko
sudo -A insmod linux/drivers/ybimu_uart.ko
```

检查模块和内核日志：

```bash
lsmod | grep '^ybimu'
sudo -A dmesg --ctime | tail -n 100
```

如果启用了 UEFI Secure Boot，未签名模块可能报 `Key was rejected by service`。此时应按照发行版流程使用 MOK 签名模块，不建议通过关闭安全机制绕过。

卸载时顺序相反：

```bash
sudo -A rmmod ybimu_i2c
sudo -A rmmod ybimu_core
```

UART 则先卸载 `ybimu_uart`。

## 6. 让驱动匹配实际设备

仅加载模块不会凭空创建设备。设备树必须包含与驱动一致的 `compatible`。

I²C 示例：

```dts
&i2c3 {
    status = "okay";

    imu@23 {
        compatible = "yahboom,ybimu-i2c";
        reg = <0x23>;
    };
};
```

UART 示例：

```dts
&uart5 {
    status = "okay";

    imu {
        compatible = "yahboom,ybimu-uart";
    };
};
```

总线编号、引脚复用和控制器标签必须根据开发板原理图及 BSP 修改。UART 必须由 serdev 独占，不能同时作为控制台。修改 DTS/DTSI 后需要重新编译并部署板级 DTB，再重启确认 Bootloader 实际加载了新 DTB。

运行后可检查节点：

```bash
find /proc/device-tree -name compatible -exec grep -aH 'yahboom,ybimu' {} + 2>/dev/null
find /sys/bus/i2c/devices -maxdepth 2 -type d -name ybimu 2>/dev/null
find /sys/bus/serial/devices -maxdepth 3 -type d -name ybimu 2>/dev/null
ls -l /dev/ybimu* 2>/dev/null
```

I²C 地址应为 `0x23`。如果已知总线编号，也可先检查硬件响应；扫描总线可能影响同一总线上的其他器件，应谨慎执行：

```bash
sudo -A i2cdetect -y 3
```

## 7. 编译和运行用户态测试程序

```bash
cd /home/zj/YbImuLib
make -C linux/sdk clean
make -C linux/sdk CROSS_COMPILE=
```

设备绑定成功后测试字符设备：

```bash
sudo -A ./build/sdk/test_imu /dev/ybimu0
```

检查 sysfs：

```bash
D="$(find /sys/devices -type d -name ybimu | head -n 1)"
printf 'sysfs=%s\n' "$D"
cat "$D/version"
./linux/examples/read_imu "$D"
```

成功标准：

1. `lsmod` 显示核心和所选总线模块。
2. 内核日志没有 probe、I/O 或超时错误。
3. `/dev/ybimu0` 已创建。
4. sysfs 的 `version` 可读。
5. `test_imu` 或 `read_imu` 能读到合理且随姿态变化的数据。

## 8. 持久安装模块

临时加载和硬件测试通过后再安装：

```bash
cd /home/zj/YbImuLib
KREL="$(uname -r)"
DEST="/lib/modules/$KREL/extra/ybimu"

sudo -A install -d "$DEST"
sudo -A install -m 0644 linux/drivers/ybimu_core.ko "$DEST/"
sudo -A install -m 0644 linux/drivers/ybimu_i2c.ko "$DEST/"
sudo -A depmod -a "$KREL"
```

UART 部署时将 `ybimu_i2c.ko` 替换为 `ybimu_uart.ko`。随后可按依赖自动加载：

```bash
sudo -A modprobe ybimu_i2c
```

需要开机自动加载时：

```bash
printf '%s\n' ybimu_i2c | sudo -A tee /etc/modules-load.d/ybimu.conf >/dev/null
```

设备树匹配通常也会触发模块自动加载，因此已有正确 DTB 时不一定需要 `modules-load.d`。

## 9. 卸载与回滚

```bash
sudo -A modprobe -r ybimu_i2c
sudo -A rm -f /etc/modules-load.d/ybimu.conf
sudo -A rm -rf "/lib/modules/$(uname -r)/extra/ybimu"
sudo -A depmod -a "$(uname -r)"
```

如果部署过新 DTB，还应恢复原 DTB 或恢复 Bootloader 配置并重启。操作前应备份正在使用的 DTB，并保留串口、恢复分区或旧内核启动项等恢复手段。

## 10. 与“重新编译整个内核”的区别

上述步骤只针对当前内核编译和安装外部模块，不会生成或替换 `vmlinuz`/`Image`。如果要求驱动内置为 `CONFIG_YBIMU_I2C=y` 或 `CONFIG_YBIMU_UART=y`，必须将驱动目录集成到完整内核源码，配置内核，并构建 `Image` 和 `dtbs`。安装完整内核及修改 Bootloader 风险更高，具体命令依赖发行版或开发板 BSP，不能仅靠当前系统的 headers 包完成。
