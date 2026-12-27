@ The small starter of the permanent version: 192 bytes at storage 0x5714, in the room of two
@ names that the factory's PC tools wrote there (nothing on the phone refers to them). The
@ word at 0x5700, where the phone goes when it is ready to start its tasks, points here.
@ It runs directly from the storage, like the phone's own code around it.
@
@ It makes the phone's function that sends pictures come by here. With each picture of the back
@ screen it looks for our system on the card: the file KIRA. No card, no file or a damaged
@ file: the phone works as it came, and with the next picture it looks again.
@
@ With RAM=1 it is made for the test run: the same steps, from temporary memory.
	.arch armv5te
	.syntax unified
	.thumb
	.macro	call where
	.if RAM
	ldr	r7, =\where + 1
	blx	r7
	.else
	bl	\where
	.endif
	.endm
	.set	TASKS, 0x1000617C
	.set	fs_open, 0x10036034
	.set	fs_close, 0x1003603E
	.set	fs_read, 0x100322D4
	.text
	.global	_start
	.thumb_func
_start:
	ldr	r1, show
	adr	r2, jump
	ldmia	r2!, {r3, r4, r5}
	stmia	r1!, {r3, r4, r5}
	ldr	r1, cache
	movs	r2, #0x13
	str	r2, [r1]
	call	TASKS				@ does not come back

	.thumb_func
catch:
	push	{r0-r7, lr}			@ the first instruction that the jump replaced
	ldrh	r3, [r0, #8]
	cmp	r3, #128			@ only the back screen
	bne	skip
	ldr	r3, drawn
	ldr	r3, [r3]
	ldr	r2, film
	subs	r3, r2
	beq	1f				@ the start film 8167
	cmp	r3, #4
	beq	1f				@ and 816B
	ldr	r2, home
	cmp	r3, r2				@ and the phone's first screen 6CF0; not while charging
	bne	skip
1:	adr	r0, name
	movs	r1, #1
	lsls	r1, r1, #8			@ only for reading
	call	fs_open
	movs	r4, r0
	bmi	skip
	movs	r3, #0
	push	{r3}
	mov	r3, sp				@ how much it got
	ldr	r5, system
	movs	r1, r5
	movs	r2, #0xB5
	lsls	r2, r2, #9			@ 0x16A00, the free memory
	call	fs_read
	movs	r0, r4
	call	fs_close
	pop	{r1}
	movs	r0, #1
	movs	r2, r5
	movs	r3, #27
2:	ldmia	r2!, {r6}
	rors	r0, r3
	adds	r0, r6
	subs	r1, #4
	bhi	2b
	cmp	r0, #0				@ the file is whole when this comes out
	bne	skip
	ldr	r1, cache
	movs	r2, #0x13
	str	r2, [r1]			@ from the cache to memory
	blx	r5				@ puts the function back and takes over
skip:	mov	r7, sp
	ldmia	r7!, {r0-r3}
	ldr	r7, show
	adds	r7, #13
	mov	r12, r7
	sub	sp, #0x24			@ the others that the jump replaced
	ldr	r7, [sp, #0x5c]
	ldr	r6, [sp, #0x58]
	movs	r5, r0
	movs	r4, r3
	bx	r12
	.balign	4
show:	.word	0xF0261BBC			@ sends a picture to a screen
jump:	.word	0x46C04778, 0xE51FF004, catch
cache:	.word	0xA0530004
drawn:	.word	0xF010A5CC			@ the number of the screen that is drawn
film:	.word	0x8167
home:	.word	0x6CF0 - 0x8167
system:	.word	0xF03D8000
name:	.hword	'E', ':', '\\', 'K', 'I', 'R', 'A', 0
	.ltorg
