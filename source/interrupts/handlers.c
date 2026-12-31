#define ISR_STUB_IMPLEMENTATION /* emit the isr_stub_* bodies here (once) */
#include "handlers.h"
#include "../VGA_funcs/mode_13h/mode_13h.h"
#include "kernel_apic.h"
#include "../shell/shell.h"

void
panic_execption(const char *title, uint8_t vector, struct interrupt_frame *frame, uint64_t additional_info)
{
	__asm__ volatile ("cli");
	clear_screen();

    _print("Kernel Panic\n", PURPLE);
    _print("Exception=", WHITE); _print(title, WHITE); _print("\n", WHITE);
    _print("Vector=#", WHITE); _print_number(vector, WHITE); _print("\n", WHITE);
    _print("Error=", WHITE); _print_hexadecimal(frame->error_code, PURPLE); _print("\n", WHITE);

    /* Page Fault specific breakdown */
		if (vector == 14 || vector == 13) {
			_print("Fault-Address=", WHITE); _print_hexadecimal(additional_info, PURPLE); _print("\n", WHITE);
        _print("Fault-Cause=", WHITE);
        _print((frame->error_code & 0x01) ? "[Page Present Protection Violation]" : "[Page Not Present]", WHITE);
        _print((frame->error_code & 0x02) ? "[Write Access]" : "[Read Access]", WHITE);
        _print("[Kernel]", WHITE);
        _print("\n", WHITE);
    }

    /* CPU Register Dump from ISR Frame */
    _print("  Frame-Registers=\n", WHITE);
    _print("  rip=", WHITE); _print_hexadecimal(frame->rip, PURPLE);
    _print("  cs=", WHITE); _print_hexadecimal(frame->cs, PURPLE); _print("\n", WHITE);
    _print("  rsp=", WHITE); _print_hexadecimal(frame->rsp, PURPLE);
    _print("  ss=", WHITE); _print_hexadecimal(frame->ss, PURPLE); _print("\n", WHITE);
    _print("  rflags=", WHITE); _print_hexadecimal(frame->rflags, PURPLE); _print("\n\n", WHITE);

    _print("System Halted. Please reboot.\n", WHITE);
    while (1)
        __asm__ volatile ("hlt");
}

void
divide_by_zero(void *frame)
{
    panic_execption("Divide by Zero", 0, (struct interrupt_frame *)frame, 0);  
}

void
debug(void *frame)
{
    struct interrupt_frame *int_frame = (struct interrupt_frame *)frame;
	(void)int_frame;
	(void)int_frame;clear_screen();
    _print("Kernel Panic\n", WHITE);
    _print("Fatal exception in interrupt!\n", WHITE);
    _print("Interrupt #1: Debug Interrupt\n", WHITE);
    _print("System Halted. Please reboot\n", WHITE);
    while(1)
        __asm__ volatile ("hlt");
};

void
non_maskable_interrupt(void *frame)
{
    
    struct interrupt_frame *int_frame = (struct interrupt_frame *)frame;
	(void)int_frame;
	(void)int_frame;
    clear_screen();
    _print("Kernel Panic\n", WHITE);
    _print("Fatal exception in interrupt!\n", WHITE);
    _print("Interrupt #2: Non maskable interrupt\n", WHITE);
    _print("System Halted. Please reboot\n", WHITE);
    while(1)
        __asm__ volatile ("hlt");
};

void
break_point(void *frame)
{
    
    struct interrupt_frame *int_frame = (struct interrupt_frame *)frame;
	(void)int_frame;
	(void)int_frame;
    clear_screen();
    _print("Kernel Panic\n", WHITE);
    _print("Fatal exception in interrupt!\n", WHITE);
    _print("Interrupt #3: Breakpoint interrupt\n", WHITE);
    _print("System Halted. Please reboot\n", WHITE);
    while(1)
        __asm__ volatile ("hlt");
};

