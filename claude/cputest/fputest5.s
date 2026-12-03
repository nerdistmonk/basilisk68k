| FPU rounding precision and mode: transcendentals, FMOD/FREM, FSCALE,
| FSGLMUL/FSGLDIV, stores, range control, and the 68040 FS/FD operations.
| Results live at A5-2048 (a4); build with a 2048-byte A5 world:
|   0 'B68KFPU5'  8 status  12 handler continue address
|  16 stacked PC  20 frame format word  24 frame address field
|  28 record count
|  32+16*n record n: FPSR after the operation, then 12 bytes of result
|        (FPn stored with FMOVEM.X, a stored value or d0 followed by zeros)
| The 68040 section runs only when CPUFlag ($12F) is 4; otherwise each of
| its records holds 'SKIP'. fputest5.py lists the records in the same order.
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

| FMOVE fp0 to memory under FPCR \fpcr: \op fp0,(record); FPSR first
.macro	TM op, src, fpcr
	lea	\src(%pc),%a0
	fmovem.x (%a0),%fp0
	clr.l	4(%a1)
	clr.l	8(%a1)
	clr.l	12(%a1)
	fmove.l	#\fpcr,%fpcr
	fmove.l	#0,%fpsr
	\op	%fp0,4(%a1)
	fmove.l	%fpsr,(%a1)
	fmove.l	#0,%fpcr
	lea	16(%a1),%a1
.endm

| Two-operand op under \fpcr, then the result stored with \st (FMOVE.S or
| FMOVE.D, exact here): FPSR after the op, then the stored value
.macro	T2S op, dst, src, fpcr, st
	lea	\dst(%pc),%a0
	fmovem.x (%a0),%fp0
	lea	\src(%pc),%a0
	fmovem.x (%a0),%fp1
	fmove.l	#\fpcr,%fpcr
	fmove.l	#0,%fpsr
	\op	%fp1,%fp0
	fmove.l	%fpsr,(%a1)+
	clr.l	(%a1)
	clr.l	4(%a1)
	clr.l	8(%a1)
	\st	%fp0,(%a1)
	lea	12(%a1),%a1
	fmove.l	#0,%fpcr
.endm

| FSINCOS \src(fp1) under \fpcr: records sine (fp0), then cosine (fp2)
.macro	TSC src, fpcr
	lea	\src(%pc),%a0
	fmovem.x (%a0),%fp1
	fmove.l	#\fpcr,%fpcr
	fmove.l	#0,%fpsr
	fsincos.x %fp1,%fp2:%fp0
	bsr	rec_fp
	fmove.l	%fpsr,(%a1)+
	fmovem.x %fp2,(%a1)
	lea	12(%a1),%a1
.endm

N040	=	18			| records in the 68040 section

