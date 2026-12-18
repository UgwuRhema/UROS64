#include "interrupts.h"
#include "handlers.h"
#include "kernel_apic.h"

struct IDT_Entry idt[_IDT_ENTRIES];/*256 IDT Entries*/

#define PIT_COMMAND 0x43
#define PIT_CHANNEL0 0x40

/*enables the programmable interval timer*/
void 
enable_pit(uint32_t freq)
{
	/* 1193182 Hz is the internal PIT Oscillator frequency */
	uint32_t divisor = 1193182 / freq;
	outb(PIT_COMMAND, 0x36);
	outb(PIT_CHANNEL0, (uint8_t)(divisor & 0xff));
	outb(PIT_CHANNEL0, (uint8_t)((divisor >> 8) & 0xff));
}

/*enable's COM1 serial port*/
void
serial_init(void)
{
    outb(COM1 + 1, 0x00); /* Disable interrupts */
    outb(COM1 + 3, 0x80); /* Enable DLAB */
    outb(COM1 + 0, 0x03); /* Set divisor to 3 (38400 baud) */
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x03); /* 8 bits, no parity, 1 stop bit */
    outb(COM1 + 2, 0xc7); /* Enable FIFO, clear RX/TX FIFOs */
    outb(COM1 + 4, 0x0b); /* Enable IRQs ,OUT2 bit set */
    inb(COM1 + 5); /* Read Line Status Register */
    inb(COM1 + 0); /* Read Receive Buffer Register */
    outb(COM1 + 1, 0x01); /* Enable Received Data Available Interrupt */
}


void
idt_set_entry(int index, uint8_t ist,uint64_t hand_addr, uint16_t selector, uint8_t attr)
{
	/*this sets one IDT Entry*/
   idt[index].offset_low = hand_addr & 0xffff; /* low 16 bits */
   idt[index].offset_middle = (hand_addr >> 16) & 0xffff; /* blah blah */
   idt[index].offset_high = (hand_addr >> 32);
   idt[index].ist = ist & 0x07;
   idt[index].selector = selector;
   idt[index].zero = (uint8_t)0x0; /* i know this is pointless haha */
   idt[index].type_attr = attr; /* 0x8e for active and 0x0e for inactive */
}

__attribute__((naked)) void
isr_common(void)
{
	__asm__ volatile (
		/*save all GPRs*/
		"pushq %rax\n\t"
		"pushq %rbx\n\t"
		"pushq %rcx\n\t"
		"pushq %rdx\n\t"
		"pushq %rsi\n\t"
		"pushq %rdi\n\t"
		"pushq %rbp\n\t"
		"pushq %r8\n\t"
		"pushq %r9\n\t"
		"pushq %r10\n\t"
		"pushq %r11\n\t"
		"pushq %r12\n\t"
		"pushq %r13\n\t"
		"pushq %r14\n\t"
		"pushq %r15\n\t"
        /*rdi is the pointer to the interrupt frame*/
        "movq %rsp, %rdi\n\t"
        /*enforce 16-byte alignment before call, this is 
         * from the SystemV ABI*/
        "movq %rsp, %rbp\n\t"
        "andq $-16, %rsp\n\t"
        /*call the interrupt handler*/
        "call interrupt_handler\n\t"
        "movq %rbp, %rsp\n\t"
        /*restore GPRs*/
        "popq %r15\n\t"
		"popq %r14\n\t"
		"popq %r13\n\t"
		"popq %r12\n\t"
		"popq %r11\n\t"
		"popq %r10\n\t"
		"popq %r9\n\t"
		"popq %r8\n\t"
		"popq %rbp\n\t"
		"popq %rdi\n\t"
		"popq %rsi\n\t"
		"popq %rdx\n\t"
		"popq %rcx\n\t"
		"popq %rbx\n\t"
		"popq %rax\n\t"
        /*we will drop vector and error-code*/
        "addq $16, %rsp\n\t"
        "iretq\n\t"
    );
}

void
interrupt_handler(void *ptr) /*ptr is for the frame*/
{
    struct interrupt_frame *frame = (struct interrupt_frame *)ptr;
    switch (frame->vector)
    {
        /* CPU exceptions */
        case 0:  divide_by_zero(frame); break;
        case 1:  debug(frame); break;
        case 2:  non_maskable_interrupt(frame); break;
        case 3:  break_point(frame); break;
        case 4:  overflow(frame); break;
        case 5:  bound_range_exceeded(frame); break;
        case 6:  invalid_opcode(frame); break;
        case 7:  device_not_available(frame); break;
        case 8:  double_fault(frame); break;
        case 10: invalid_tss(frame); break;
        case 11: segment_not_present(frame); break;
        case 12: stack_segment_fault(frame); break;
        case 13: general_protection_fault(frame); break;
        case 14: page_fault(frame); break;
        case 16: x87_fpu_error(frame); break;
        case 17: alignment_check(frame); break;
        case 18: machine_check(frame); break;
        case 19: simd_error(frame); break;
        /* hardware IRQs (IOAPIC vectors) */
        case 0x20: timer_handler(frame); break;
        case 0x21: keyboard_handler(frame); break;
        case 0x24: com1_handler(frame); break;
        case 0x2c: mouse_handler(frame); break;
        default:
            break;
    }
}

