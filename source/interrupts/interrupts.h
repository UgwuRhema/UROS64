#ifndef INTERRUPTS_H
#define INTERRUPTS_H

#include <stddef.h>
#include <stdint.h>

#define _IDT_ENTRIES 256
#define COM1 0x3f8 /* this is the serial port */

extern volatile uint64_t timer_ticks;

/* this is the interrupt descriptor table entry... */
/* this is the table that tells the CPU where to jump when an interrupt fires */
/* each entry is a like a function pointer split into two halves plus a segment selector(0x10 or 0x08(it's 0x08 we use though))*/
struct __attribute__((packed)) IDT_Entry
{
    uint16_t offset_low; /* low 16 bits of handler address */
    uint16_t selector; /* like i said 0x08 */
    uint8_t ist; /* ist index (priviledged array of registers to special exceptions/interrupts) */
    uint8_t type_attr; /* apparently this is the interrupt gate... */
    uint16_t offset_middle; /* since we are doing 64 bit, this has to be here*/ 
    uint32_t offset_high; /* high 16 bits of the handler address */
    uint32_t zero; /* reserved must be zero */
};

extern struct IDT_Entry idt[_IDT_ENTRIES]; /* always 256 IDT Entries both on 32 and 64 bit OSes(not that it matters the architecture) */

/* you know...the register...*/
/* like how we did lgdt [gdt_decriptor], we'll do that same thing for the IDT */
struct __attribute__((packed)) IDTR
{
    uint16_t size;
    uint64_t address;
};

/* the frame containing the values and registers the CPU pushes onto the stack */
struct __attribute__((packed)) interrupt_frame
{
	/*GPRs*/
	uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
	uint64_t rbp, rdi, rsi, rdx, rcx, rbx, rax;
	uint64_t vector; /*always pushed by the stub*/
	uint64_t error_code; /* error code */
	/*pushed by the CPu*/
	uint64_t rip;  /* instruction pointer to resume */
	uint64_t cs; /* code segment selector */
	uint64_t rflags;
	uint64_t rsp; /* stack pointer before the interrupt */
	uint64_t ss; /* stack segment selector */
};

/*default vector that the CPU pushes with an error code*/
#define ISR_ERR(n) \
	__attribute__((naked)) void isr_stub_##n(void) \
	{ \
		__asm__ volatile ( \
		 "pushq $" #n "\n\t" \
		 "jmp isr_common\n\t" \
		); \
	}

#define ISR_NOERR(n) \
	__attribute__((naked)) void isr_stub_##n(void) \
	{ \
		__asm__ volatile ( \
		 "pushq $0\n\t" \
		 "pushq $" #n "\n\t" \
		 "jmp isr_common\n\t" \
		); \
	}

extern __attribute__((naked)) void isr_common(void);
extern void interrupt_handler(void *);

extern void enable_pit(uint32_t); /* enable the PIT(Programmable Interval Timer) */
extern void idt_set_entry(int, uint8_t, uint64_t, uint16_t, uint8_t); /* function to set 1 IDT Entry... */
extern void idt_load(void);
extern void idt_init(void);
extern void serial_init(void);

#endif
