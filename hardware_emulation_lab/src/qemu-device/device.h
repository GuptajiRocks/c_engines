#ifndef PCIE_DEVICE_H
#define PCIE_DEVICE_H

#include <stdint.h>
#include <stddef.h>

/* PCIe Configuration Space Registers (Standard) */
#define PCI_CONFIG_SPACE_SIZE 256

/* PCI Header Registers */
#define PCI_VENDOR_ID         0x00
#define PCI_DEVICE_ID         0x02
#define PCI_COMMAND           0x04
#define PCI_STATUS            0x06
#define PCI_CLASS_CODE        0x08
#define PCI_CACHE_LINE_SIZE   0x0C
#define PCI_LATENCY_TIMER     0x0D
#define PCI_HEADER_TYPE       0x0E
#define PCI_BAR0              0x10
#define PCI_BAR1              0x14
#define PCI_BAR2              0x18
#define PCI_SUBSYSTEM_VID     0x2C
#define PCI_SUBSYSTEM_ID      0x2E
#define PCI_CAPABILITIES_PTR  0x34
#define PCI_INTERRUPT_LINE    0x3C
#define PCI_INTERRUPT_PIN     0x3D

/* Command Register Bits */
#define PCI_CMD_IO_ENABLE          0x0001
#define PCI_CMD_MEMORY_ENABLE      0x0002
#define PCI_CMD_BUS_MASTER         0x0004
#define PCI_CMD_SPECIAL_CYCLE      0x0008
#define PCI_CMD_MEM_WRITE_INVALIDATE 0x0010
#define PCI_CMD_VGA_PALETTE_SNOOP  0x0020
#define PCI_CMD_PARITY_ERROR       0x0040
#define PCI_CMD_WAIT_CYCLE         0x0080
#define PCI_CMD_SERR_ENABLE        0x0100
#define PCI_CMD_FAST_B2B           0x0200

/* Status Register Bits */
#define PCI_STATUS_INTERRUPT_STATUS 0x0008
#define PCI_STATUS_CAPABILITIES_LIST 0x0010
#define PCI_STATUS_66MHZ            0x0020
#define PCI_STATUS_FAST_B2B         0x0080
#define PCI_STATUS_MASTER_ABORT     0x0100
#define PCI_STATUS_TARGET_ABORT     0x0200
#define PCI_STATUS_SIGNALED_TARGET_ABORT 0x0800
#define PCI_STATUS_SIGNALED_SERR    0x4000
#define PCI_STATUS_DETECTED_PARITY  0x8000

/* BAR (Base Address Register) Types */
#define BAR_TYPE_MEMORY 0
#define BAR_TYPE_IO     1

/* Device Structure */
typedef struct {
    /* Configuration Space (256 bytes) */
    uint8_t config_space[PCI_CONFIG_SPACE_SIZE];
    
    /* Device State */
    uint32_t vendor_id;
    uint32_t device_id;
    uint16_t command;
    uint16_t status;
    
    /* Base Address Registers */
    uint32_t bars[6];
    uint32_t bar_sizes[6];
    
    /* Device Memory */
    uint8_t *device_memory;
    size_t memory_size;
    
    /* Interrupt State */
    uint8_t interrupt_pin;
    uint8_t interrupt_line;
    
    /* Link State */
    uint8_t link_speed;  /* 1=Gen1 (2.5GT/s), 2=Gen2 (5GT/s), etc */
    uint8_t link_width;  /* x1, x4, x8, x16 */
    uint8_t link_state;  /* 0=Down, 1=Up */
} pcie_device_t;

/* Function Prototypes */

/**
 * Initialize a PCIe device
 * @param vendor_id: PCI vendor ID
 * @param device_id: PCI device ID
 * @param memory_size: Size of device memory
 * @return: Pointer to device struct, or NULL on error
 */
pcie_device_t* pcie_device_create(uint16_t vendor_id, uint16_t device_id, size_t memory_size);

/**
 * Free PCIe device resources
 * @param dev: Device pointer
 */
void pcie_device_destroy(pcie_device_t *dev);

/**
 * Read from PCIe configuration space
 * @param dev: Device pointer
 * @param offset: Offset in config space (0-255)
 * @param size: Number of bytes to read (1, 2, or 4)
 * @return: Value read
 */
uint32_t pcie_config_read(pcie_device_t *dev, uint32_t offset, size_t size);

/**
 * Write to PCIe configuration space
 * @param dev: Device pointer
 * @param offset: Offset in config space (0-255)
 * @param value: Value to write
 * @param size: Number of bytes to write (1, 2, or 4)
 */
void pcie_config_write(pcie_device_t *dev, uint32_t offset, uint32_t value, size_t size);

/**
 * Read from device memory (through BAR)
 * @param dev: Device pointer
 * @param offset: Offset in device memory
 * @param size: Number of bytes to read (1, 2, or 4)
 * @return: Value read
 */
uint32_t pcie_device_read(pcie_device_t *dev, uint32_t offset, size_t size);

/**
 * Write to device memory (through BAR)
 * @param dev: Device pointer
 * @param offset: Offset in device memory
 * @param value: Value to write
 * @param size: Number of bytes to write (1, 2, or 4)
 */
void pcie_device_write(pcie_device_t *dev, uint32_t offset, uint32_t value, size_t size);

/**
 * Set BAR (Base Address Register)
 * @param dev: Device pointer
 * @param bar_index: BAR index (0-5)
 * @param address: Physical address
 * @param size: Size of BAR
 * @param type: BAR type (BAR_TYPE_MEMORY or BAR_TYPE_IO)
 */
void pcie_set_bar(pcie_device_t *dev, int bar_index, uint32_t address, uint32_t size, int type);

/**
 * Perform PCIe hot reset
 * @param dev: Device pointer
 */
void pcie_hot_reset(pcie_device_t *dev);

/**
 * Get device link state
 * @param dev: Device pointer
 * @return: 1 if link is up, 0 if down
 */
int pcie_link_up(pcie_device_t *dev);

/**
 * Trigger PCIe link state change
 * @param dev: Device pointer
 * @param up: 1 to bring link up, 0 to bring down
 */
void pcie_set_link_state(pcie_device_t *dev, int up);

/**
 * Get device info for debugging
 * @param dev: Device pointer
 */
void pcie_device_info(pcie_device_t *dev);

#endif /* PCIE_DEVICE_H */
