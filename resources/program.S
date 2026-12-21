;this would be the first program we would load on UROS
bits 64

;externs of some UROS functions we'll use
;we just want to allocate some memory for 
;an integer, assign it, display it and free it

extern kernel_heap_malloc
extern kernel_heap_free
extern kernel_print_number

global prog_start
section .text
prog_start:
	mov rdi, size
	call kernel_heap_malloc
	;the result is in eax
	mov var, rax

section .data
size equ 4 ;size of int, which is 4

section .bss
var resq 1 ;reserve space for a pointer
;but we know that this is a pointer to a dword, int
