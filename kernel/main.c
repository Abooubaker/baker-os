#include <stdint.h>

#define MULTIBOOT_BOOTLOADER_MAGIC UINT32_C(0x2BADB002)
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

static void qemu_debug_exit(uint32_t value)
{
    outl(QEMU_DEBUG_EXIT_PORT, value);
}

void kernel_main(uint32_t multiboot_magic, uint32_t multiboot_info);

void kernel_main(uint32_t multiboot_magic, uint32_t multiboot_info)
{
    serial_initialize();
    serial_write("Baker OS milestone 0\r\n");

    if (multiboot_magic != MULTIBOOT_BOOTLOADER_MAGIC || multiboot_info == 0U) {
        serial_write("BAKER_BOOT_FAIL: invalid Multiboot handoff\r\n");
        qemu_debug_exit(QEMU_FAILURE_VALUE);
        for (;;) {
            __asm__ volatile("cli; hlt");
        }
    }

    /* Reaching this C function proves the bootstrap entered 64-bit mode. */
    serial_write("mode: x86_64 long mode\r\n");
    serial_write("multiboot: valid handoff\r\n");
    serial_write("serial: COM1 operational\r\n");
    serial_write("BAKER_BOOT_OK\r\n");
    qemu_debug_exit(QEMU_SUCCESS_VALUE);

    /* Without QEMU's test-only exit device, remain halted with interrupts off. */
    for (;;) {
        __asm__ volatile("cli; hlt");
    }
}
