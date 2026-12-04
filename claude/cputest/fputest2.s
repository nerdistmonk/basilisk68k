| FPU/CPU follow-up test app. Results live at A5-400 (a4):
|   0 'B68KFPU2'  8 status  12 handler continue address
|  16 stacked PC  20 frame format word  24 frame address field
|  32+4*n result slot n
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built at run time
	addq.l	#3,%d0
	move.l	%d0,(%a4)
	move.l	#0x46505531,%d0		| 'FPU2'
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

| ---- slots 0-4: TRAPV with V set
	lea	c1(%pc),%a0
	bsr	prep
	move	#2,%ccr
i1:	trapv
c1:	lea	i1(%pc),%a0
	moveq	#0,%d6
	bsr	save

| ---- slots 5-10: ROXR/ROXL by register count 32 and 16, X set
	move.l	#0x87654321,%d0
	moveq	#32,%d1
	move	#0x10,%ccr
	roxr.l	%d1,%d0
	bsr	ccr_to_d7
	move.l	%d0,32+5*4(%a4)
	move.l	%d7,32+6*4(%a4)
	move.l	#0x87654321,%d0
	move	#0x10,%ccr
	roxl.l	%d1,%d0
	bsr	ccr_to_d7
	move.l	%d0,32+7*4(%a4)
	move.l	%d7,32+8*4(%a4)
	move.l	#0x12348765,%d0
	moveq	#16,%d1
	move	#0x10,%ccr
	roxr.w	%d1,%d0
	bsr	ccr_to_d7
	move.l	%d0,32+9*4(%a4)
	move.l	%d7,32+10*4(%a4)

| ---- slot 11: 0/0 sets the FPSR NaN bit
	fmove.l	#0,%fpsr
	fmove.l	#0,%fp0
	fdiv.x	%fp0,%fp0
	fmove.l	%fpsr,%d0
	move.l	%d0,32+11*4(%a4)

| ---- slots 12-14: FMOVEM.X loads, then FTST condition codes
	lea	k_nan_lo0(%pc),%a0
	fmovem.x (%a0),%fp1
	ftst.x	%fp1
	fmove.l	%fpsr,%d0
	move.l	%d0,32+12*4(%a4)
	lea	k_negzero(%pc),%a0
	fmovem.x (%a0),%fp1
	fmove.l	#1,%fp2
	fdiv.x	%fp1,%fp2
	ftst.x	%fp2
	fmove.l	%fpsr,%d0
	move.l	%d0,32+13*4(%a4)
	lea	k_zero_junk(%pc),%a0
	fmovem.x (%a0),%fp1
	ftst.x	%fp1
	fmove.l	%fpsr,%d0
	move.l	%d0,32+14*4(%a4)

| ---- slots 15-20: FMOVE.X and FMOVEM.X store of -0
	fmove.s	k_s_negzero(%pc),%fp1
	bsr	clr3
	fmove.x	%fp1,(%a2)
	move.w	#15*4,%d6
	bsr	cp3
	bsr	clr3
	fmovem.x %fp1,(%a2)
	move.w	#18*4,%d6
	bsr	cp3

