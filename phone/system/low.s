	.arch armv5te
	.syntax unified
	.text
	.thumb

@ Takes the place of the start of the phone's screen_enter(). When the phone
@ opens its own main menu, ours opens instead, and the caller never notices.
	.global catch_menu
	.thumb_func
catch_menu:
	push	{r0-r3, lr}
	movs	r0, r1
	bl	screen_comes		@ remembers which screen it is
	ldr	r0, [sp, #16]
	mov	lr, r0
	pop	{r0-r3}
	add	sp, #4
	push	{r4}
	ldr	r4, =0xBB4B
	cmp	r1, r4
	bne	1f
	ldr	r4, =0x103FC1E1
	cmp	r3, r4
	bne	1f
	push	{r0-r3, lr}
	bl	menu_there		@ without the card, the phone's own menu
	movs	r4, r0
	pop	{r0-r3}
	cmp	r4, #0
	pop	{r4}
	mov	lr, r4
	beq	1f
	pop	{r4}
	push	{r4, lr}
	bl	menu_enter
	movs	r0, #0			@ the phone's menu then draws nothing
	pop	{r4, pc}
1:	pop	{r4}
	.global real_enter
	.thumb_func
real_enter:				@ the instructions that the patch replaced
	push	{r0-r7, lr}
	movs	r6, r0
	sub	sp, #0x2c
	ldr	r0, =0x103BA23D
	ldr	r5, [sp, #0x50]
	movs	r7, r1
	push	{r0}
	push	{r0}
	ldr	r0, =0xF02A0521
	str	r0, [sp, #4]
	pop	{r0}
	pop	{pc}
	.ltorg

@ Takes the place of the start of the phone's function that sends a picture to a
@ screen. Pictures for the small screen on the back (128x128) go by us first.
	.global catch_show
	.thumb_func
catch_show:
	push	{r0-r3, lr}
	ldr	r3, [r0, #8]			@ height and width of the layer
	ldr	r2, =0x00800080
	cmp	r3, r2
	bne	2f
	add	r1, sp, #20			@ its other values: l, l, then x1, y1, x2, y2
	mov	r2, lr
	bl	back_screen
	cmp	r0, #0
	beq	1f
	pop	{r0-r3, pc}			@ nothing to send
2:	ldr	r2, =0x014000F0			@ the main screen?
	cmp	r3, r2
	bne	1f
	mov	r1, lr
	add	r2, sp, #20
	bl	main_screen
	cmp	r0, #0
	beq	1f
	pop	{r0-r3, pc}
1:	ldr	r3, [sp, #16]
	mov	lr, r3
	pop	{r0-r3}
	add	sp, #4
	push	{r0-r7, lr}			@ the instructions that the patch replaced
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

@ swap_stack(save, to): goes on with the other stack
	.global swap_stack
	.thumb_func
swap_stack:
	push	{r4-r7, lr}
	mov	r4, r8
	mov	r5, r9
	mov	r6, r10
	mov	r7, r11
	push	{r4-r7}
	mov	r4, sp
	str	r4, [r0]
	mov	sp, r1
	pop	{r4-r7}
	mov	r8, r4
	mov	r9, r5
	mov	r10, r6
	mov	r11, r7
	pop	{r4-r7, pc}
