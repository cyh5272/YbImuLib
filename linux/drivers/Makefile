ifneq ($(KBUILD_EXTMOD),)
CONFIG_YBIMU_I2C ?= $(if $(filter y m,$(CONFIG_I2C)),m,n)
CONFIG_YBIMU_UART ?= $(if $(filter y m,$(CONFIG_SERIAL_DEV_BUS)),m,n)
ifneq ($(filter m,$(CONFIG_YBIMU_I2C) $(CONFIG_YBIMU_UART)),)
obj-m += ybimu_core.o
endif
else
obj-$(CONFIG_YBIMU_CORE) += ybimu_core.o
endif
obj-$(CONFIG_YBIMU_I2C) += ybimu_i2c.o
obj-$(CONFIG_YBIMU_UART) += ybimu_uart.o
