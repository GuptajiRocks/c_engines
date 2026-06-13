#include "../src/qemu-device/device.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>

/* Color codes for output */
#define GREEN  "\x1b[32m"
#define RED    "\x1b[31m"
#define YELLOW "\x1b[33m"
#define RESET  "\x1b[0m"

int tests_passed = 0;
int tests_failed = 0;

#define TEST_ASSERT(condition, message) \
    do { \
        if (!(condition)) { \
            printf(RED "✗ FAILED: %s\n" RESET, message); \
            tests_failed++; \
            return; \
        } else { \
            printf(GREEN "✓ PASSED: %s\n" RESET, message); \
            tests_passed++; \
        } \
    } while (0)

/* Test 1: Device creation and initialization */
void test_device_creation(void)
{
    printf("\n" YELLOW "=== Test: Device Creation ===" RESET "\n");

    pcie_device_t *dev = pcie_device_create(0x1234, 0x5678, 4096);
    TEST_ASSERT(dev != NULL, "Device creation should succeed");
    TEST_ASSERT(dev->vendor_id == 0x1234, "Vendor ID should be set correctly");
    TEST_ASSERT(dev->device_id == 0x5678, "Device ID should be set correctly");
    TEST_ASSERT(dev->memory_size == 4096, "Memory size should be 4096");
    TEST_ASSERT(dev->device_memory != NULL, "Device memory should be allocated");
    TEST_ASSERT(dev->link_state == 0, "Link should be initially down");

    pcie_device_destroy(dev);
}

/* Test 2: Configuration space read/write */
void test_config_space_rw(void)
{
    printf("\n" YELLOW "=== Test: Config Space Read/Write ===" RESET "\n");

    pcie_device_t *dev = pcie_device_create(0x1234, 0x5678, 4096);

    /* Test vendor ID read (read-only) */
    uint32_t vendor_id = pcie_config_read(dev, PCI_VENDOR_ID, 2);
    TEST_ASSERT(vendor_id == 0x1234, "Vendor ID should be readable");

    /* Test device ID read (read-only) */
    uint32_t device_id = pcie_config_read(dev, PCI_DEVICE_ID, 2);
    TEST_ASSERT(device_id == 0x5678, "Device ID should be readable");

    /* Test command register write */
    pcie_config_write(dev, PCI_COMMAND, 0x0007, 2);
    uint32_t command = pcie_config_read(dev, PCI_COMMAND, 2);
    TEST_ASSERT(command == 0x0007, "Command register should be writable");

    /* Test status register read */
    uint32_t status = pcie_config_read(dev, PCI_STATUS, 2);
    TEST_ASSERT(status & PCI_STATUS_CAPABILITIES_LIST, "Status should have capabilities bit set");

    pcie_device_destroy(dev);
}

/* Test 3: Device memory access */
void test_device_memory_access(void)
{
    printf("\n" YELLOW "=== Test: Device Memory Access ===" RESET "\n");

    pcie_device_t *dev = pcie_device_create(0x1234, 0x5678, 4096);

    /* Enable memory access */
    pcie_config_write(dev, PCI_COMMAND, PCI_CMD_MEMORY_ENABLE, 2);

    /* Write to device memory */
    pcie_device_write(dev, 0x00, 0x12345678, 4);
    uint32_t value = pcie_device_read(dev, 0x00, 4);
    TEST_ASSERT(value == 0x12345678, "Device memory write/read should work");

    /* Test individual byte writes */
    pcie_device_write(dev, 0x04, 0xAB, 1);
    pcie_device_write(dev, 0x05, 0xCD, 1);
    pcie_device_write(dev, 0x06, 0xEF, 1);
    pcie_device_write(dev, 0x07, 0x01, 1);

    uint32_t multi_byte = pcie_device_read(dev, 0x04, 4);
    TEST_ASSERT(multi_byte == 0x01EFCDAB, "Multi-byte read should work");

    pcie_device_destroy(dev);
}

/* Test 4: BAR configuration */
void test_bar_configuration(void)
{
    printf("\n" YELLOW "=== Test: BAR Configuration ===" RESET "\n");

    pcie_device_t *dev = pcie_device_create(0x1234, 0x5678, 4096);

    /* Set BAR0 */
    pcie_set_bar(dev, 0, 0x80000000, 0x1000, BAR_TYPE_MEMORY);
    TEST_ASSERT(dev->bars[0] == 0x80000000, "BAR0 address should be set");
    TEST_ASSERT(dev->bar_sizes[0] == 0x1000, "BAR0 size should be set");

    /* Read BAR0 from config space */
    uint32_t bar0_value = pcie_config_read(dev, PCI_BAR0, 4);
    TEST_ASSERT(bar0_value == 0x80000000, "BAR0 should be readable from config space");

    /* Set BAR1 as I/O */
    pcie_set_bar(dev, 1, 0x1000, 0x100, BAR_TYPE_IO);
    uint32_t bar1_value = pcie_config_read(dev, PCI_BAR1, 4);
    TEST_ASSERT((bar1_value & 0x01), "BAR1 should have I/O bit set");

    pcie_device_destroy(dev);
}

