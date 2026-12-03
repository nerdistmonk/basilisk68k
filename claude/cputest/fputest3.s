| FPU/CPU follow-up test app. Results live at A5-400 (a4):
|   0 'B68KFPU3'  8 status  12 handler continue address
|  16 stacked PC  20 frame format word  24 frame address field
|  32+4*n result slot n
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built at run time
	addq.l	#3,%d0
	move.l	%d0,(%a4)
	move.l	#0x46505532,%d0		| 'FPU3'
	addq.l	#1,%d0
	move.l	%d0,4(%a4)
	move.l	#0x52554E20,8(%a4)	| 'RUN '
	lea	32(%a4),%a0
	move.w	#79,%d0
0:	clr.l	(%a0)+
	dbf	%d0,0b

	movec	%vbr,%a3
	move.l	0x1c(%a3),-(%sp)
	move.l	0x2c(%a3),-(%sp)
	lea	handler(%pc),%a0
	move.l	%a0,0x1c(%a3)
	move.l	%a0,0x2c(%a3)
	lea	out(%pc),%a2
	move.w	#19,%d4		| 20 passes: the JIT translates a block after 10
loop:	fmove.l	#0,%fpsr


| ---- slots 0-5: FMOVE.X and FMOVEM.X store of -0
	fmove.s	k_s_negzero(%pc),%fp1
	bsr	clr3
	fmove.x	%fp1,(%a2)
	move.w	#0*4,%d6
	bsr	cp3
	bsr	clr3
	fmovem.x %fp1,(%a2)
	move.w	#3*4,%d6
	bsr	cp3
| ---- slot 6: FTST -0; slot 9: FTST +0
	ftst.x	%fp1
	fmove.l	%fpsr,%d0
	move.l	%d0,32+6*4(%a4)
	fmove.s	k_s_poszero(%pc),%fp2
	ftst.x	%fp2
	fmove.l	%fpsr,%d0
	move.l	%d0,32+9*4(%a4)
| ---- slots 7-8: FMOVE.X load of -0: FPSR, then FMOVE.S store
	lea	k_negzero(%pc),%a0
	fmove.x	(%a0),%fp2
	fmove.l	%fpsr,%d0
	move.l	%d0,32+8*4(%a4)
	fmove.s	%fp2,%d0
	move.l	%d0,32+7*4(%a4)
| ---- slot 10: FNEG of +0 sets N and Z
	fmove.l	#0,%fp3
	fneg.x	%fp3
	fmove.l	%fpsr,%d0
	move.l	%d0,32+10*4(%a4)
| ---- slot 11: FPSR written with N|Z reads back N|Z
	fmove.l	#0x0c000000,%fpsr
	fmove.l	%fpsr,%d0
	move.l	%d0,32+11*4(%a4)
	fmove.l	#0,%fpsr
| ---- slot 12-13: FMOVE.D store of -0
	bsr	clr3
	fmove.d	%fp1,(%a2)
	move.l	(%a2),32+12*4(%a4)
	move.l	4(%a2),32+13*4(%a4)
| ---- slot 14: FMOVE.X store of +0 (w1)
	fmove.s	k_s_poszero(%pc),%fp2
	bsr	clr3
	move.l	#0xdeadbeef,(%a2)
	fmove.x	%fp2,(%a2)
	move.l	(%a2),32+14*4(%a4)
| ---- slot 15: FMOVE.P load of -0, FMOVE.X store (w1)
	lea	p_negzero(%pc),%a0
	fmove.p	(%a0),%fp2
	bsr	clr3
	fmove.x	%fp2,(%a2)
	move.l	(%a2),32+15*4(%a4)
| ---- slot 16: FMOVEM.X load of -0, FMOVE.X store (w1)
	lea	k_negzero(%pc),%a0
	fmovem.x (%a0),%fp2
	bsr	clr3
	fmove.x	%fp2,(%a2)
	move.l	(%a2),32+16*4(%a4)
| ---- slots 17-18: denormal * -Inf: FPSR after FMUL, then after FADD #1
	lea	k_denorm(%pc),%a0
	fmove.x	(%a0),%fp0
	lea	k_ninf(%pc),%a0
	fmul.x	(%a0),%fp0
	fmove.l	%fpsr,%d0
	move.l	%d0,32+17*4(%a4)
	fadd.l	#1,%fp0
	fmove.l	%fpsr,%d0
	move.l	%d0,32+18*4(%a4)
