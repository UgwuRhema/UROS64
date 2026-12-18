#ifndef HANDLERS_H
#define HANDLERS_H

#include "../VGA_funcs/VGA.h"
#include "interrupts.h"
#include "../devices/mouse/mouse.h"

//extern uint64_t timer_ticks;

extern uint8_t mouse_packet[3];
extern uint8_t mouse_cycle; 

extern void panic_execption(const char *, uint8_t, struct interrupt_frame *, uint64_t);
/* exception handlers, in vector order starting from zero.
 * they are plain C functions now: isr_common() calls interrupt_handler(),
 * which dispatches to them with the interrupt frame. */
extern void divide_by_zero(void *); //0
extern void debug(void *); //1
extern void non_maskable_interrupt(void *); //2
extern void break_point(void *); //3
extern void overflow(void *); //4
extern void bound_range_exceeded(void *); //5
extern void invalid_opcode(void *); //6
extern void device_not_available(void *); //7
extern void double_fault(void *); //8
/* vector 9 is unused */
extern void invalid_tss(void *); //10
extern void segment_not_present(void *); //11
extern void stack_segment_fault(void *); //12
extern void general_protection_fault(void *); //13
extern void page_fault(void *); //14
/* vector 15 currently unused */
extern void x87_fpu_error(void *); /* what is this? */ //16
extern void alignment_check(void *); //17
extern void machine_check(void *); //18
extern void simd_error(void *); //19
/* vectors 20 - 31 currentl unused... */

extern void sleep(uint64_t);

/* APIC IRQ handlers */
extern void buffer_push(char);
extern char buffer_pop();
extern void keyboard_handler(void *);
extern void timer_handler(void *);
extern void com1_handler(void *);
extern void mouse_handler(void *);

/* this same list only declares the stubs so idt_init() can reference them*/
#ifdef ISR_STUB_IMPLEMENTATION
#  define ISR_STUB_ERR(n)   ISR_ERR(n)
#  define ISR_STUB_NOERR(n) ISR_NOERR(n)
#else
#  define ISR_STUB_ERR(n)   extern void isr_stub_##n(void);
#  define ISR_STUB_NOERR(n) extern void isr_stub_##n(void);
#endif

ISR_STUB_NOERR(0)  
ISR_STUB_NOERR(1)  
ISR_STUB_NOERR(2)  
ISR_STUB_NOERR(3)  
ISR_STUB_NOERR(4)  
ISR_STUB_NOERR(5)  
ISR_STUB_NOERR(6)  
ISR_STUB_NOERR(7)  
ISR_STUB_ERR(8)    
ISR_STUB_ERR(10)   
ISR_STUB_ERR(11)   
ISR_STUB_ERR(12)   
ISR_STUB_ERR(13)   
ISR_STUB_ERR(14)   
ISR_STUB_NOERR(16) 
ISR_STUB_ERR(17)   
ISR_STUB_NOERR(18) 
ISR_STUB_NOERR(19) 
/* hardware IRQs (IOAPIC vectors) */
ISR_STUB_NOERR(32) /* timer */
ISR_STUB_NOERR(33) /* keyboard */
ISR_STUB_NOERR(36) /* COM1 */
ISR_STUB_NOERR(44) /* mouse */

#undef ISR_STUB_ERR
#undef ISR_STUB_NOERR

#endif
