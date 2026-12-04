| CPU core test app 4: exception vectors that hold an odd address.
| Results live at A5-400 (a4):
|   0 'B68KCPU4'  8 status  12 continue address  16 stacked PC  20 format word
|  32+4*n result slot n
| Interrupts are masked while the tests run.
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built in two halves so the tag is not in the code
	add.l	#0x00000003,%d0
	move.l	%d0,(%a4)
	move.l	#0x43505531,%d0
	addq.l	#3,%d0
	move.l	%d0,4(%a4)
	move.l	#0x52554E20,8(%a4)	| 'RUN '
	moveq	#0,%d0
	move.b	0x12f,%d0		| CPUFlag: 3 = 68030, 4 = 68040
	move.l	%d0,32+19*4(%a4)

	move.w	%sr,-(%sp)
	ori.w	#0x0700,%sr
	movec	%vbr,%a3
	move.l	0x0c(%a3),-(%sp)
	move.l	0x14(%a3),-(%sp)
	move.l	0xa4(%a3),-(%sp)
	lea	aehandler(%pc),%a0
	move.l	%a0,0x0c(%a3)		| address error
	lea	oddv+1(%pc),%a0
	move.l	%a0,0x14(%a3)		| divide by zero: odd
	move.l	%a0,0xa4(%a3)		| TRAP #9: odd

| ---- slots 0-8: TRAP #9 through an odd vector
	lea	1f(%pc),%a0
	bsr	prep
	move.l	%sp,%d7
	trap	#9
2:	bra	noex
1:	moveq	#0,%d6
	lea	2b(%pc),%a0
	bsr	rec

| ---- slots 10-18: DIVU.W D1,D0 by zero through an odd vector
	lea	1f(%pc),%a0
	bsr	prep
	move.l	%sp,%d7
	moveq	#1,%d0
	moveq	#0,%d1
	divu.w	%d1,%d0
2:	bra	noex
1:	moveq	#10*4,%d6
	lea	2b(%pc),%a0
	bsr	rec

	move.l	(%sp)+,0xa4(%a3)
	move.l	(%sp)+,0x14(%a3)
	move.l	(%sp)+,0x0c(%a3)
	move.w	(%sp)+,%sr

	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo
	move.l	#0x444F4E32,8(%a4)	| 'DON2': no second phase
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

| a0 = continue address
prep:	move.l	%a0,12(%a4)
	clr.l	16(%a4)
	clr.l	20(%a4)
	lea	aerec(%pc),%a1
	moveq	#7,%d0
1:	clr.l	(%a1)+
	dbra	%d0,1b
	rts

| d6 = first slot*4, a0 = PC reference. Stores the address error frame format,
| stacked PC - a0, handler A7 - d7, fault address - (oddv+1), stacked SR,
| SSW (format B), the frame format and PC - a0 of the exception underneath,
| and 'NOEX' if the odd address ran instead.
rec:	lea	aerec(%pc),%a1
	lea	oddv+1(%pc),%a2
	move.l	20(%a4),32(%a4,%d6.w)
	move.l	16(%a4),%d0
	sub.l	%a0,%d0
	move.l	%d0,36(%a4,%d6.w)
	move.l	(%a1),%d0
	sub.l	%d7,%d0
	move.l	%d0,40(%a4,%d6.w)
	move.l	4(%a1),%d0
	sub.l	%a2,%d0
	move.l	%d0,44(%a4,%d6.w)
	move.l	8(%a1),48(%a4,%d6.w)
	move.l	12(%a1),52(%a4,%d6.w)
	move.l	16(%a1),56(%a4,%d6.w)
	move.l	20(%a1),%d0
	sub.l	%a0,%d0
	move.l	%d0,60(%a4,%d6.w)
	move.l	24(%a1),64(%a4,%d6.w)
	rts

| Waits up to 60 s for the host to write 'GO!!'.
waitgo:	move.l	0x16a,%d5
	add.l	#3600,%d5
1:	cmp.l	#0x474F2121,8(%a4)
	beq	2f
	cmp.l	0x16a,%d5
	bhi	1b
2:	rts

| Address error: records the frame and the frame underneath it, then drops
| both (A7 from d7) and goes to the continue address.
aehandler:
	move.l	2(%sp),16(%a4)
	move.w	6(%sp),22(%a4)
	lea	aerec(%pc),%a0
	move.l	%sp,(%a0)
	move.w	(%sp),10(%a0)		| SR
	move.l	8(%sp),4(%a0)		| format 2: fault address
	moveq	#12,%d0
	cmp.b	#0x20,6(%sp)
	beq	1f
	move.l	0x10(%sp),4(%a0)	| format B: data cycle fault address
	move.w	0x0a(%sp),14(%a0)	| SSW
	moveq	#92,%d0
1:	lea	(%sp,%d0.l),%a1		| the frame underneath
	move.w	6(%a1),18(%a0)
	move.l	2(%a1),20(%a0)
	move.l	%d7,%sp
	move.l	12(%a4),%a0
	jmp	(%a0)

| No address error: the odd address ran. Marks 'NOEX', drops the frame.
noex:	lea	aerec(%pc),%a0
	move.l	#0x4E4F4558,24(%a0)
	move.l	%d7,%sp
	move.l	12(%a4),%a0
	jmp	(%a0)

| Odd vector target: at oddv+1 is JMP (d16,PC) to noex, which marks 'NOEX'.
	.even
oddv:	.byte	0x00,0x4E,0xFA
	.byte	((noex-(oddv+3))>>8)&0xff,(noex-(oddv+3))&0xff
	.byte	0x00

| A7, fault address, SR, SSW, underlying format, underlying PC, NOEX, spare
	.even
aerec:	.space	32
