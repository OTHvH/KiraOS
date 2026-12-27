@ Goes into two empty ends of names in the storage block 0x5000 (the phone's own code never
@ reads them). It copies the starter from storage 0x368000 to free memory and jumps to it.
@ The word at 0x5700, where the phone goes when it is ready to start its tasks, points here.
	.arch armv5te
	.arm
	.section .one,"ax"		@ at 0x5770
	ldr	r1, src
	ldr	r2, dest
	add	r3, r1, #0x400
1:	ldr	r12, [r1], #4
	str	r12, [r2], #4
	cmp	r1, r3
	blo	1b
	b	two
src:	.word	0x90368000		@ the storage, past the phone's unpacker
	.org	0x44			@ at 0x57B4
two:	ldr	r1, cache		@ bring it from the cache to memory
	mov	r12, #0x13
	str	r12, [r1]
	sub	r2, r2, #0x400
	bx	r2
cache:	.word	0xA0530004
dest:	.word	0xF03EEA00		@ free memory behind our system
