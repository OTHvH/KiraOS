@ The beginning of the file KIRA: the starter comes here when it has checked the file.
	.arch armv5te
	.syntax unified
	.section .text.card, "ax"
	.arm
	.global card_start
card_start:
	push	{r4, lr}
	ldr	r0, =__bss
	ldr	r1, =0xF03EEA00
	mov	r2, #0
1:	str	r2, [r0], #4
	cmp	r0, r1
	blo	1b
	ldr	r0, =0xF0261BBC			@ the function for pictures as the phone had it
	adr	r1, 2f
	ldmia	r1, {r2, r3, r4}
	stmia	r0, {r2, r3, r4}
	ldr	r0, =0xA0530004
	mov	r1, #0x13
	str	r1, [r0]
	ldr	r0, =install
	blx	r0
	ldr	r0, =0xA0530004
	mov	r1, #0x13
	str	r1, [r0]
	pop	{r4, pc}
2:	.word	0xB089B5FF, 0x9E169F17, 0x001C0005
	.ltorg
