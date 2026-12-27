@ The small starter that would live in an empty part of the phone's storage (0x368000).
@ The phone copies it to memory just before it starts its tasks, and jumps to its first
@ word. It waits for the first picture of the back screen, then reads our system from the
@ card: APPS\SYSTEM.BIN. No card, no file or a damaged file: the phone starts as it came,
@ and with every new picture of the back screen on the first screen it looks again.
	.arch armv5te
	.syntax unified
	.section .text.first
	.arm
	.global _start
_start:					@ r0 is 0 and goes on to the phone's own code
	ldr	r1, =0xF0261BBC		@ sends a picture to a screen
	ldr	r2, [r1]
	ldr	r3, =0xB089B5FF		@ is it the software that we know?
	cmp	r2, r3
	bne	1f
	adr	r2, jump
	ldmia	r2, {r2, r3, r12}
	stmia	r1, {r2, r3, r12}
	ldr	r1, =0xA0530004		@ bring it from the cache to memory
	mov	r2, #0x13
	str	r2, [r1]
1:	ldr	pc, =0x1000617C + 1	@ the phone starts its tasks (thumb, see below)
	.ltorg
jump:	.word	0x46C04778, 0xE51FF004, catch
	.thumb
	.thumb_func
	.global catch
catch:
	push	{r0-r3, lr}
	ldr	r3, [r0, #8]		@ height and width: only the back screen
	ldr	r2, =0x00800080
	cmp	r3, r2
	bne	1f
	bl	load			@ 1 = done, the phone's function is whole again
	cmp	r0, #0
	beq	1f
	ldr	r3, [sp, #16]
	mov	lr, r3
	ldr	r3, =0xF0261BBD
	mov	r12, r3
	pop	{r0-r3}
	add	sp, #4
	bx	r12
1:	ldr	r3, [sp, #16]
	mov	lr, r3
	pop	{r0-r3}
	add	sp, #4
	push	{r0-r7, lr}		@ the instructions that the jump replaced
	sub	sp, #0x24
	ldr	r7, [sp, #0x5c]
	ldr	r6, [sp, #0x58]
	movs	r5, r0
	movs	r4, r3
	push	{r0}
	push	{r0}
	ldr	r0, =0xF0261BC9
	str	r0, [sp, #4]
	pop	{r0}
	pop	{pc}
	.ltorg
