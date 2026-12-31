#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DRIVER_DIR="$ROOT_DIR/linux/drivers"
KERNEL_RELEASE="${KERNEL_RELEASE:-$(uname -r)}"
KERNEL_BUILD="${KERNEL_BUILD:-/lib/modules/$KERNEL_RELEASE/build}"
OUTPUT_DIR="${OUTPUT_DIR:-$ROOT_DIR/build/kernel-modules/$KERNEL_RELEASE}"
YBIMU_BUS="${YBIMU_BUS:-i2c}"

case "$YBIMU_BUS" in
    i2c)
        I2C_CONFIG=m
        UART_CONFIG=n
        BUS_MODULE=ybimu_i2c.ko
        ;;
    uart)
        I2C_CONFIG=n
        UART_CONFIG=m
        BUS_MODULE=ybimu_uart.ko
        ;;
    both)
        I2C_CONFIG=m
        UART_CONFIG=m
        BUS_MODULE=
        ;;
    *)
        printf 'YBIMU_BUS must be i2c, uart, or both\n' >&2
        exit 2
        ;;
esac

if [[ ! -d "$KERNEL_BUILD" ]]; then
    printf 'Kernel build directory does not exist: %s\n' "$KERNEL_BUILD" >&2
    exit 1
fi

make -C "$KERNEL_BUILD" \
    M="$DRIVER_DIR" \
    CONFIG_YBIMU_I2C="$I2C_CONFIG" \
    CONFIG_YBIMU_UART="$UART_CONFIG" \
    clean modules

rm -rf "$OUTPUT_DIR"
mkdir -p "$OUTPUT_DIR"
install -m 0644 "$DRIVER_DIR/ybimu_core.ko" "$OUTPUT_DIR/"

if [[ "$YBIMU_BUS" == both ]]; then
    install -m 0644 "$DRIVER_DIR/ybimu_i2c.ko" "$OUTPUT_DIR/"
    install -m 0644 "$DRIVER_DIR/ybimu_uart.ko" "$OUTPUT_DIR/"
else
    install -m 0644 "$DRIVER_DIR/$BUS_MODULE" "$OUTPUT_DIR/"
fi

{
    printf 'kernel_release=%s\n' "$KERNEL_RELEASE"
    printf 'kernel_build=%s\n' "$KERNEL_BUILD"
    printf 'bus=%s\n' "$YBIMU_BUS"
    printf 'built_at=%s\n' "$(date --iso-8601=seconds)"
} >"$OUTPUT_DIR/build-info.txt"

for module in "$OUTPUT_DIR"/*.ko; do
    modinfo "$module" >"$module.modinfo"
done

make -C "$KERNEL_BUILD" M="$DRIVER_DIR" clean

printf 'Modules written to: %s\n' "$OUTPUT_DIR"
find "$OUTPUT_DIR" -maxdepth 1 -type f -printf '%f\n' | sort