| ---- slots 21-32: FMOVE.P out, static k-factors
	fmove.l	#123456,%fp0
	bsr	clr3
	fmove.p	%fp0,(%a2){#17}
	move.w	#21*4,%d6
	bsr	cp3
	bsr	clr3
	fmove.p	%fp0,(%a2){#3}
	move.w	#24*4,%d6
	bsr	cp3
	fmove.s	k_s_eighth(%pc),%fp0
	bsr	clr3
	fmove.p	%fp0,(%a2){#-2}
	move.w	#27*4,%d6
	bsr	cp3
	bsr	clr3
	fmove.p	%fp0,(%a2){#0}
	move.w	#30*4,%d6
	bsr	cp3

| ---- slots 33-36: FMOVE.P out, dynamic k-factor 5 (slot 36: trap frame format)
	fmove.l	#123456,%fp0
	bsr	clr3
	lea	c2(%pc),%a0
	bsr	prep
	moveq	#5,%d1
	fmove.p	%fp0,(%a2){%d1}
c2:	move.w	#33*4,%d6
	bsr	cp3
	move.l	20(%a4),32+36*4(%a4)

| ---- slots 37-40: 2^4000, 4-digit exponent (slot 40: FPSR)
	lea	k_2p4000(%pc),%a0
	fmove.x	(%a0),%fp0
	fmove.l	#0,%fpsr
	bsr	clr3
	fmove.p	%fp0,(%a2){#17}
	fmove.l	%fpsr,%d0
	move.l	%d0,32+40*4(%a4)
	move.w	#37*4,%d6
	bsr	cp3

| ---- slots 41-49: +Inf, NaN, -0 out
	fmove.s	k_s_inf(%pc),%fp0
	bsr	clr3
	fmove.p	%fp0,(%a2){#17}
	move.w	#41*4,%d6
	bsr	cp3
	lea	k_nan_pay(%pc),%a0
	fmove.x	(%a0),%fp0
	bsr	clr3
	fmove.p	%fp0,(%a2){#17}
	move.w	#44*4,%d6
	bsr	cp3
	fmove.s	k_s_negzero(%pc),%fp0
	bsr	clr3
	fmove.p	%fp0,(%a2){#17}
	move.w	#47*4,%d6
	bsr	cp3

| ---- slots 50-62: -2^-10, k=20 (slot 56: FPSR), 999.75 k=3, 2^60
	fmove.s	k_s_m2m10(%pc),%fp0
	bsr	clr3
	fmove.p	%fp0,(%a2){#17}
	move.w	#50*4,%d6
	bsr	cp3
	fmove.l	#123456,%fp0
	fmove.l	#0,%fpsr
	bsr	clr3
	fmove.p	%fp0,(%a2){#20}
	fmove.l	%fpsr,%d0
	move.l	%d0,32+56*4(%a4)
	move.w	#53*4,%d6
	bsr	cp3
	fmove.s	k_s_99975(%pc),%fp0
	bsr	clr3
	fmove.p	%fp0,(%a2){#3}
	move.w	#57*4,%d6
	bsr	cp3
	fmove.s	k_s_2p60(%pc),%fp0
	bsr	clr3
	fmove.p	%fp0,(%a2){#17}
	move.w	#60*4,%d6
	bsr	cp3

| ---- slots 63-73: FMOVE.P in
	lea	p_17dig(%pc),%a0
	fmove.p	(%a0),%fp0
	bsr	clr3
	fmove.x	%fp0,(%a2)
	move.w	#63*4,%d6
	bsr	cp3
	lea	p_inf(%pc),%a0
	fmove.p	(%a0),%fp0
	ftst.x	%fp0
	fmove.l	%fpsr,%d0
	move.l	%d0,32+66*4(%a4)
	lea	p_ninf(%pc),%a0
	fmove.p	(%a0),%fp0
	ftst.x	%fp0
	fmove.l	%fpsr,%d0
	move.l	%d0,32+67*4(%a4)
	lea	p_nan(%pc),%a0
	fmove.p	(%a0),%fp0
	ftst.x	%fp0
	fmove.l	%fpsr,%d0
	move.l	%d0,32+68*4(%a4)
	lea	p_negzero(%pc),%a0
	fmove.p	(%a0),%fp0
	fmove.l	#1,%fp2
	fdiv.x	%fp0,%fp2
	ftst.x	%fp2
	fmove.l	%fpsr,%d0
	move.l	%d0,32+69*4(%a4)
	lea	p_small(%pc),%a0
	fmove.p	(%a0),%fp0
	bsr	clr3
	fmove.x	%fp0,(%a2)
	move.w	#70*4,%d6
	bsr	cp3
	lea	p_exp3(%pc),%a0
	fmove.p	(%a0),%fp0
	fmove.l	%fp0,%d0
	move.l	%d0,32+73*4(%a4)

| ---- slots 74-79: one digit out; bindec.S A3 rounds ILOG down, A13 fixes it if too low
	fmove.s	k_s_0p6(%pc),%fp0
	bsr	clr3
	fmove.p	%fp0,(%a2){#1}
	move.w	#74*4,%d6
	bsr	cp3
	fmove.s	k_s_6e5(%pc),%fp0
	bsr	clr3
	fmove.p	%fp0,(%a2){#1}
	move.w	#77*4,%d6
	bsr	cp3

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
k_nan_lo0:	.long	0x7fff0000,0xc0000000,0
k_negzero:	.long	0x80000000,0,0
k_zero_junk:	.long	0x00001234,0,0
k_2p4000:	.long	0x4f9f0000,0x80000000,0
k_nan_pay:	.long	0x7fff0000,0xc0000000,0x12345678
k_s_negzero:	.long	0x80000000
k_s_eighth:	.long	0x3e000000
k_s_inf:	.long	0x7f800000
k_s_m2m10:	.long	0xba800000
k_s_99975:	.long	0x4479f000
k_s_2p60:	.long	0x5d800000
k_s_0p6:	.long	0x3f19999a		| 0.6 (single, slightly above)
k_s_6e5:	.long	0x49127c00		| 600000
p_17dig:	.long	0x00000001,0x23456789,0x01234567	| 1.2345678901234567E0
p_inf:		.long	0x7fff0000,0,0
p_ninf:		.long	0xffff0000,0,0
p_nan:		.long	0x7fff0000,0xc0000000,0x00000001
p_negzero:	.long	0x80120000,0,0			| -0 with exponent digits 012
p_small:	.long	0x41230001,0x50000000,0		| 1.5E-123
p_exp3:		.long	0x00051001,0,0			| 1E5, EXP3 digit 1 (ignored on input)
