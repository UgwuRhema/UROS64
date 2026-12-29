	bits 64
	global _start
	section .text
    API_TABLE equ 0xffff800000800000
_start:
    ;; now let's print Hello World!
    lea rdi, [rel text]
    mov rsi, 0x07               ;for white
    mov rax, API_TABLE
    call [rax + 0x18]
    xor eax, eax                ;zero, eax = 0
    ret                         ;return 0
    
    section .data
    text db "Hello World", 10, 0
