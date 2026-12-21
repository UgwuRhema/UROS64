#ifndef KERNEL_APIC_H
#define KERNEL_APIC_H

#include <stdint.h>
#include "../functions/functions.h"

#define IA32_APIC_BASE_MSR 0x1b 
#define IA32_APIC_BASE_ENABLE (1ULL << 11)

#define LAPIC_BASE 0xfee00000ULL
#define LAPIC_REG_TPR 0x0080 /* task priority register */
#define LAPIC_REG_EOI 0x00b0 /* end of interrupt register */
#define LAPIC_REG_SVR 0x00f0 /* spurious interrupt vector register */

#define IOAPIC_BASE 0xfec00000ULL

void pic_disable(void);
void lapic_write(u32 reg, u32 val);
u32 lapic_read(u32 reg);
/* initialize the Local Advanced Programmable Interrupt Controller(LAPIC) */
void lapic_init(void);
/* IOAPIC(I/O Advanced Programmable Interrupt Controller) */
extern void ioapic_write(u8, u32);
extern u32 ioapic_read(u8);
/* map an APIC IRQ just like normal PIC IRQs(eg. keyboard Handler on vector 0x21) */
extern void ioapic_map_irq(u8, u8, u8);
/* send an EOI(End Of Interrupt) to the CPU */
extern void lapic_eoi(void);

#endif
