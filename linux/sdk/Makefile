CC = $(CROSS_COMPILE)gcc
AR = $(CROSS_COMPILE)ar
CPPFLAGS += -Iinclude
CFLAGS ?= -O2 -Wall -Wextra
.PHONY: all clean check
all: libybimu.so libybimu.a test_imu calibration

ybimu.o: src/ybimu.c include/ybimu.h ../drivers/ybimu_uapi.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -c $< -o $@
libybimu.so: ybimu.o
	$(CC) $(LDFLAGS) -shared $< -o $@
libybimu.a: ybimu.o
	$(AR) rcs $@ $<
test_imu calibration: %: ../examples/%.c libybimu.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) $^ -o $@
check: tests/test_sdk.c libybimu.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) $^ -o test_sdk
	./test_sdk
clean:
	rm -f ybimu.o libybimu.so libybimu.a test_imu calibration test_sdk
