# PCIe Basics - Learning Guide

## What We've Built in Phase 1

A minimal PCIe device simulator that understands:

### 1. **PCI Configuration Space (256 bytes)**
- Vendor/Device IDs (read-only by device driver)
- Command register (enables I/O, memory, bus mastering)
- Status register (capabilities, errors)
- Base Address Registers (BARs) - tell driver where device memory is
- Interrupt configuration

### 2. **Device Memory Access**
- BAR-based memory-mapped I/O
- Access permissions tied to command register
- Variable-size reads (1, 2, 4 bytes)

### 3. **Link State Management**
- Link Up/Down simulation
- Link speed tracking (Gen1-Gen5 ready)
- Link width (x1, x4, x8, x16)

### 4. **Hot Reset**
- Device state reset while preserving IDs
- Memory wipe on reset

## Key PCIe Concepts

### PCI Vendor ID (0x00-0x01)
- Identifies the device manufacturer
- Allocated by PCI SIG
- Read-only

### PCI Device ID (0x02-0x03)
- Identifies the specific device model
- Allocated by vendor
- Read-only

### Command Register (0x04-0x05)

### Base Address Registers (0x10-0x27)
- Tell the driver where to find the device
- 6 possible BARs (for memory or I/O)
- Memory type: bits [2:1] = 00 (32-bit) or 04 (64-bit)
- I/O type: bit [0] = 1

## Next Steps (Phase 2)

- Protocol Packet generation (TLPs)
- AXI/AMBA transaction simulation
- CXL link-layer support

## Debugging Tips

```bash
# Run under GDB
./scripts/debug.sh

# Set breakpoint at device creation
(gdb) break pcie_device_create

# Run tests
(gdb) run

# Print device state
(gdb) print *dev

# Continue execution
(gdb) continue

## 🎯 Quick Start Summary

```bash
# 1. Create project structure
mkdir -p hardware-emulation-lab && cd hardware-emulation-lab

# 2. Copy all files created above into respective directories

# 3. Build
make all

# 4. Run tests
make run-tests

# 5. Debug
./scripts/debug.sh