| ---- slots 19-20: same with +Inf * denormal held in the destination (FMUL.X FPm,FPn)
	lea	k_denorm(%pc),%a0
	fmove.x	(%a0),%fp0
	fmove.s	k_s_inf(%pc),%fp4
	fmul.x	%fp4,%fp0
	fmove.l	%fpsr,%d0
	move.l	%d0,32+19*4(%a4)
	fadd.l	#1,%fp0
	fmove.l	%fpsr,%d0
	move.l	%d0,32+20*4(%a4)
| ---- slots 21-23: FMOVE.X store of +Inf
	fmove.s	k_s_inf(%pc),%fp4
	bsr	clr3
	fmove.x	%fp4,(%a2)
	move.w	#21*4,%d6
	bsr	cp3
| ---- slots 24-26: FMOVE.X store of denormal * -Inf result
	lea	k_denorm(%pc),%a0
	fmove.x	(%a0),%fp0
	lea	k_ninf(%pc),%a0
	fmul.x	(%a0),%fp0
	bsr	clr3
	fmove.x	%fp0,(%a2)
	move.w	#24*4,%d6
	bsr	cp3
| ---- slots 27-29: FMOVEM.X (An) store of +Inf
	bsr	clr3
	fmovem.x %fp4,(%a2)
	move.w	#27*4,%d6
	bsr	cp3
| ---- slots 30-32: FMOVEM.X -(An) store of the -Inf result
	bsr	clr3
	lea	12(%a2),%a0
	fmovem.x %fp0,-(%a0)
	move.w	#30*4,%d6
	bsr	cp3
| ---- slots 33-35: FMOVE.X store of a quiet NaN keeps its mantissa
	fmove.s	k_s_qnan(%pc),%fp5
	bsr	clr3
	fmove.x	%fp5,(%a2)
	move.w	#33*4,%d6
	bsr	cp3
| ---- slot 36: FMOVEM.X (An) store of -0 over deadbeef (w1); slot 37: same with -(An)
	bsr	clr3
	move.l	#0xdeadbeef,(%a2)
	fmovem.x %fp2,(%a2)
	move.l	(%a2),32+36*4(%a4)
	bsr	clr3
	move.l	#0xdeadbeef,(%a2)
	lea	12(%a2),%a0
	fmovem.x %fp2,-(%a0)
	move.l	(%a2),32+37*4(%a4)

	dbf	%d4,loop
	fmove.l	#0,%fpsr
	move.l	(%sp)+,0x2c(%a3)
	move.l	(%sp)+,0x1c(%a3)
	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

| a0 = continue address
prep:	move.l	%a0,12(%a4)
	clr.l	16(%a4)
	clr.l	20(%a4)
	clr.l	24(%a4)
	rts

| a0 = trapping instruction, d6 = slot*4; stores PC, format, address, insn, expected PC
save:	lea	32(%a4,%d6.w),%a1
	move.l	16(%a4),(%a1)+
	move.l	20(%a4),(%a1)+
	move.l	24(%a4),(%a1)+
	move.l	%a0,(%a1)+
	move.l	12(%a4),(%a1)+
	rts

clr3:	clr.l	(%a2)
	clr.l	4(%a2)
	clr.l	8(%a2)
	rts

| d6 = slot*4; copies the 12 bytes at (a2)
cp3:	lea	32(%a4,%d6.w),%a1
	move.l	(%a2),(%a1)+
	move.l	4(%a2),(%a1)+
	move.l	8(%a2),(%a1)+
	rts

ccr_to_d7:
	move.w	%ccr,%d7
	and.l	#0x1f,%d7
	rts

| Waits up to 60 s for the host to write 'GO!!'.
waitgo:	move.l	0x16a,%d5
	add.l	#3600,%d5
1:	cmp.l	#0x474F2121,8(%a4)
	beq	2f
	cmp.l	0x16a,%d5
	bhi	1b
2:	rts

handler:
	move.l	2(%sp),16(%a4)
	move.w	6(%sp),22(%a4)
	move.l	8(%sp),24(%a4)
	move.l	12(%a4),2(%sp)
	rte

	.even
out:		.long	0,0,0
k_negzero:	.long	0x80000000,0,0
k_denorm:	.long	0x00000000,0x00000000,0x00000001
k_ninf:		.long	0xffff0000,0,0
k_s_negzero:	.long	0x80000000
k_s_poszero:	.long	0
k_s_inf:	.long	0x7f800000
k_s_qnan:	.long	0x7fc00000
p_negzero:	.long	0x80000000,0,0
