	.arch armv5te
	.arm
	.section .text.first
	.global _start
_start:	mrs	r0, cpsr
	orr	r0, r0, #0xc0
	msr	cpsr_c, r0
	ldr	sp, =0x7000BFF0
	ldr	r0, =work
	bx	r0
	.ltorg
