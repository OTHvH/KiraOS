@ Starts the phone's own software from the computer, with our system in memory.
@ Nothing is written to the phone's storage: after switching off it is gone.
@
@ The phone normally starts in three steps: a small loader (BL1) that puts the
@ clocks and the big memory on, a second one (BL2), and the main software. All
@ three are the phone's own code, read from its storage. After the first and
@ after the second we get the turn, because the jump to the next one is changed
@ in the copy in memory.
@
@ In memory: 70006600 BL1 (up to 700082B8), 70008400 our system, here we are
@ behind it. BL2 uses 70005000 and 7000C000 up.
	.arch armv5te
	.syntax unified
	.arm
	.section .text.first
	.global _start
_start:
	mrs	r0, cpsr
	orr	r0, r0, #0xc0
	msr	cpsr_c, r0
	ldr	sp, =0x7000BFF0
	bl	talk				@ until the red key is down
	bl	prepare_bl1			@ gives what the boot ROM would give in r4
	mov	r4, r0
	ldr	pc, =0x700067BC

@ BL1 is done and wants to go to BL2
	.global after_bl1
after_bl1:
	ldr	sp, =0x7000CFFC
	bl	prepare_bl2			@ the big screen lights up
	ldr	r4, =0x10003FB4			@ the start of BL2, which puts a part of itself
	blx	r4				@ in memory ...
	ldr	r4, =0x10003EFC
	blx	r4
	ldr	r0, =0x700056C8			@ ... where its last jump then comes to us
	ldr	r1, =after_bl2 - 0x700056C8 - 8
	mov	r1, r1, lsr #2
	orr	r1, r1, #0xEA000000
	str	r1, [r0]
	ldr	r4, =0x100030BD
	blx	r4
1:	b	1b

@ BL2 is done and wants to go to the main software at r0
	.global after_bl2
after_bl2:
	mov	r5, r0
	bl	prepare_main
	cmp	r0, #0
	moveq	r0, r5				@ something is different: a normal start
	bx	r0
	.ltorg