void
idt_load(void)
{
    static struct IDTR idtr;
    idtr.size = (uint16_t)(sizeof(idt) - 1); /* if you look closely this is the same thing we did for the GDT*/
    /* it was "dw gdt_end - gdt_start - 1" to get the size of the gdt */
    idtr.address = (uint64_t)&idt[0];

    /* the assembly command... */
    __asm__ volatile ("lidt %0" : : "m"(idtr));
}

void
idt_init(void)
{
    __asm__ volatile ("cli"); /* clear interrupts..we don't want those here hehe! */
    int i;
    /* yknow we have to clear all first cause we wont be using all 256 entries so some have to be null */
    for (i = 0; i < _IDT_ENTRIES; ++i)
    {
        /* a null gate: all zeros means not present... */
        idt[i].offset_low   = 0;
        idt[i].selector     = 0;
        idt[i].ist          = 0;
        idt[i].type_attr    = 0;   // present bit cleared = invalid
        idt[i].offset_middle= 0;
        idt[i].offset_high  = 0;
        idt[i].zero         = 0;
    }
    /* let's check it out... */
    idt_set_entry(0, 0, (uint64_t)isr_stub_0, 0x08, 0x8e);
    idt_set_entry(1, 0, (uint64_t)isr_stub_1, 0x08, 0x8e);
    idt_set_entry(2, 0, (uint64_t)isr_stub_2, 0x08, 0x8e);
    idt_set_entry(3, 0, (uint64_t)isr_stub_3, 0x08, 0x8e);
    idt_set_entry(4, 0, (uint64_t)isr_stub_4, 0x08, 0x8e);
    idt_set_entry(5, 0, (uint64_t)isr_stub_5, 0x08, 0x8e);
    idt_set_entry(6, 0, (uint64_t)isr_stub_6, 0x08, 0x8e);
    idt_set_entry(7, 0, (uint64_t)isr_stub_7, 0x08, 0x8e);
    idt_set_entry(8, 0, (uint64_t)isr_stub_8, 0x08, 0x8e);
    idt_set_entry(10, 0, (uint64_t)isr_stub_10, 0x08, 0x8e);
    idt_set_entry(11, 0, (uint64_t)isr_stub_11, 0x08, 0x8e);
    idt_set_entry(12, 0, (uint64_t)isr_stub_12, 0x08, 0x8e);
    idt_set_entry(13, 0, (uint64_t)isr_stub_13, 0x08, 0x8e);
    idt_set_entry(14, 0, (uint64_t)isr_stub_14, 0x08, 0x8e);
    idt_set_entry(16, 0, (uint64_t)isr_stub_16, 0x08, 0x8e);
    idt_set_entry(17, 0, (uint64_t)isr_stub_17, 0x08, 0x8e);
    idt_set_entry(18, 0, (uint64_t)isr_stub_18, 0x08, 0x8e);
    idt_set_entry(19, 0, (uint64_t)isr_stub_19, 0x08, 0x8e);
    /* hardware IRQs */
    idt_set_entry(0x20, 0, (uint64_t)isr_stub_32, 0x08, 0x8e);
	idt_set_entry(0x21, 0, (uint64_t)isr_stub_33, 0x08, 0x8e);
	idt_set_entry(0x2c, 0, (uint64_t)isr_stub_44, 0x08, 0x8e);
	/* COM1 serial port handler */idt_set_entry(0x24, 0, (uint64_t)isr_stub_36, 0x08, 0x8e);
    idt_load();
    /* disable legacy PIC */
    pic_disable();
    //bring up APIC hardware
    lapic_init();
	enable_pit(1000);
	serial_init();
	/* route keyboard (IRQ 1) to  vector 33 or 0x21 */
	mouse_init();
	/* for some reason the PIT on at IOAPIC Pin 2 */
	ioapic_map_irq(2, 0x20, 0);
	ioapic_map_irq(0, 0x20, 0);/*also map the Timer IRQ on PIN 0, incase of real hardware*/
	ioapic_map_irq(1, 0x21, 0);
	ioapic_map_irq(4, 0x24, 0);
	ioapic_map_irq(12, 0x2c, 0);
	/* finally unmask all interrupts */
    __asm__ volatile ("sti");
}
