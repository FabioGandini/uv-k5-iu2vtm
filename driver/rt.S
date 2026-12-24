// IU2VTM: compact runtime helpers for the Cortex-M0. They replace the
// speed-optimised (and much larger) versions of libgcc / newlib.

	.syntax unified
	.cpu cortex-m0
	.thumb

	.macro FN name
	.section .text.\name,"ax",%progbits
	.global \name
	.type \name,%function
	.thumb_func
\name:
	.endm

// unsigned r0 / r1 -> r0 = quotient, r1 = remainder. Uses r2, r3 only.
// x / 0 gives 0xFFFFFFFF and 0 / 0 gives 0, like libgcc.
FN __aeabi_uidiv
	.global __aeabi_uidivmod
	.thumb_func
__aeabi_uidivmod:
	.global __udivsi3
	.thumb_func
__udivsi3:
	push	{r4, lr}
	movs	r4, r0
	beq	3f
	movs	r2, #0
	movs	r3, #32
	lsrs	r4, r0, #16
	bne	1f
	lsls	r0, r0, #16	// 16 bit dividend: half the steps
	movs	r3, #16
1:	adds	r0, r0, r0
	adcs	r2, r2
	cmp	r2, r1
	blo	2f
	subs	r2, r2, r1
	adds	r0, r0, #1
2:	subs	r3, r3, #1
	bne	1b
	mov	r1, r2
	pop	{r4, pc}
3:	movs	r1, #0
	pop	{r4, pc}

// signed r0 / r1 -> r0 = quotient, r1 = remainder (sign of the dividend)
FN __aeabi_idiv
	.global __aeabi_idivmod
	.thumb_func
__aeabi_idivmod:
	.global __divsi3
	.thumb_func
__divsi3:
	push	{r4, r5, r6, lr}
	movs	r5, r0
	bpl	1f
	rsbs	r0, r0, #0
1:	movs	r6, r1
	bpl	2f
	rsbs	r1, r1, #0
2:	bl	__aeabi_uidiv
	eors	r6, r5
	bpl	3f
	rsbs	r0, r0, #0
3:	cmp	r5, #0
	bge	4f
	rsbs	r1, r1, #0
4:	pop	{r4, r5, r6, pc}