void
overflow(void *frame)
{
    
    struct interrupt_frame *int_frame = (struct interrupt_frame *)frame;
	(void)int_frame;
	(void)int_frame;
    clear_screen();
    _print("Kernel Panic\n", WHITE);
    _print("Fatal exception in interrupt!\n", WHITE);
    _print("Interrupt #4: Stack Overflow\n", WHITE);
    _print("System Halted. Please reboot\n", WHITE);
    while(1)
        __asm__ volatile ("hlt");
};

void
bound_range_exceeded(void *frame)
{
    
    struct interrupt_frame *int_frame = (struct interrupt_frame *)frame;
	(void)int_frame;
	(void)int_frame;
    clear_screen();
    _print("Kernel Panic\n", WHITE);
    _print("Fatal exception in interrupt!\n", WHITE);
    _print("Interrupt #5: Bound Range Exceeded\n", WHITE);
    _print("System Halted. Please reboot\n", WHITE);
    while(1)
        __asm__ volatile ("hlt");
};

void
invalid_opcode(void *frame)
{
	panic_execption("Invalid Opcode", 6, (struct interrupt_frame *)frame, 0);    
};

void
device_not_available(void *frame)
{
    
    struct interrupt_frame *int_frame = (struct interrupt_frame *)frame;
	(void)int_frame;
    clear_screen();
    _print("Kernel Panic\n", WHITE);
    _print("Fatal exception in interrupt!\n", WHITE);
    _print("Interrupt #7: Device not available\n", WHITE);
    _print("System Halted. Please reboot\n", WHITE);
    while(1)
        __asm__ volatile ("hlt");
};

void
double_fault(void *frame)
{
    
    struct interrupt_frame *int_frame = (struct interrupt_frame *)frame;
	(void)int_frame;
    clear_screen();
    _print("Kernel Panic\n", WHITE);
    _print("Double Fault!\n", PURPLE);
    _print("Interrupt #8 | Error Code: ", WHITE); _print_hexadecimal(int_frame->error_code, PURPLE);
    _print("\n", WHITE);
    _print("System Halted. Please reboot\n", WHITE);
    while(1)
        __asm__ volatile ("hlt");
};

void
invalid_tss(void *frame)
{
    
    struct interrupt_frame *int_frame = (struct interrupt_frame *)frame;
	(void)int_frame;
    clear_screen();
    _print("Kernel Panic\n", WHITE);
    _print("Fatal exception in interrupt!\n", WHITE);
    _print("Interrupt #10: Invalid TSS | Error Code: ", WHITE); _print_hexadecimal(int_frame->error_code, PURPLE);
    _print("\n", WHITE);
    _print("System Halted. Please reboot\n", WHITE);
    while(1)
        __asm__ volatile ("hlt");
};

void
segment_not_present(void *frame)
{
    
    struct interrupt_frame *int_frame = (struct interrupt_frame *)frame;
    clear_screen();
    _print("Kernel Panic\n", WHITE);
    _print("Fatal exception in interrupt!\n", WHITE);
    _print("Interrupt #11: Segment not present\n", WHITE);
    _print("Error Code: ", WHITE); _print_hexadecimal(int_frame->error_code, PURPLE);
    _print("\n", WHITE);
    _print("System Halted. Please reboot\n", WHITE);
    while(1)
        __asm__ volatile ("hlt");
};

void
stack_segment_fault(void *frame)
{
    
    struct interrupt_frame *int_frame = (struct interrupt_frame *)frame;
    clear_screen();
    _print("Kernel Panic\n", WHITE);
    _print("Stack Segmentation Fault!\n", PURPLE);
    _print("Interrupt #12 | Error Code: ", WHITE); _print_hexadecimal(int_frame->error_code, PURPLE);
    _print("\n", WHITE);
    _print("System Halted. Please reboot\n", WHITE);
    while(1)
        __asm__ volatile ("hlt");
};

void
general_protection_fault(void *frame)
{
	uint64_t cr2;
	__asm__ volatile ("mov %%cr2, %0" : "=r"(cr2));
	panic_execption("General Protection Fault", 13, (struct interrupt_frame *)frame, 0);
};

