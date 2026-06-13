# Root Makefile for Hardware Emulation Lab
.PHONY: all clean build-device test run-tests debug help

CC = gcc
CFLAGS = -Wall -Wextra -g -O0 -fPIC
LDFLAGS = -shared

# Directories
SRC_DIR = src
BUILD_DIR = build
TEST_DIR = tests

# Targets
DEVICE_SO = $(BUILD_DIR)/libpcie_device.so

all: device tests

device: $(DEVICE_SO)

$(DEVICE_SO): $(SRC_DIR)/qemu-device/device.c $(SRC_DIR)/qemu-device/device.h
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -fPIC -shared -o $@ $< $(LDFLAGS)
	@echo "[✓] Built PCIe device plugin: $@"

tests: $(BUILD_DIR)/test_pcie
	@echo "[✓] Built PCIe tests"

$(BUILD_DIR)/test_pcie: $(TEST_DIR)/test_pcie.c $(SRC_DIR)/qemu-device/device.c $(SRC_DIR)/qemu-device/device.h
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -o $@ $(TEST_DIR)/test_pcie.c $(SRC_DIR)/qemu-device/device.c
	@echo "[✓] Built test executable: $@"

run-tests: tests
	@echo "[*] Running PCIe tests..."
	./$(BUILD_DIR)/test_pcie

debug: tests
	@echo "[*] Starting GDB session..."
	gdb -tui ./$(BUILD_DIR)/test_pcie

clean:
	rm -rf $(BUILD_DIR)
	@echo "[✓] Cleaned build artifacts"

help:
	@echo "Hardware Emulation Lab - Phase 1"
	@echo ""
	@echo "Available targets:"
	@echo "  make device          - Build PCIe device plugin"
	@echo "  make tests           - Build unit tests"
	@echo "  make run-tests       - Run tests with output"
	@echo "  make debug           - Run tests under GDB"
	@echo "  make clean           - Remove build artifacts"
	@echo "  make help            - Show this help message"
