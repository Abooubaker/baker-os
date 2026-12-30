#ifndef BAKER_ARCH_INTERRUPTS_H
#define BAKER_ARCH_INTERRUPTS_H

#include <stdint.h>

#define PIC1_COMMAND UINT16_C(0x0020)
#define PIC1_DATA UINT16_C(0x0021)
#define PIC2_COMMAND UINT16_C(0x00A0)
#define PIC2_DATA UINT16_C(0x00A1)
#define PIC_END_OF_INTERRUPT UINT8_C(0x20)

#define PIT_COMMAND UINT16_C(0x0043)
#define PIT_CHANNEL0 UINT16_C(0x0040)
#define PIT_BASE_HZ UINT32_C(1193182)
#define TIMER_HZ UINT32_C(100)

void interrupts_initialize(void);
/*
 * Neither call preserves the caller's interrupt-enable flag: start clears the
 * tick counter, unmasks IRQ0, and ends with interrupts enabled; stop masks
 * IRQ0, disables interrupts, and returns the ticks observed.
 */
void interrupts_timer_start(void);
uint64_t interrupts_timer_stop(void);
uint64_t interrupts_timer_wait(uint64_t ticks);

#endif