void
page_fault(void *frame)
{
	uint64_t cr2;
	__asm__ volatile ("mov %%cr2, %0" : "=r"(cr2));
	panic_execption("Page Fault", 14, (struct interrupt_frame *)frame, 0);
};

void
x87_fpu_error(void *frame)
{
    
    struct interrupt_frame *int_frame = (struct interrupt_frame *)frame;
	(void)int_frame;
    clear_screen();
    _print("Kernel Panic\n", WHITE);
    _print("x87 FPU Error\n", GREEN);
    _print("Interrupt #16\n", WHITE);
    _print("System Halted. Please reboot\n", WHITE);
    while(1)
        __asm__ volatile ("hlt");
};

void
alignment_check(void *frame)
{
    
    struct interrupt_frame *int_frame = (struct interrupt_frame *)frame;
    clear_screen();
    _print("Kernel Panic\n", WHITE);
    _print("Fatal exception in interrupt!\n", WHITE);
    _print("Interrupt #17: Alignment Check\n", WHITE);
    _print("Error Code: ", WHITE); _print_hexadecimal(int_frame->error_code, PURPLE);
    _print("\n", WHITE);
    _print("System Halted. Please reboot\n", WHITE);
    while(1)
        __asm__ volatile ("hlt");
};

void
machine_check(void *frame)
{
    
    struct interrupt_frame *int_frame = (struct interrupt_frame *)frame;
	(void)int_frame;
    clear_screen();
    _print("Kernel Panic\n", WHITE);
    _print("Fatal exception in interrupt!\n", WHITE);
    _print("Interrupt #18: Machine Check\n", WHITE);
    _print("System Halted. Please reboot\n", WHITE);
    while(1)
        __asm__ volatile ("hlt");
};

void
simd_error(void *frame)
{
    
    struct interrupt_frame *int_frame = (struct interrupt_frame *)frame;
	(void)int_frame;
    clear_screen();
    _print("Kernel Panic\n", WHITE);
    _print("Fatal exception in interrupt!\n", WHITE);
    _print("Interrupt #19: SIMD Error\n", WHITE);
    _print("System Halted. Please reboot\n", WHITE);
    while(1)
        __asm__ volatile ("hlt");
};

/* buffer for keyboard (driver) */
#define _BUFFER_SIZE 128

volatile char key_buffer[_BUFFER_SIZE];
volatile int buffer_head = 0;
volatile int buffer_tail = 0;

void
buffer_push(char c)
{
    int next_head = (buffer_head + 1) % _BUFFER_SIZE;

    /* prevent ring buffer overwrite if queue is full */
    if (next_head == buffer_tail)
        return;

    key_buffer[buffer_head] = c;
    buffer_head = next_head;
}

char
buffer_pop(void)
{
    if (buffer_head == buffer_tail)
        return 0;
    char c = key_buffer[buffer_tail];
    buffer_tail = (buffer_tail + 1) % _BUFFER_SIZE;
    return c;
}

/* special case keys */
int shift_pressed = 0;
int caps_lock = 0;
int ctrl_key = 0;
static int is_extended = 0;
/* the index in the scancde means no character */