/* Test 5: Link state management */
void test_link_state(void)
{
    printf("\n" YELLOW "=== Test: Link State Management ===" RESET "\n");

    pcie_device_t *dev = pcie_device_create(0x1234, 0x5678, 4096);

    /* Check initial state */
    TEST_ASSERT(pcie_link_up(dev) == 0, "Link should be initially down");

    /* Bring link up */
    pcie_set_link_state(dev, 1);
    TEST_ASSERT(pcie_link_up(dev) == 1, "Link should be up after set");

    /* Bring link down */
    pcie_set_link_state(dev, 0);
    TEST_ASSERT(pcie_link_up(dev) == 0, "Link should be down after reset");

    pcie_device_destroy(dev);
}

/* Test 6: Hot reset */
void test_hot_reset(void)
{
    printf("\n" YELLOW "=== Test: Hot Reset ===" RESET "\n");

    pcie_device_t *dev = pcie_device_create(0x1234, 0x5678, 4096);

    /* Enable memory and write data */
    pcie_config_write(dev, PCI_COMMAND, PCI_CMD_MEMORY_ENABLE, 2);
    pcie_device_write(dev, 0x00, 0xDEADBEEF, 4);
    uint32_t pre_reset = pcie_device_read(dev, 0x00, 4);
    TEST_ASSERT(pre_reset == 0xDEADBEEF, "Memory should contain written value");

    /* Perform hot reset */
    pcie_hot_reset(dev);

    /* Verify memory is cleared */
    uint32_t post_reset = pcie_device_read(dev, 0x00, 4);
    TEST_ASSERT(post_reset == 0, "Memory should be cleared after reset");

    /* Verify IDs are preserved */
    uint32_t vendor_id = pcie_config_read(dev, PCI_VENDOR_ID, 2);
    uint32_t device_id = pcie_config_read(dev, PCI_DEVICE_ID, 2);
    TEST_ASSERT(vendor_id == 0x1234, "Vendor ID should survive reset");
    TEST_ASSERT(device_id == 0x5678, "Device ID should survive reset");

    pcie_device_destroy(dev);
}

/* Test 7: Memory access permission */
void test_memory_access_permission(void)
{
    printf("\n" YELLOW "=== Test: Memory Access Permission ===" RESET "\n");

    pcie_device_t *dev = pcie_device_create(0x1234, 0x5678, 4096);

    /* Try to access memory without enabling it */
    pcie_device_write(dev, 0x00, 0x12345678, 4);
    uint32_t value = pcie_device_read(dev, 0x00, 4);
    TEST_ASSERT(value == 0, "Should not be able to read before memory is enabled");

    /* Enable memory and try again */
    pcie_config_write(dev, PCI_COMMAND, PCI_CMD_MEMORY_ENABLE, 2);
    pcie_device_write(dev, 0x00, 0x87654321, 4);
    value = pcie_device_read(dev, 0x00, 4);
    TEST_ASSERT(value == 0x87654321, "Should be able to read after memory is enabled");

    pcie_device_destroy(dev);
}

/* Test 8: Interrupt configuration */
void test_interrupt_config(void)
{
    printf("\n" YELLOW "=== Test: Interrupt Configuration ===" RESET "\n");

    pcie_device_t *dev = pcie_device_create(0x1234, 0x5678, 4096);

    /* Read interrupt pin */
    uint32_t int_pin = pcie_config_read(dev, PCI_INTERRUPT_PIN, 1);
    TEST_ASSERT(int_pin == 1, "Interrupt pin should be INTA");

    /* Write interrupt line */
    pcie_config_write(dev, PCI_INTERRUPT_LINE, 10, 1);
    uint32_t int_line = pcie_config_read(dev, PCI_INTERRUPT_LINE, 1);
    TEST_ASSERT(int_line == 10, "Interrupt line should be writable");

    pcie_device_destroy(dev);
}

/* Main test runner */
int main(void)
{
    printf("\n" YELLOW "╔════════════════════════════════════════╗\n");
    printf("║  PCIe Device Implementation Test Suite ║\n");
    printf("╚════════════════════════════════════════╝" RESET "\n");

    test_device_creation();
    test_config_space_rw();
    test_device_memory_access();
    test_bar_configuration();
    test_link_state();
    test_hot_reset();
    test_memory_access_permission();
    test_interrupt_config();

    printf("\n" YELLOW "═══════════════════════════════════════" RESET "\n");
    printf("Test Results: " GREEN "%d passed" RESET ", " RED "%d failed\n" RESET,
           tests_passed, tests_failed);
    printf(YELLOW "═══════════════════════════════════════" RESET "\n\n");

    return tests_failed > 0 ? 1 : 0;
}
