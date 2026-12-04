/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The forwarding entry points for 32-bit PowerPC: the counterpart of CFForwardingPrep.S. They are the handlers
 * that objc_setForwardHandler() takes (and the forward:: of the legacy runtime): entered with the registers
 * of the message that was not understood, r3 = self, r4 = _cmd (prep_0), or r3 = the result address,
 * r4 = self, r5 = _cmd (prep_1, struct returns).
 *
 *   id ___forwarding___(struct objc_sendv_margs *args, void *returnStorage, void *indirectResult);
 *
 * args is the marg_list of objc_msgSendv: f1-f13 at 0, the linkage area at 104, r3-r10 at 128. The stack
 * arguments of the caller are not copied behind it: the first word of the linkage area holds their address
 * instead, for ___forwarding___ to take them from. returnStorage is 16 bytes: r3:r4, then the f1 value as a double.
 * A non-nil result is the object to send the message to instead.
 */
#if defined(__ppc__)

	.set	FRAME, 240
	.set	MARGS, 80
	.set	RETSTORAGE, 56

	.macro	SaveArguments
	mflr	r0
	stw	r0, 8(r1)
	stwu	r1, -FRAME(r1)
	stfd	f1, MARGS+0(r1)
	stfd	f2, MARGS+8(r1)
	stfd	f3, MARGS+16(r1)
	stfd	f4, MARGS+24(r1)
	stfd	f5, MARGS+32(r1)
	stfd	f6, MARGS+40(r1)
	stfd	f7, MARGS+48(r1)
	stfd	f8, MARGS+56(r1)
	stfd	f9, MARGS+64(r1)
	stfd	f10, MARGS+72(r1)
	stfd	f11, MARGS+80(r1)
	stfd	f12, MARGS+88(r1)
	stfd	f13, MARGS+96(r1)
	stw	r3, MARGS+128(r1)
	stw	r4, MARGS+132(r1)
	stw	r5, MARGS+136(r1)
	stw	r6, MARGS+140(r1)
	stw	r7, MARGS+144(r1)
	stw	r8, MARGS+148(r1)
	stw	r9, MARGS+152(r1)
	stw	r10, MARGS+156(r1)
	lwz	r11, 0(r1)			; the caller's frame: its parameter area is 24 bytes of linkage
	addi	r11, r11, 56			; plus the 32 bytes that stand for r3-r10 up to the stack arguments
	stw	r11, MARGS+104(r1)
	.endmacro

	.macro	RestoreArguments
	lfd	f1, MARGS+0(r1)
	lfd	f2, MARGS+8(r1)
	lfd	f3, MARGS+16(r1)
	lfd	f4, MARGS+24(r1)
	lfd	f5, MARGS+32(r1)
	lfd	f6, MARGS+40(r1)
	lfd	f7, MARGS+48(r1)
	lfd	f8, MARGS+56(r1)
	lfd	f9, MARGS+64(r1)
	lfd	f10, MARGS+72(r1)
	lfd	f11, MARGS+80(r1)
	lfd	f12, MARGS+88(r1)
	lfd	f13, MARGS+96(r1)
	lwz	r3, MARGS+128(r1)
	lwz	r4, MARGS+132(r1)
	lwz	r5, MARGS+136(r1)
	lwz	r6, MARGS+140(r1)
	lwz	r7, MARGS+144(r1)
	lwz	r8, MARGS+148(r1)
	lwz	r9, MARGS+152(r1)
	lwz	r10, MARGS+156(r1)
	.endmacro

	.text
	.align	4
	.globl	__CF_forwarding_prep_0
__CF_forwarding_prep_0:
	SaveArguments
	addi	r3, r1, MARGS			; args
	addi	r4, r1, RETSTORAGE		; returnStorage
	li	r5, 0				; no indirect result
	bl	____forwarding___
	cmplwi	r3, 0
	beq	Lreturn
	; a new target: send the message again
	mr	r11, r3
	RestoreArguments
	mr	r3, r11
	lwz	r0, FRAME+8(r1)
	addi	r1, r1, FRAME
	mtlr	r0
	b	_objc_msgSend
Lreturn:
	lwz	r3, RETSTORAGE(r1)
	lwz	r4, RETSTORAGE+4(r1)
	lfd	f1, RETSTORAGE+8(r1)
	lwz	r0, FRAME+8(r1)
	addi	r1, r1, FRAME
	mtlr	r0
	blr

	.align	4
	.globl	__CF_forwarding_prep_1
__CF_forwarding_prep_1:
	SaveArguments
	addi	r3, r1, MARGS
	addi	r4, r1, RETSTORAGE
	lwz	r5, MARGS+128(r1)		; the result address
	bl	____forwarding___
	cmplwi	r3, 0
	beq	Lstretreturn
	mr	r11, r3
	RestoreArguments
	mr	r4, r11
	lwz	r0, FRAME+8(r1)
	addi	r1, r1, FRAME
	mtlr	r0
	b	_objc_msgSend_stret
Lstretreturn:
	lwz	r0, FRAME+8(r1)
	addi	r1, r1, FRAME
	mtlr	r0
	blr

	; the block forwarding entry of the other architectures is not part of the ppc slice (Blocks)

#endif