/* current characters the CPU can read from the keyboard */
const char kdb_map[] = {
    0, 27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
    '\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n',
    0, 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`', 0, '\\',
    'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0, '*', 0, ' '
};

const char kdb_map_shift[] = {
    0, 27, '!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+', '\b',
    '\t', 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}', '\n',
    0, 'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', '"', '~', 0, '|',
    'Z', 'X', 'C', 'V', 'B', 'N', 'M', '<', '>', '?', 0, '*', 0, ' '
};

const char kdb_map_numpad[] = {
    '7', '8', '9', '-', '4', '5', '6', '+', '1', '2', '3', '0', '.'
};

void
keyboard_handler(void *frame)
{
    struct interrupt_frame *int_frame = (struct interrupt_frame *)frame;
    (void)int_frame; /* i doubt it'll be used */

	uint8_t scancode = inb(0x60); /* read scancode from PS/2 port since it's a PS/2 Keyboard bus */
    /* handle extended scancode perfix */
    if (scancode == 0xe0)
    {
         is_extended = 1;
         lapic_eoi();
         return;   
    }
    /* handle break code */
    if (scancode & 0x80)
    {
        u8 release_code = scancode & 0x7f;
        if (release_code == 0x2a || release_code == 0x36)
        {
            shift_pressed = 0;
        }
        is_extended = 0;
    }
    /* handle make code (key press) */
    else {
        if (scancode == 0x2a || scancode == 0x36)
            shift_pressed = 1;
        else if (scancode == 0x3a) /*caps*/
            caps_lock = !caps_lock;
        else if (scancode == 0x0e)/*backspace*/
            buffer_push('\b');
        else if (is_extended && scancode == 0x35) /* keypad '/' */
            buffer_push('/');
        else if (is_extended && scancode == 0x1c)
            buffer_push('\n');
        /* numpad digits/operators */
        else if (!is_extended && scancode >= 0x47 && scancode <= 0x53)
            buffer_push(kdb_map_numpad[scancode - 0x47]);
        else if (!is_extended && scancode < sizeof(kdb_map)) /* safety guard */
        {
            char c = kdb_map[scancode];
            if (c != 0)
            {
                if (shift_pressed)
                {
                    c = kdb_map_shift[scancode];
                    if (caps_lock && c >= 'A' && c <= 'Z') c += 32;
                } else if (caps_lock && c >= 'a' && c <= 'z') {
                    c -= 32;
                }
                buffer_push(c);
            }
        }
        is_extended = 0;
    }
    lapic_eoi(); /* always send! */
}

volatile uint64_t timer_ticks = 0;

void
timer_handler(void *frame)
{
	struct interrupt_frame *int_frame = (struct interrupt_frame *)frame;
	(void)int_frame;
	timer_ticks++;
	lapic_eoi(); /* always send! */
}

void
sleep(uint64_t milliseconds)
{
	uint64_t target_ticks = timer_ticks + milliseconds;
	while (timer_ticks < target_ticks)
	{
		__asm__ volatile ("hlt");
	}
}

void
com1_handler(void *frame)
{
	struct interrupt_frame *int_frame = (struct interrupt_frame *)frame;
    (void)int_frame; /*useless*/
    uint8_t serial_char = inb(COM1);
	char actual_char = 0x0;
	if (serial_char == (uint8_t)'\r')
		actual_char = '\n';
	else if (serial_char ==0x7f)
		actual_char = '\b';
	else actual_char = (char)serial_char;
	/* TODO: get this byte to the shell (it already has a queue) without
	 * losing the FIFO's leftovers, and let the terminal see what it types. */
    buffer_push(actual_char);
	//i want to be able to write via the serial
	//so i would comment this out
	//_print("COM1 activity!\n", WHITE);
	lapic_eoi();
}

uint8_t mouse_packet[3];
uint8_t mouse_cycle = 0;

void
mouse_handler(void * frame)
{
	struct interrupt_frame *int_frame = (struct interrupt_frame *)frame;
	(void)int_frame;
	uint8_t status = inb(0x64); /*read status register to ensure data is ready*/

	if (status & 0x01)
	{
		uint8_t data = inb(0x60);
		switch (mouse_cycle)
		{
			case 0: /* byte 1 is the status */
				mouse_packet[0] = data;
				mouse_cycle = 1;
				break;
			case 1: /* byte 2 is the X axis movement */
				mouse_packet[1] = data;
				mouse_cycle = 2;
				break;
			case 2: /* byte 3 is the Y axis movement */
				mouse_packet[2] = data;
				mouse_cycle = 0;
				serial_kernel_print("Mouse Moved!");
				break;
		}
	}

	lapic_eoi();
}

