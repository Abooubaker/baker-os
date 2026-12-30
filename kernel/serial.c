#include "serial.h"

#include "io.h"

#define COM1_BASE UINT16_C(0x3F8)

static void serial_write_byte(char value)
{
    while ((inb(COM1_BASE + 5U) & 0x20U) == 0U) {
        __asm__ volatile("pause");
    }
    outb(COM1_BASE, (uint8_t)value);
}

void serial_initialize(void)
{
    outb(COM1_BASE + 1U, 0x00U);
    outb(COM1_BASE + 3U, 0x80U);
    outb(COM1_BASE + 0U, 0x01U);
    outb(COM1_BASE + 1U, 0x00U);
    outb(COM1_BASE + 3U, 0x03U);
    outb(COM1_BASE + 2U, 0xC7U);
    outb(COM1_BASE + 4U, 0x0BU);
}

void serial_write(const char *text)
{
    while (*text != '\0') {
        serial_write_byte(*text);
        ++text;
    }
}

void serial_write_hex(uint64_t value)
{
    static const char digits[] = "0123456789abcdef";
    unsigned int index;

    serial_write("0x");
    for (index = 0; index < 16U; ++index) {
        unsigned int shift = (15U - index) * 4U;
        serial_write_byte(digits[(value >> shift) & UINT64_C(0x0F)]);
    }
}
