CC = $(CROSS_COMPILE)gcc
AR = $(CROSS_COMPILE)ar
CPPFLAGS += -Iinclude
CFLAGS ?= -O2 -Wall -Wextra
OUTPUT_DIR ?= ../../build/sdk

YBIMU_OBJ := $(OUTPUT_DIR)/ybimu.o
STATIC_LIB := $(OUTPUT_DIR)/libybimu.a
SHARED_LIB := $(OUTPUT_DIR)/libybimu.so
TEST_IMU := $(OUTPUT_DIR)/test_imu
CALIBRATION := $(OUTPUT_DIR)/calibration
TEST_SDK := $(OUTPUT_DIR)/test_sdk

.PHONY: all clean check
all: $(SHARED_LIB) $(STATIC_LIB) $(TEST_IMU) $(CALIBRATION)

$(OUTPUT_DIR):
	mkdir -p $@

$(YBIMU_OBJ): src/ybimu.c include/ybimu.h ../drivers/ybimu_uapi.h | $(OUTPUT_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -c $< -o $@
$(SHARED_LIB): $(YBIMU_OBJ)
	$(CC) $(LDFLAGS) -shared $< -o $@
$(STATIC_LIB): $(YBIMU_OBJ)
	$(AR) rcs $@ $<
$(TEST_IMU): ../examples/test_imu.c $(STATIC_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) $^ -o $@
$(CALIBRATION): ../examples/calibration.c $(STATIC_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) $^ -o $@
check: $(TEST_SDK)
	$(TEST_SDK)
$(TEST_SDK): tests/test_sdk.c $(STATIC_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) $^ -o $@
clean:
	rm -f $(YBIMU_OBJ) $(SHARED_LIB) $(STATIC_LIB) $(TEST_IMU) $(CALIBRATION) $(TEST_SDK)
	-rmdir $(OUTPUT_DIR) 2>/dev/null
