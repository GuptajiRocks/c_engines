#include "device.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

/* Create and initialize a PCIe device */
pcie_device_t* pcie_device_create(uint16_t vendor_id, uint16_t device_id, size_t memory_size)
{
    pcie_device_t *dev = malloc(sizeof(pcie_device_t));
    if (!dev) {
        fprintf(stderr, "[ERROR] Failed to allocate device structure\n");
        return NULL;
    }

    /* Allocate device memory */
    dev->device_memory = malloc(memory_size);
    if (!dev->device_memory) {
        fprintf(stderr, "[ERROR] Failed to allocate device memory\n");
        free(dev);
        return NULL;
    }

    /* Initialize configuration space to zeros */
    memset(dev->config_space, 0, PCI_CONFIG_SPACE_SIZE);
    memset(dev->device_memory, 0, memory_size);

    /* Set device identifiers */
    dev->vendor_id = vendor_id;
    dev->device_id = device_id;
    dev->memory_size = memory_size;

    /* Initialize standard PCI header */
    /* Vendor ID (offset 0x00) */
    dev->config_space[0x00] = vendor_id & 0xFF;
    dev->config_space[0x01] = (vendor_id >> 8) & 0xFF;

    /* Device ID (offset 0x02) */
    dev->config_space[0x02] = device_id & 0xFF;
    dev->config_space[0x03] = (device_id >> 8) & 0xFF;

    /* Command register (offset 0x04) - initially disabled */
    dev->command = 0;
    dev->config_space[0x04] = 0x00;
    dev->config_space[0x05] = 0x00;

    /* Status register (offset 0x06) - mark capabilities list present */
    dev->status = PCI_STATUS_CAPABILITIES_LIST;
    dev->config_space[0x06] = dev->status & 0xFF;
    dev->config_space[0x07] = (dev->status >> 8) & 0xFF;

    /* Revision ID (offset 0x08) */
    dev->config_space[0x08] = 0x01;

    /* Class Code (offset 0x09-0x0B): Simple device (0x00FFFF) */
    dev->config_space[0x09] = 0xFF; /* Subclass */
    dev->config_space[0x0A] = 0xFF; /* Base class */
    dev->config_space[0x0B] = 0x00; /* Class code */

    /* Cache Line Size (offset 0x0C) - 64 bytes */
    dev->config_space[0x0C] = 0x10;

    /* Latency Timer (offset 0x0D) - 64 */
    dev->config_space[0x0D] = 0x40;

    /* Header Type (offset 0x0E) - Type 0 (endpoint) */
    dev->config_space[0x0E] = 0x00;

    /* BIST (offset 0x0F) - no BIST support */
    dev->config_space[0x0F] = 0x00;

    /* Initialize BARs */
    for (int i = 0; i < 6; i++) {
        dev->bars[i] = 0;
        dev->bar_sizes[i] = 0;
    }

    /* Set BAR0 size to memory_size */
    dev->bar_sizes[0] = memory_size;

    /* Subsystem Vendor ID (offset 0x2C) - same as vendor ID */
    dev->config_space[0x2C] = vendor_id & 0xFF;
    dev->config_space[0x2D] = (vendor_id >> 8) & 0xFF;

    /* Subsystem Device ID (offset 0x2E) - same as device ID */
    dev->config_space[0x2E] = device_id & 0xFF;
    dev->config_space[0x2F] = (device_id >> 8) & 0xFF;

    /* Capabilities Pointer (offset 0x34) - at offset 0x40 */
    dev->config_space[0x34] = 0x40;

    /* Interrupt Line (offset 0x3C) - default to 0 */
    dev->interrupt_line = 0;
    dev->config_space[0x3C] = 0x00;

    /* Interrupt Pin (offset 0x3D) - INTA */
    dev->interrupt_pin = 1;
    dev->config_space[0x3D] = 0x01;

    /* Link state */
    dev->link_speed = 1; /* Gen1 */
    dev->link_width = 1; /* x1 */
    dev->link_state = 0; /* Down initially */

    printf("[INFO] PCIe Device created: VendorID=0x%04X DeviceID=0x%04X\n", vendor_id, device_id);

    return dev;
}

/* Destroy PCIe device */
void pcie_device_destroy(pcie_device_t *dev)
{
    if (!dev) return;

    if (dev->device_memory) {
        free(dev->device_memory);
    }
    free(dev);

    printf("[INFO] PCIe Device destroyed\n");
}

