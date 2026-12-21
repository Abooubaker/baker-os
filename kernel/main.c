#include "multiboot.h"

#include <stdint.h>

#define BOOT_IDENTITY_MAP_LIMIT UINT32_C(0x40000000)
#define COM1_BASE UINT16_C(0x3F8)
#define QEMU_DEBUG_EXIT_PORT UINT16_C(0x00F4)
#define QEMU_SUCCESS_VALUE UINT32_C(0x10) /* Host exit status: (0x10 << 1) | 1 = 33. */
#define QEMU_FAILURE_VALUE UINT32_C(0x11)

static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile("outb %0, %1" : : "a"(value), "Nd"(port) : "memory");
}

static inline uint8_t inb(uint16_t port)
{
    uint8_t value;
    __asm__ volatile("inb %1, %0" : "=a"(value) : "Nd"(port) : "memory");
    return value;
}

static inline void outl(uint16_t port, uint32_t value)
{
    __asm__ volatile("outl %0, %1" : : "a"(value), "Nd"(port) : "memory");
}

static void serial_initialize(void)
{
    outb(COM1_BASE + 1U, 0x00U); /* Disable UART interrupts. */
    outb(COM1_BASE + 3U, 0x80U); /* Enable divisor latch. */
    outb(COM1_BASE + 0U, 0x01U); /* 115200 baud divisor, low byte. */
    outb(COM1_BASE + 1U, 0x00U); /* Divisor high byte. */
    outb(COM1_BASE + 3U, 0x03U); /* Eight data bits, no parity, one stop bit. */
    outb(COM1_BASE + 2U, 0xC7U); /* Enable and clear FIFOs. */
    outb(COM1_BASE + 4U, 0x0BU); /* DTR, RTS, and OUT2. */
}

static void serial_write_byte(char value)
{
    while ((inb(COM1_BASE + 5U) & 0x20U) == 0U) {
        __asm__ volatile("pause");
    }
    outb(COM1_BASE, (uint8_t)value);
}

static void serial_write(const char *text)
{
    while (*text != '\0') {
        serial_write_byte(*text);
        ++text;
    }
}

static void serial_write_hex(uint64_t value)
{
    static const char digits[] = "0123456789abcdef";
    unsigned int index;

    serial_write("0x");
    for (index = 0; index < 16U; ++index) {
        unsigned int shift = (15U - index) * 4U;
        serial_write_byte(digits[(value >> shift) & UINT64_C(0x0F)]);
    }
}

static void qemu_debug_exit(uint32_t value)
{
    outl(QEMU_DEBUG_EXIT_PORT, value);
}

static _Noreturn void halt_forever(void)
{
    for (;;) {
        __asm__ volatile("cli; hlt");
    }
}

static _Noreturn void boot_fail(const char *reason)
{
    serial_write("BAKER_BOOT_FAIL: ");
    serial_write(reason);
    serial_write("\r\n");
    qemu_debug_exit(QEMU_FAILURE_VALUE);
    halt_forever();
}

static int print_memory_map(uint32_t info_address)
{
    const struct multiboot_info *info;
    const uint8_t *map;
    struct multiboot_memory_region region;
    enum multiboot_memory_map_result result;
    uint32_t offset = 0;
    uint32_t entries = 0;
    uint32_t usable = 0;

    if ((info_address & 3U) != 0U
        || info_address > BOOT_IDENTITY_MAP_LIMIT - (uint32_t)sizeof(*info)) {
        return 0;
    }

    info = (const struct multiboot_info *)(uintptr_t)info_address;
    if ((info->flags & MULTIBOOT_INFO_FLAG_MEMORY_MAP) == 0U
        || info->mmap_length == 0U
        || info->mmap_addr > BOOT_IDENTITY_MAP_LIMIT
        || info->mmap_length > BOOT_IDENTITY_MAP_LIMIT - info->mmap_addr) {
        return 0;
    }

    map = (const uint8_t *)(uintptr_t)info->mmap_addr;
    serial_write("memory map:\r\n");

    for (;;) {
        result = multiboot_memory_map_next(map, info->mmap_length, &offset, &region);
        if (result == MULTIBOOT_MEMORY_MAP_END) {
            break;
        }
        if (result != MULTIBOOT_MEMORY_MAP_ENTRY) {
            return 0;
        }

        serial_write("  base=");
        serial_write_hex(region.base_address);
        serial_write(" length=");
        serial_write_hex(region.length);
        serial_write(region.type == MULTIBOOT_MEMORY_TYPE_USABLE
                         ? " usable\r\n"
                         : " reserved\r\n");

        ++entries;
        if (region.type == MULTIBOOT_MEMORY_TYPE_USABLE) {
            ++usable;
        }
    }

    if (entries == 0U || usable == 0U) {
        return 0;
    }

    serial_write("memory map: valid\r\n");
    return 1;
}

void kernel_main(uint32_t multiboot_magic, uint32_t multiboot_info);

void kernel_main(uint32_t multiboot_magic, uint32_t multiboot_info)
{
    serial_initialize();
    serial_write("Baker OS milestone 1a\r\n");

    if (multiboot_magic != MULTIBOOT_BOOTLOADER_MAGIC || multiboot_info == 0U) {
        boot_fail("invalid Multiboot handoff");
    }

    /* Reaching this C function proves the bootstrap entered 64-bit mode. */
    serial_write("mode: x86_64 long mode\r\n");
    serial_write("multiboot: valid handoff\r\n");
    serial_write("serial: COM1 operational\r\n");

    if (!print_memory_map(multiboot_info)) {
        boot_fail("invalid or unusable Multiboot memory map");
    }

    serial_write("BAKER_BOOT_OK\r\n");
    qemu_debug_exit(QEMU_SUCCESS_VALUE);

    /* Without QEMU's test-only exit device, remain halted with interrupts off. */
    halt_forever();
}
