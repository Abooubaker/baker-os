#include "interrupts.h"

#include "io.h"
#include "scheduler.h"
#include "serial.h"

#include <stddef.h>

extern const uint64_t interrupt_stub_table[256];

/* Matches the register and CPU state pushed by interrupts.S. */
struct interrupt_frame {
    uint64_t rax;
    uint64_t rcx;
    uint64_t rdx;
    uint64_t rbx;
    uint64_t rbp;
    uint64_t rsi;
    uint64_t rdi;
    uint64_t r8;
    uint64_t r9;
    uint64_t r10;
    uint64_t r11;
    uint64_t r12;
    uint64_t r13;
    uint64_t r14;
    uint64_t r15;
    uint64_t vector;
    uint64_t error_code;
    uint64_t instruction_pointer;
    uint64_t code_segment;
    uint64_t flags;
    uint64_t stack_pointer;
    uint64_t stack_segment;
};

_Static_assert(offsetof(struct interrupt_frame, vector) == 120U,
               "Interrupt vector must follow the 15 saved registers");
_Static_assert(offsetof(struct interrupt_frame, error_code) == 128U,
               "Interrupt error code must follow the vector");
_Static_assert(offsetof(struct interrupt_frame, instruction_pointer) == 136U,
               "Interrupt RIP must follow the error code");
_Static_assert(sizeof(struct interrupt_frame) == 176U,
               "Interrupt frame must match the assembly stack layout");

struct idt_entry {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t interrupt_stack_table;
    uint8_t attributes;
    uint16_t offset_middle;
    uint32_t offset_high;
    uint32_t reserved;
};

struct __attribute__((packed)) idt_descriptor {
    uint16_t limit;
    uint64_t base;
};

_Static_assert(sizeof(struct idt_entry) == 16U, "IDT entries must be 16 bytes");
_Static_assert(sizeof(struct idt_descriptor) == 10U, "IDTR must be 10 bytes");

static struct idt_entry idt_entries[256] __attribute__((aligned(8)));
static volatile uint64_t timer_ticks;
static int interrupts_ready;
static int timer_enabled;

void interrupt_dispatch(struct interrupt_frame *frame);

static void pic_send_eoi(unsigned int irq)
{
    if (irq >= 8U) {
        outb(PIC2_COMMAND, PIC_END_OF_INTERRUPT);
    }
    outb(PIC1_COMMAND, PIC_END_OF_INTERRUPT);
}

static void install_idt(void)
{
    static const struct idt_descriptor descriptor = {
        (uint16_t)(sizeof(idt_entries) - 1U),
        (uint64_t)(uintptr_t)idt_entries
    };
    unsigned int index;

    for (index = 0; index < 256U; ++index) {
        uint64_t offset = interrupt_stub_table[index];
        idt_entries[index].offset_low = (uint16_t)offset;
        idt_entries[index].selector = UINT16_C(0x0008);
        idt_entries[index].interrupt_stack_table = 0U;
        idt_entries[index].attributes = UINT8_C(0x8E);
        idt_entries[index].offset_middle = (uint16_t)(offset >> 16);
        idt_entries[index].offset_high = (uint32_t)(offset >> 32);
        idt_entries[index].reserved = 0U;
    }
    __asm__ volatile("lidt %0" : : "m"(descriptor) : "memory");
}

static void initialize_pic(void)
{
    outb(PIC1_COMMAND, UINT8_C(0x11));
    io_wait();
    outb(PIC2_COMMAND, UINT8_C(0x11));
    io_wait();
    outb(PIC1_DATA, UINT8_C(0x20));
    io_wait();
    outb(PIC2_DATA, UINT8_C(0x28));
    io_wait();
    outb(PIC1_DATA, UINT8_C(0x04));
    io_wait();
    outb(PIC2_DATA, UINT8_C(0x02));
    io_wait();
    outb(PIC1_DATA, UINT8_C(0x01));
    io_wait();
    outb(PIC2_DATA, UINT8_C(0x01));
    outb(PIC1_DATA, UINT8_C(0xFF));
    outb(PIC2_DATA, UINT8_C(0xFF));
}

static void program_pit(void)
{
    const uint32_t divisor = PIT_BASE_HZ / TIMER_HZ;

    outb(PIT_COMMAND, UINT8_C(0x34));
    outb(PIT_CHANNEL0, (uint8_t)divisor);
    outb(PIT_CHANNEL0, (uint8_t)(divisor >> 8));
}

static void set_timer_mask(int unmask)
{
    uint8_t mask = inb(PIC1_DATA);

    if (unmask) {
        mask &= (uint8_t)~UINT8_C(0x01);
    } else {
        mask |= UINT8_C(0x01);
    }
    outb(PIC1_DATA, mask);
}

static _Noreturn void halt_after_exception(void)
{
    for (;;) {
        __asm__ volatile("cli; hlt");
    }
}

static void report_exception(const struct interrupt_frame *frame)
{
    serial_write("BAKER_CPU_EXCEPTION: vector=");
    serial_write_hex(frame->vector);
    serial_write(" error=");
    serial_write_hex(frame->error_code);
    serial_write(" rip=");
    serial_write_hex(frame->instruction_pointer);
    serial_write("\r\n");
    halt_after_exception();
}

void interrupts_initialize(void)
{
    install_idt();
    initialize_pic();
    program_pit();
    timer_ticks = 0;
    timer_enabled = 0;
    interrupts_ready = 1;
}

void interrupts_timer_start(void)
{
    if (!interrupts_ready) {
        return;
    }

    __asm__ volatile("cli" : : : "memory");
    timer_ticks = 0;
    timer_enabled = 1;
    set_timer_mask(1);
    __asm__ volatile("sti" : : : "memory");
}

uint64_t interrupts_timer_stop(void)
{
    uint64_t ticks;

    if (!interrupts_ready) {
        return 0;
    }

    __asm__ volatile("cli" : : : "memory");
    set_timer_mask(0);
    timer_enabled = 0;
    ticks = timer_ticks;
    return ticks;
}

uint64_t interrupts_timer_wait(uint64_t ticks)
{
    uint64_t observed;

    if (!interrupts_ready || ticks == 0U) {
        return 0;
    }

    interrupts_timer_start();
    while (timer_ticks < ticks) {
        __asm__ volatile("pause");
    }
    observed = interrupts_timer_stop();
    return observed;
}

void interrupt_dispatch(struct interrupt_frame *frame)
{
    if (frame->vector < 32U) {
        report_exception(frame);
    }

    if (frame->vector >= 32U && frame->vector <= 47U) {
        unsigned int irq = (unsigned int)frame->vector - 32U;

        if (irq == 7U) {
            outb(PIC1_COMMAND, UINT8_C(0x0B));
            if ((inb(PIC1_COMMAND) & UINT8_C(0x80)) == 0U) {
                return;
            }
        }
        if (irq == 15U) {
            outb(PIC2_COMMAND, UINT8_C(0x0B));
            if ((inb(PIC2_COMMAND) & UINT8_C(0x80)) != 0U) {
                outb(PIC2_COMMAND, PIC_END_OF_INTERRUPT);
            }
            outb(PIC1_COMMAND, PIC_END_OF_INTERRUPT);
            return;
        }

        if (irq == 0U && timer_enabled) {
            ++timer_ticks;
            scheduler_tick();
        }
        pic_send_eoi(irq);
    }
}
