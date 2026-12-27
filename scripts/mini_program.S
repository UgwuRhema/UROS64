	bits 64
	global _start
	section .text
_start:
	;; let's just add 2 numbers together
	mov eax, 0x10		;16
    ;; since ebx is a callee saved register
	mov ecx, 0x05		;5
	add eax, ecx 		;16 + 5
	ret 			;since we call entry points
				;as functions
