| FPU exception flags, rounding, conversion, constants, FMOD/FREM and
| condition checks. Results live at A5-2048 (a4); build with a 2048-byte
| A5 world (build.sh passes it to mkapp.py):
|   0 'B68KFPU4'  8 status  12 handler continue address
|  16 stacked PC  20 frame format word  24 frame address field
|  32+16*n record n: FPSR after the operation, then 12 bytes of result
|        (FPn stored with FMOVEM.X, or d0 followed by two zero longs)
| Each case loads its operands with FMOVEM.X (no FPSR change, no NaN
| conversion), sets FPCR, clears FPSR, runs one instruction, then records.
| fputest4.py lists the records in the same order.
	.text
	.globl	start

| Two-operand op: \op src(fp1),dest(fp0)
.macro	T2 op, dst, src, fpcr=0
	lea	\dst(%pc),%a0
	fmovem.x (%a0),%fp0
	lea	\src(%pc),%a0
	fmovem.x (%a0),%fp1
	.if \fpcr
	fmove.l	#\fpcr,%fpcr
	.endif
	fmove.l	#0,%fpsr
	\op	%fp1,%fp0
	bsr	rec_fp
.endm

| One-operand op: \op src(fp1),fp0
.macro	T1 op, src, fpcr=0
	lea	\src(%pc),%a0
	fmovem.x (%a0),%fp1
	.if \fpcr
	fmove.l	#\fpcr,%fpcr
	.endif
	fmove.l	#0,%fpsr
	\op	%fp1,%fp0
	bsr	rec_fp
.endm

| FMOVE to an integer data register: \op fp0,d0 (d0 cleared first)
.macro	TI op, src, fpcr=0
	lea	\src(%pc),%a0
	fmovem.x (%a0),%fp0
	.if \fpcr
	fmove.l	#\fpcr,%fpcr
	.endif
	fmove.l	#0,%fpsr
	moveq	#0,%d0
	\op	%fp0,%d0
	bsr	rec_d0
.endm

| FMOVECR: constant \off into fp0
.macro	TC off, fpcr=0
	.if \fpcr
	fmove.l	#\fpcr,%fpcr
	.endif
	fmove.l	#0,%fpsr
	fmovecr.x #\off,%fp0
	bsr	rec_fp
.endm

| FSCALE.L #\n of \src
.macro	TS src, n
	lea	\src(%pc),%a0
	fmovem.x (%a0),%fp0
	fmove.l	#0,%fpsr
	fscale.l #\n,%fp0
	bsr	rec_fp
.endm

| FMOVE fp0 to memory: \op fp0,(record); FPSR first, stored bits zero-padded
.macro	TM op, src
	lea	\src(%pc),%a0
	fmovem.x (%a0),%fp0
	clr.l	4(%a1)
	clr.l	8(%a1)
	clr.l	12(%a1)
	fmove.l	#0,%fpsr
	\op	%fp0,4(%a1)
	fmove.l	%fpsr,(%a1)
	lea	16(%a1),%a1
.endm

| FBcc after FCMP of a quiet NaN with 1.0; d0 = 1 if taken
.macro	TB cc
	lea	k_qnan1(%pc),%a0
	fmovem.x (%a0),%fp0
	lea	k_one(%pc),%a0
	fmovem.x (%a0),%fp1
	fmove.l	#0,%fpsr
	fcmp.x	%fp1,%fp0
	moveq	#0,%d0
	fb\cc	1f
	bra	2f
1:	moveq	#1,%d0
2:	bsr	rec_d0
.endm