/* Read from configuration space */
uint32_t pcie_config_read(pcie_device_t *dev, uint32_t offset, size_t size)
{
    assert(dev != NULL);
    assert(offset + size <= PCI_CONFIG_SPACE_SIZE);

    uint32_t value = 0;

    switch (size) {
        case 1:
            value = dev->config_space[offset];
            break;
        case 2:
            value = dev->config_space[offset] |
                   (dev->config_space[offset + 1] << 8);
            break;
        case 4:
            value = dev->config_space[offset] |
                   (dev->config_space[offset + 1] << 8) |
                   (dev->config_space[offset + 2] << 16) |
                   (dev->config_space[offset + 3] << 24);
            break;
        default:
            fprintf(stderr, "[ERROR] Invalid read size: %zu\n", size);
            return 0;
    }

    return value;
}

/* Write to configuration space */
void pcie_config_write(pcie_device_t *dev, uint32_t offset, uint32_t value, size_t size)
{
    assert(dev != NULL);
    assert(offset + size <= PCI_CONFIG_SPACE_SIZE);

    /* Some registers are read-only */
    if (offset >= 0x00 && offset < 0x04) {
        printf("[WARN] Attempt to write read-only register at offset 0x%02X\n", offset);
        return;
    }

    switch (size) {
        case 1:
            dev->config_space[offset] = value & 0xFF;
            break;
        case 2:
            dev->config_space[offset] = value & 0xFF;
            dev->config_space[offset + 1] = (value >> 8) & 0xFF;
            break;
        case 4:
            dev->config_space[offset] = value & 0xFF;
            dev->config_space[offset + 1] = (value >> 8) & 0xFF;
            dev->config_space[offset + 2] = (value >> 16) & 0xFF;
            dev->config_space[offset + 3] = (value >> 24) & 0xFF;
            break;
        default:
            fprintf(stderr, "[ERROR] Invalid write size: %zu\n", size);
            return;
    }

    /* Handle special registers */
    if (offset == PCI_COMMAND || offset == PCI_COMMAND + 1) {
        dev->command = pcie_config_read(dev, PCI_COMMAND, 2);
        printf("[DEBUG] Command register updated: 0x%04X\n", dev->command);
    }
}

/* Read from device memory */
uint32_t pcie_device_read(pcie_device_t *dev, uint32_t offset, size_t size)
{
    assert(dev != NULL);
    assert(offset + size <= dev->memory_size);

    if (!(dev->command & PCI_CMD_MEMORY_ENABLE)) {
        printf("[WARN] Memory access attempted but memory access not enabled\n");
        return 0;
    }

    uint32_t value = 0;

    switch (size) {
        case 1:
            value = dev->device_memory[offset];
            break;
        case 2:
            value = dev->device_memory[offset] |
                   (dev->device_memory[offset + 1] << 8);
            break;
        case 4:
            value = dev->device_memory[offset] |
                   (dev->device_memory[offset + 1] << 8) |
                   (dev->device_memory[offset + 2] << 16) |
                   (dev->device_memory[offset + 3] << 24);
            break;
        default:
            fprintf(stderr, "[ERROR] Invalid read size: %zu\n", size);
            return 0;
    }

    return value;
}

/* Write to device memory */
void pcie_device_write(pcie_device_t *dev, uint32_t offset, uint32_t value, size_t size)
{
    assert(dev != NULL);
    assert(offset + size <= dev->memory_size);

    if (!(dev->command & PCI_CMD_MEMORY_ENABLE)) {
        printf("[WARN] Memory access attempted but memory access not enabled\n");
        return;
    }

    switch (size) {
        case 1:
            dev->device_memory[offset] = value & 0xFF;
            break;
        case 2:
            dev->device_memory[offset] = value & 0xFF;
            dev->device_memory[offset + 1] = (value >> 8) & 0xFF;
            break;
        case 4:
            dev->device_memory[offset] = value & 0xFF;
            dev->device_memory[offset + 1] = (value >> 8) & 0xFF;
            dev->device_memory[offset + 2] = (value >> 16) & 0xFF;
            dev->device_memory[offset + 3] = (value >> 24) & 0xFF;
            break;
        default:
            fprintf(stderr, "[ERROR] Invalid write size: %zu\n", size);
            return;
    }
}