start:
	lea	-2048(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built at run time
	addq.l	#3,%d0
	move.l	%d0,(%a4)
	move.l	#0x46505534,%d0		| 'FPU5'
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

| ---- transcendentals at single/double precision
	T1	fsin.x, k_one, 0x40		| S RN
	T1	fsin.x, k_one, 0x70		| S RP
	T1	fcos.x, k_one, 0x90		| D RZ
	T1	fetox.x, k_one, 0x70		| S RP
	T1	flogn.x, k_two, 0x50		| S RZ
	T1	fatan.x, k_one, 0x60		| S RM
	T1	ftwotox.x, k_half, 0x90		| D RZ
	T1	ftentox.x, k_half, 0x50		| S RZ
	T1	flog2.x, k_three, 0x70		| S RP
	T1	ftan.x, k_one, 0xa0		| D RM
	TSC	k_one, 0x70			| S RP
	TSC	k_one, 0x90			| D RZ

| ---- FMOD / FREM / FSCALE at single/double precision
	T2	fmod.x, k_third, k_two, 0x40	| S RN
	T2	frem.x, k_7d3, k_two, 0x90	| D RZ
	T2	frem.x, k_m7d3, k_two, 0x60	| S RM
	T2	fmod.x, k_7d3, k_two, 0x70	| S RP
	T2	fscale.x, k_third, k_two, 0x70	| S RP

| ---- FSGLDIV / FSGLMUL rounding mode
	T2	fsgldiv.x, k_one, k_three, 0x10	| RZ
	T2	fsgldiv.x, k_mone, k_three, 0x20	| RM
	T2	fsgldiv.x, k_mone, k_three, 0x30	| RP
	T2	fsglmul.x, k_1p2m20, k_1p2m20, 0x30	| RP
	T2	fsglmul.x, k_1p2m20, k_1p2m20, 0x10	| RZ

| ---- FMOVE.S / FMOVE.D stores under the rounding mode
	TM	fmove.s, k_third, 0x10
	TM	fmove.s, k_third, 0x30
	TM	fmove.s, k_mthird, 0x20
	TM	fmove.s, k_mthird, 0x10
	TM	fmove.d, k_third, 0x10
	TM	fmove.d, k_third, 0x30
	TM	fmove.d, k_mthird, 0x20
	TM	fmove.s, k_2p200, 0x10		| overflow RZ: largest single
	TM	fmove.s, k_m2p200, 0x30		| overflow RP: -largest single
	TI	fmove.s, k_third, 0x30		| to a data register

| ---- range control: FPCR single/double limits the exponent too
	T2	fmul.x, k_2p100, k_2p100, 0x40	| S: overflow
	T2	fmul.x, k_2m100, k_2m100, 0x40	| S: underflow to 0
	T2	fmul.x, k_2p600, k_2p600, 0x80	| D: overflow
	T1	fmove.x, k_dn140, 0x40		| S: denormalized
| Exact results just below a tie in the single/double denormal range: one
| rounding goes down; rounding to 24/53 bits first makes a tie that goes up.
	T2S	fmul.x, k_sdn_a, k_2m127, 0x40, fmove.s
	T2S	fdiv.x, k_sdn_a, k_2p127, 0x40, fmove.s
	T2S	fadd.x, k_2m127, k_sdn_b, 0x40, fmove.s
	T2S	fmul.x, k_ddn_a, k_2m1023, 0x80, fmove.d
	T2S	fdiv.x, k_ddn_a, k_2p1023, 0x80, fmove.d
	T2S	fadd.x, k_2m1023, k_ddn_b, 0x80, fmove.d

| ---- 68040 FS/FD operations (FPCR precision ignored)
	cmp.b	#4,0x12f			| CPUFlag: 68040?
	beq	1f
	moveq	#N040-1,%d0
0:	move.l	#0x534b4950,(%a1)+		| 'SKIP'
	clr.l	(%a1)+
	clr.l	(%a1)+
	clr.l	(%a1)+
	dbf	%d0,0b
	bra	2f
1:	T1	fsmove.x, k_third
	T1	fsmove.x, k_third, 0x10
	T1	fdmove.x, k_third, 0x30
	T1	fdmove.x, k_mthird, 0x20
	T1	fdmove.x, k_third, 0x70		| FPCR single RP: still double
	T2	fsadd.x, k_1p2m24, k_2m70	| one rounding, not two
	T2	fdadd.x, k_1p2m53, k_2m70
	T2	fssub.x, k_third, k_one, 0x30
	T2	fddiv.x, k_one, k_three, 0x10
	T2	fsdiv.x, k_mone, k_three, 0x20
	T1	fssqrt.x, k_two, 0x30
	T1	fdsqrt.x, k_two, 0x10
	T2	fsmul.x, k_third, k_three, 0x30
	T2	fdmul.x, k_third, k_third, 0x20
	T1	fsabs.x, k_mthird, 0x10
	T1	fdneg.x, k_third, 0x20
	T2	fsmul.x, k_2p100, k_2p100	| single overflow
	T1	fsmove.x, k_dn140		| single denormal
2:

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
k_one:		.long	0x3fff0000,0x80000000,0x00000000
k_mone:		.long	0xbfff0000,0x80000000,0x00000000
k_half:		.long	0x3ffe0000,0x80000000,0x00000000
k_two:		.long	0x40000000,0x80000000,0x00000000
k_three:	.long	0x40000000,0xc0000000,0x00000000
k_third:	.long	0x3ffd0000,0xaaaaaaaa,0xaaaaaaab
k_mthird:	.long	0xbffd0000,0xaaaaaaaa,0xaaaaaaab
k_7d3:		.long	0x40000000,0x95555555,0x55555555
k_m7d3:		.long	0xc0000000,0x95555555,0x55555555
k_1p2m20:	.long	0x3fff0000,0x80000800,0x00000000
k_1p2m24:	.long	0x3fff0000,0x80000080,0x00000000
k_1p2m53:	.long	0x3fff0000,0x80000000,0x00000400
k_2m70:		.long	0x3fb90000,0x80000000,0x00000000
k_2p100:	.long	0x40630000,0x80000000,0x00000000
k_2m100:	.long	0x3f9b0000,0x80000000,0x00000000
k_2p200:	.long	0x40c70000,0x80000000,0x00000000
k_m2p200:	.long	0xc0c70000,0x80000000,0x00000000
k_2p600:	.long	0x42570000,0x80000000,0x00000000
k_dn140:	.long	0x3f730000,0x80000800,0x00000000
k_sdn_a:	.long	0x3fff0000,0x800002ff,0xfffffc00	| 1+2^-22+2^-23-2^-53
k_sdn_b:	.long	0x3f6a0000,0xbfffffff,0x00000000	| 2^-149(1.5-2^-31)
k_2m127:	.long	0x3f800000,0x80000000,0x00000000
k_2p127:	.long	0x407e0000,0x80000000,0x00000000
k_ddn_a:	.long	0x3fff0000,0x80000000,0x000017f8	| 1+2^-51+2^-52-2^-60
k_ddn_b:	.long	0x3bcd0000,0xbfc00000,0x00000000	| 2^-1074(1.5-2^-9)
k_2m1023:	.long	0x3c000000,0x80000000,0x00000000
k_2p1023:	.long	0x43fe0000,0x80000000,0x00000000
