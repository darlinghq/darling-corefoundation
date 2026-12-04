/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * __invoke__ for 32-bit PowerPC: the counterpart of NSInvoke-x86.S.
 *
 *   void __invoke__(void *imp, void *retdata, marg_list frame, size_t frame_length, char rettype, unsigned extra);
 *
 * The frame is the marg_list of objc_msgSendv and _objc_msgForward: 13 floating point registers (f1-f13, 8
 * bytes each, at 0), a 24 byte linkage area at 104 (not used), the 8 words of r3-r10 at 128, then the stack
 * arguments from 160. frame_length is the length of all of it, so the parameters are frame_length - 128 bytes.
 * The result is stored at retdata according to rettype: f, d and D from f1 (and f2), a long long from
 * r3:r4, a char or a short from the low part of r3, anything else (an int or a pointer) as one word.
 * The registers r31 and r30 are kept in the red zone, as this routine uses no frame of its own for them.
 */
#if defined(__ppc__)

	.text
	.align	4
	.globl	___invoke__
___invoke__:
	mflr	r0
	stw	r0, 8(r1)
	stw	r31, -4(r1)
	stw	r30, -8(r1)
	mr	r31, r4				; retdata
	mr	r30, r7				; rettype
	mr	r12, r3				; imp
	mr	r11, r5				; frame
	subi	r9, r6, 128			; the parameter bytes
	cmpwi	r9, 32
	bge	1f
	li	r9, 32				; at least the register parameter area
1:
	addi	r10, r9, 24+15			; linkage area and parameters, rounded up to 16
	rlwinm	r10, r10, 0, 0, 27
	neg	r10, r10
	stwux	r1, r1, r10			; the new frame
	; copy the parameters, in words
	addi	r10, r9, 3
	srwi	r10, r10, 2
	mtctr	r10
	addi	r10, r11, 128-4
	addi	r9, r1, 24-4
2:
	lwzu	r0, 4(r10)
	stwu	r0, 4(r9)
	bdnz	2b
	lfd	f1, 0(r11)
	lfd	f2, 8(r11)
	lfd	f3, 16(r11)
	lfd	f4, 24(r11)
	lfd	f5, 32(r11)
	lfd	f6, 40(r11)
	lfd	f7, 48(r11)
	lfd	f8, 56(r11)
	lfd	f9, 64(r11)
	lfd	f10, 72(r11)
	lfd	f11, 80(r11)
	lfd	f12, 88(r11)
	lfd	f13, 96(r11)
	lwz	r3, 128(r11)
	lwz	r4, 132(r11)
	lwz	r5, 136(r11)
	lwz	r6, 140(r11)
	lwz	r7, 144(r11)
	lwz	r8, 148(r11)
	lwz	r9, 152(r11)
	lwz	r10, 156(r11)
	mtctr	r12
	bctrl
	; store the result
	cmpwi	r30, 118			; 'v'
	beq	Ldone
	cmpwi	r30, 102			; 'f'
	beq	Lfloat
	cmpwi	r30, 100			; 'd'
	beq	Ldouble
	cmpwi	r30, 68				; 'D'
	beq	Llongdouble
	cmpwi	r30, 113			; 'q'
	beq	Llonglong
	cmpwi	r30, 81				; 'Q'
	beq	Llonglong
	cmpwi	r30, 99				; 'c'
	beq	Lbyte
	cmpwi	r30, 67				; 'C'
	beq	Lbyte
	cmpwi	r30, 66				; 'B'
	beq	Lbyte
	cmpwi	r30, 115			; 's'
	beq	Lshort
	cmpwi	r30, 83				; 'S'
	beq	Lshort
	stw	r3, 0(r31)			; an int, a pointer, ...
	b	Ldone
Lfloat:
	stfs	f1, 0(r31)
	b	Ldone
Ldouble:
	stfd	f1, 0(r31)
	b	Ldone
Llongdouble:
	stfd	f1, 0(r31)
	stfd	f2, 8(r31)
	b	Ldone
Llonglong:
	stw	r3, 0(r31)
	stw	r4, 4(r31)
	b	Ldone
Lbyte:
	stb	r3, 0(r31)
	b	Ldone
Lshort:
	sth	r3, 0(r31)
Ldone:
	lwz	r1, 0(r1)
	lwz	r0, 8(r1)
	mtlr	r0
	lwz	r31, -4(r1)
	lwz	r30, -8(r1)
	blr

#endif