/* Set Base Address Register */
void pcie_set_bar(pcie_device_t *dev, int bar_index, uint32_t address, uint32_t size, int type)
{
    assert(dev != NULL);
    assert(bar_index >= 0 && bar_index < 6);

    dev->bars[bar_index] = address;
    dev->bar_sizes[bar_index] = size;

    /* Write BAR to config space */
    uint32_t bar_register = 0x10 + (bar_index * 4);
    uint32_t bar_value = address;

    if (type == BAR_TYPE_IO) {
        bar_value |= 0x01; /* Set I/O space bit */
    }

    pcie_config_write(dev, bar_register, bar_value, 4);

    printf("[INFO] BAR%d set to 0x%08X (size: 0x%08X, type: %s)\n",
           bar_index, address, size, type == BAR_TYPE_IO ? "I/O" : "Memory");
}

/* Perform hot reset */
void pcie_hot_reset(pcie_device_t *dev)
{
    assert(dev != NULL);

    printf("[INFO] Performing PCIe hot reset...\n");

    /* Reset device memory */
    memset(dev->device_memory, 0, dev->memory_size);

    /* Reset device state */
    dev->command = 0;
    dev->status = PCI_STATUS_CAPABILITIES_LIST;
    dev->link_state = 0;

    /* Reinitialize config space with defaults (except IDs) */
    uint16_t vendor_id = dev->vendor_id;
    uint16_t device_id = dev->device_id;

    memset(dev->config_space, 0, PCI_CONFIG_SPACE_SIZE);

    /* Restore vendor and device IDs */
    dev->config_space[0x00] = vendor_id & 0xFF;
    dev->config_space[0x01] = (vendor_id >> 8) & 0xFF;
    dev->config_space[0x02] = device_id & 0xFF;
    dev->config_space[0x03] = (device_id >> 8) & 0xFF;

    /* Restore status */
    dev->config_space[0x06] = dev->status & 0xFF;
    dev->config_space[0x07] = (dev->status >> 8) & 0xFF;

    printf("[INFO] Hot reset complete\n");
}

/* Check if link is up */
int pcie_link_up(pcie_device_t *dev)
{
    assert(dev != NULL);
    return dev->link_state;
}

/* Set link state */
void pcie_set_link_state(pcie_device_t *dev, int up)
{
    assert(dev != NULL);

    dev->link_state = up ? 1 : 0;

    if (up) {
        printf("[INFO] PCIe link brought UP (Gen%d x%d)\n", dev->link_speed, dev->link_width);
    } else {
        printf("[INFO] PCIe link brought DOWN\n");
    }
}

/* Print device information */
void pcie_device_info(pcie_device_t *dev)
{
    assert(dev != NULL);

    printf("\n=== PCIe Device Information ===\n");
    printf("Vendor ID:           0x%04X\n", dev->vendor_id);
    printf("Device ID:           0x%04X\n", dev->device_id);
    printf("Command:             0x%04X\n", dev->command);
    printf("  - I/O Enable:      %s\n", dev->command & PCI_CMD_IO_ENABLE ? "Yes" : "No");
    printf("  - Memory Enable:   %s\n", dev->command & PCI_CMD_MEMORY_ENABLE ? "Yes" : "No");
    printf("  - Bus Master:      %s\n", dev->command & PCI_CMD_BUS_MASTER ? "Yes" : "No");
    printf("Status:              0x%04X\n", dev->status);
    printf("Interrupt Line:      %u\n", dev->interrupt_line);
    printf("Interrupt Pin:       %u\n", dev->interrupt_pin);
    printf("Link State:          %s\n", dev->link_state ? "UP" : "DOWN");
    printf("Link Speed:          Gen%d\n", dev->link_speed);
    printf("Link Width:          x%d\n", dev->link_width);
    printf("Device Memory Size:  0x%zX bytes\n", dev->memory_size);

    printf("\nBase Address Registers:\n");
    for (int i = 0; i < 6; i++) {
        if (dev->bar_sizes[i] > 0) {
            printf("  BAR%d: 0x%08X (size: 0x%08X)\n", i, dev->bars[i], dev->bar_sizes[i]);
        }
    }

    printf("================================\n\n");
}