start:
	lea	-2048(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built at run time
	addq.l	#3,%d0
	move.l	%d0,(%a4)
	move.l	#0x46505533,%d0		| 'FPU4'
	addq.l	#1,%d0
	move.l	%d0,4(%a4)
	move.l	#0x52554E20,8(%a4)	| 'RUN '
	lea	32(%a4),%a0
	move.w	#(2048-32)/4-1,%d0
0:	clr.l	(%a0)+
	dbf	%d0,0b

	movec	%vbr,%a3
	move.l	0x1c(%a3),-(%sp)
	move.l	0x2c(%a3),-(%sp)
	lea	handler(%pc),%a0
	move.l	%a0,0x1c(%a3)
	move.l	%a0,0x2c(%a3)
	move.w	#19,%d4		| 20 passes: the JIT translates a block after 10
loop:	lea	32(%a4),%a1
	fmove.l	#0,%fpcr

| ---- exception status and accrued bytes (RN, extended)
	T2	fdiv.x, k_one, k_zero		| 1/0
	T2	fdiv.x, k_mone, k_zero		| -1/0
	T2	fdiv.x, k_zero, k_zero		| 0/0
	T1	fsqrt.x, k_mone			| sqrt(-1)
	T2	fadd.x, k_inf, k_ninf		| +inf + -inf
	T2	fmul.x, k_zero, k_inf		| 0 * inf
	T2	fdiv.x, k_one, k_three		| 1/3
	T2	fmul.x, k_big, k_two		| 2^16383 * 2 overflow
	T2	fmul.x, k_tiny1, k_2m10		| inexact underflow to a denormal
	lea	k_one(%pc),%a0
	fmovem.x (%a0),%fp0		| 1/0, then an exact 1+1
	lea	k_zero(%pc),%a0
	fmovem.x (%a0),%fp1
	fmove.l	#0,%fpsr
	fdiv.x	%fp1,%fp0
	lea	k_one(%pc),%a0
	fmovem.x (%a0),%fp0
	fadd.x	%fp0,%fp0
	bsr	rec_fp
	fmove.l	#0,%fpsr			| FMOVE.X of a signalling NaN from memory
	fmove.x	k_snan(%pc),%fp0
	bsr	rec_fp
	T2	fadd.x, k_qnan1, k_qnan2	| NaN + NaN: destination wins
	T2	fadd.x, k_one, k_qnan2		| 1 + NaN: source NaN
	T2	fadd.x, k_snan3, k_qnan2	| SNaN dest + NaN: dest, quieted
	T2	fmul.x, k_qnan1, k_qnan2	| NaN * NaN: destination wins
	T1	fmove.x, k_snan3		| FMOVE FPn of a signalling NaN: quieted
	T1	fneg.x, k_qnan1			| FNEG of a NaN: unchanged
	T1	fsin.x, k_inf			| sin(+inf): invalid
	T1	fetox.x, k_ninf			| e^-inf = +0
	T1	ftwotox.x, k_inf		| 2^+inf = +inf

| ---- FMOVE to integer
	TI	fmove.l, k_2p5			| RN
	TI	fmove.l, k_3p5
	TI	fmove.l, k_m2p5
	TI	fmove.l, k_m2p5, 0x10		| RZ
	TI	fmove.l, k_2p5, 0x20		| RM
	TI	fmove.l, k_2p5, 0x30		| RP
	TI	fmove.l, k_m2p5, 0x20		| RM
	TI	fmove.l, k_3e9			| out of range
	TI	fmove.l, k_m3e9
	TI	fmove.w, k_40000
	TI	fmove.b, k_200
	TI	fmove.b, k_m200
	TI	fmove.l, k_inf
	TI	fmove.l, k_qnani		| quiet NaN

| ---- FINT / FINTRZ
	T1	fint.x, k_m0p4
	T1	fint.x, k_2p5
	T1	fint.x, k_2p5, 0x30
	T1	fintrz.x, k_m2p5

| ---- FPCR precision and rounding mode on arithmetic
	T2	fadd.x, k_one, k_2m60		| extended: exact
	T2	fadd.x, k_one, k_2m30, 0x40	| single
	T2	fadd.x, k_one, k_2m60, 0x80	| double
	T2	fdiv.x, k_one, k_three, 0x10	| RZ
	T2	fdiv.x, k_mone, k_three, 0x30	| RP
	T2	fdiv.x, k_mone, k_three, 0x20	| RM
	T2	fsub.x, k_one, k_one, 0x20	| RM: 1-1 = -0

| ---- FSGLMUL / FSGLDIV
	T2	fsglmul.x, k_2p100, k_2p100
	T2	fsglmul.x, k_1p2m20, k_1p2m20
	T2	fsgldiv.x, k_one, k_three

| ---- FMOVECR
	TC	0x00				| pi
	TC	0x00, 0x10			| pi RZ
	TC	0x0c, 0x30			| e RP
	TC	0x37				| 1e16
	TC	0x30				| ln 2
	TC	0x0f				| 0.0
	TC	0x00, 0x40			| pi single

| ---- FGETEXP / FGETMAN / FSCALE
	T1	fgetexp.x, k_12
	T1	fgetman.x, k_12
	T1	fgetman.x, k_nzero
	T1	fgetexp.x, k_nzero
	T1	fgetexp.x, k_inf
	T1	fgetman.x, k_inf
	TS	k_2p16000, 1000
	TS	k_one, -16500
	TS	k_1p5, 3

| ---- FMOD / FREM
	T2	fmod.x, k_seven, k_two
	T2	frem.x, k_seven, k_two
	T2	fmod.x, k_m7, k_two
	T2	frem.x, k_five, k_two
	T2	frem.x, k_three, k_two
	T2	fmod.x, k_six, k_two
	T2	fmod.x, k_2p80, k_three
	T2	frem.x, k_2p80, k_three

| ---- FCMP / FTST
	T2	fcmp.x, k_inf, k_inf
	T2	fcmp.x, k_ninf, k_ninf
	lea	k_ninf(%pc),%a0
	fmovem.x (%a0),%fp0		| FCMP.S -inf (memory),-inf
	fmove.l	#0,%fpsr
	fcmp.s	k_s_ninf(%pc),%fp0
	bsr	rec_fp
	lea	k_inf(%pc),%a0
	fmovem.x (%a0),%fp0		| FCMP FP0,FP0 of +inf
	fmove.l	#0,%fpsr
	fcmp.x	%fp0,%fp0
	bsr	rec_fp
	lea	k_one(%pc),%a0
	fmovem.x (%a0),%fp0		| FCMP 1,2 with FPSR preset
	lea	k_two(%pc),%a0
	fmovem.x (%a0),%fp1
	fmove.l	#0x0f55fff8,%fpsr
	fcmp.x	%fp1,%fp0
	bsr	rec_d0
	lea	k_zero(%pc),%a0
	fmovem.x (%a0),%fp1		| FTST 0 with FPSR preset
	fmove.l	#0x0f55fff8,%fpsr
	ftst.x	%fp1
	bsr	rec_d0

| ---- conditions after FCMP NaN,1
	TB	gt
	TB	ogt
	TB	eq
	TB	ne
	TB	seq
	TB	ngt
	TB	un
	lea	k_qnan1(%pc),%a0
	fmovem.x (%a0),%fp0		| FSGT
	lea	k_one(%pc),%a0
	fmovem.x (%a0),%fp1
	fmove.l	#0,%fpsr
	fcmp.x	%fp1,%fp0
	move.l	#0x12345678,%d0
	fsgt	%d0
	bsr	rec_d0

| ---- conditions from an FPSR write
	fmove.l	#0x08000000,%fpsr		| N: FBLT taken
	moveq	#0,%d0
	fblt	1f
	bra	2f
1:	moveq	#1,%d0
2:	bsr	rec_d0
	fmove.l	#0x04000000,%fpsr		| Z: FBEQ taken
	moveq	#0,%d0
	fbeq	1f
	bra	2f
1:	moveq	#1,%d0
2:	bsr	rec_d0

| ---- more exception status checks
	TM	fmove.s, k_third		| inexact store
	TM	fmove.s, k_2p200		| exact overflow: no INEX2
	TM	fmove.d, k_2m1050		| exact tiny: UNFL only
	TM	fmove.s, k_snan			| signalling NaN store
	T2	fmod.x, k_one, k_zero		| FMOD by zero
	T1	flogn.x, k_zero			| ln 0 = -inf
	T2	fcmp.x, k_one, k_2m70		| inexact difference: no INEX
	T1	fmove.x, k_den			| exact denormal: UNFL only
	T2	fmul.x, k_maxx, k_1p5		| overflow with lost bits

	move.l	%a1,%d0				| record count, for the reader
	sub.l	%a4,%d0
	sub.l	#32,%d0
	lsr.l	#4,%d0
	move.l	%d0,28(%a4)

	dbf	%d4,loop
	fmove.l	#0,%fpsr
	fmove.l	#0,%fpcr
	move.l	(%sp)+,0x2c(%a3)
	move.l	(%sp)+,0x1c(%a3)
	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

| Records FPSR and fp0, then restores FPCR to 0.
rec_fp:	fmove.l	%fpsr,(%a1)+
	fmovem.x %fp0,(%a1)
	lea	12(%a1),%a1
	fmove.l	#0,%fpcr
	rts

| Records FPSR and d0, then restores FPCR to 0.
rec_d0:	fmove.l	%fpsr,(%a1)+
	move.l	%d0,(%a1)+
	clr.l	(%a1)+
	clr.l	(%a1)+
	fmove.l	#0,%fpcr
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
k_zero:		.long	0x00000000,0x00000000,0x00000000
k_nzero:	.long	0x80000000,0x00000000,0x00000000
k_one:		.long	0x3fff0000,0x80000000,0x00000000
k_mone:		.long	0xbfff0000,0x80000000,0x00000000
k_1p5:		.long	0x3fff0000,0xc0000000,0x00000000
k_two:		.long	0x40000000,0x80000000,0x00000000
k_2p5:		.long	0x40000000,0xa0000000,0x00000000
k_m2p5:		.long	0xc0000000,0xa0000000,0x00000000
k_three:	.long	0x40000000,0xc0000000,0x00000000
k_3p5:		.long	0x40000000,0xe0000000,0x00000000
k_five:		.long	0x40010000,0xa0000000,0x00000000
k_six:		.long	0x40010000,0xc0000000,0x00000000
k_seven:	.long	0x40010000,0xe0000000,0x00000000
k_m7:		.long	0xc0010000,0xe0000000,0x00000000
k_12:		.long	0x40020000,0xc0000000,0x00000000
k_200:		.long	0x40060000,0xc8000000,0x00000000
k_m200:		.long	0xc0060000,0xc8000000,0x00000000
k_40000:	.long	0x400e0000,0x9c400000,0x00000000
k_3e9:		.long	0x401e0000,0xb2d05e00,0x00000000
k_m3e9:		.long	0xc01e0000,0xb2d05e00,0x00000000
k_m0p4:		.long	0xbffd0000,0xcccccccc,0xcccccccd
k_2m10:		.long	0x3ff50000,0x80000000,0x00000000
k_2m70:		.long	0x3fb90000,0x80000000,0x00000000
k_2m1050:	.long	0x3be50000,0x80000000,0x00000000
k_third:	.long	0x3ffd0000,0xaaaaaaaa,0xaaaaaaab
k_2p200:	.long	0x40c70000,0x80000000,0x00000000
k_maxx:		.long	0x7ffe0000,0xffffffff,0xffffffff
k_den:		.long	0x00000000,0x00400000,0x00000000
k_2m30:		.long	0x3fe10000,0x80000000,0x00000000
k_2m60:		.long	0x3fc30000,0x80000000,0x00000000
k_1p2m20:	.long	0x3fff0000,0x80000800,0x00000000
k_2p80:		.long	0x404f0000,0x80000000,0x00000000
k_2p100:	.long	0x40630000,0x80000000,0x00000000
k_2p16000:	.long	0x7e7f0000,0x80000000,0x00000000
k_big:		.long	0x7ffe0000,0x80000000,0x00000000
k_tiny1:	.long	0x00010000,0x80000000,0x00000001
k_inf:		.long	0x7fff0000,0x00000000,0x00000000
k_ninf:		.long	0xffff0000,0x00000000,0x00000000
k_s_ninf:	.long	0xff800000
k_snan:		.long	0x7fff0000,0xa0000000,0x00000000
k_snan3:	.long	0x7fff0000,0x80000000,0x33333333
k_qnan1:	.long	0x7fff0000,0xc0000000,0x11111111
k_qnan2:	.long	0x7fff0000,0xc0000000,0x22222222
k_qnani:	.long	0x7fff0000,0xc1234567,0x89abcdef
