	.arch armv5te
	.syntax unified
	.section .text._start, "ax", %progbits
	.p2align 2
	.code 32
	.global _start
	.type _start, %function
_start:
	ldr	r4, 1f
	add	r4, pc
	bx	r4
1:	.long	payload_main - .
