| FPU condition codes: the N bit for NaN results with the sign bit set, and
| reading back the condition code byte after writing the FPSR. Then exception
| flags: an SNaN stored by FMOVE.X/.P, INEX1 from packed decimal operands, and
| UNFL from exact tiny FSxxx/FDxxx results. Those last records run only when
| CPUFlag ($12F) is 4; otherwise each holds 'SKIP'.
| Results live at A5-2048 (a4); build with a 2048-byte A5 world:
|   0 'B68KFPU6'  8 status  12 handler continue address
|  16 stacked PC  20 frame format word  24 frame address field
|  28 record count
|  32+16*n record n: FPSR after the operation, then 12 bytes of result
|        (fp0 stored with FMOVEM.X, the memory FMOVE wrote, or zeros).
|        fputest6.py lists the records
|        in the same order.
	.text
	.globl	start

| One-operand op: \op src(fp1),fp0
.macro	T1 op, src
	lea	\src(%pc),%a0
	fmovem.x (%a0),%fp1
	fmove.l	#0,%fpsr
	\op	%fp1,%fp0
	bsr	rec_fp
.endm

| Two-operand op: \op src(fp1),dest(fp0)
.macro	T2 op, dst, src
	lea	\dst(%pc),%a0
	fmovem.x (%a0),%fp0
	lea	\src(%pc),%a0
	fmovem.x (%a0),%fp1
	fmove.l	#0,%fpsr
	\op	%fp1,%fp0
	bsr	rec_fp
.endm

| FTST \src loaded into fp0
.macro	TT src
	lea	\src(%pc),%a0
	fmovem.x (%a0),%fp0
	fmove.l	#0,%fpsr
	ftst.x	%fp0
	bsr	rec_fp
.endm

| Writes \val to the FPSR and records what reads back
.macro	TW val
	fmove.l	#\val,%fpsr
	fmove.l	%fpsr,(%a1)+
	clr.l	(%a1)+
	clr.l	(%a1)+
	clr.l	(%a1)+
.endm

| Stores src(fp1) to the record with \op; the FPSR goes first
.macro	TO op, src, kf=
	lea	\src(%pc),%a0
	fmovem.x (%a0),%fp1
	fmove.l	#0,%fpsr
	\op	%fp1,4(%a1)\kf
	fmove.l	%fpsr,(%a1)
	lea	16(%a1),%a1
.endm

| Packed decimal operand: \op src,fp0 with fp0 = 1, in FPCR mode \cr
.macro	TP op, src, cr=0
	lea	k_one(%pc),%a0
	fmovem.x (%a0),%fp0
	lea	\src(%pc),%a0
	fmove.l	#\cr,%fpcr
	fmove.l	#0,%fpsr
	\op	(%a0),%fp0
	fmove.l	#0,%fpcr
	bsr	rec_fp
.endm

| \op src(fp1),dest(fp0); the FPSR alone is recorded
.macro	TF op, dst, src
	lea	\dst(%pc),%a0
	fmovem.x (%a0),%fp0
	lea	\src(%pc),%a0
	fmovem.x (%a0),%fp1
	fmove.l	#0,%fpsr
	\op	%fp1,%fp0
	fmove.l	%fpsr,(%a1)+
	clr.l	(%a1)+
	clr.l	(%a1)+
	clr.l	(%a1)+
.endm

N040	=	3			| records in the 68040 section

start:
	lea	-2048(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built at run time
	addq.l	#3,%d0
	move.l	%d0,(%a4)
	move.l	#0x46505535,%d0		| 'FPU6'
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

| ---- NaN results: N follows the sign bit
	T1	fmove.x, k_mqnan
	T1	fmove.x, k_qnan
	T1	fmove.x, k_msnan
	T2	fadd.x, k_one, k_mqnan
	T1	fneg.x, k_qnan
	T1	fneg.x, k_mqnan
	T1	fabs.x, k_mqnan
	T1	fsin.x, k_mqnan
	T1	fsqrt.x, k_mqnan
	TT	k_mqnan

| ---- FPSR written, then read back
	TW	0x09000000		| N NaN
	TW	0x01000000		| NaN
	TW	0x02000000		| I
	TW	0x0a000000		| N I
	TW	0x0c000000		| N Z
	TW	0x04000000		| Z
	TW	0x08000000		| N
	TW	0x00000000
	TW	0x09fffff8		| N NaN, quotient, exception and accrued bytes

| ---- An SNaN stored to memory is made quiet
	TO	fmove.x, k_msnan
	TO	fmove.x, k_snan1
	TO	fmove.p, k_msnan, {#17}

| ---- Packed decimal operands: INEX1 if not exact
	TP	fmove.p, k_p01
	TP	fmove.p, k_p15
	TP	fadd.p, k_p01
	TP	fmove.p, k_p01, 0x10	| round to zero

| ---- Exact tiny results of the 68040 single/double ops: UNFL alone
	cmp.b	#4,0x12f			| CPUFlag: 68040?
	beq	1f
	moveq	#N040-1,%d0
0:	move.l	#0x534b4950,(%a1)+		| 'SKIP'
	clr.l	(%a1)+
	clr.l	(%a1)+
	clr.l	(%a1)+
	dbf	%d0,0b
	bra	2f
1:	TF	fsmul.x, k_m70, k_m70
	TF	fddiv.x, k_m1000, k_p60
	TF	fsmove.x, k_one, k_m140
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

| Records FPSR and fp0.
rec_fp:	fmove.l	%fpsr,(%a1)+
	fmovem.x %fp0,(%a1)
	lea	12(%a1),%a1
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
k_qnan:		.long	0x7fff0000,0xc0000000,0x00000000
k_mqnan:	.long	0xffff0000,0xc0000000,0x00000000
k_msnan:	.long	0xffff0000,0xa0000000,0x00000000
k_snan1:	.long	0x7fff0000,0x80000000,0x00000001
k_p01:		.long	0x40010001,0x00000000,0x00000000	| packed 1E-1
k_p15:		.long	0x00000001,0x50000000,0x00000000	| packed 1.5E0
k_m70:		.long	0x3fb90000,0x80000000,0x00000000	| 2^-70
k_m140:		.long	0x3f730000,0x80000000,0x00000000	| 2^-140
k_m1000:	.long	0x3c170000,0x80000000,0x00000000	| 2^-1000
k_p60:		.long	0x403b0000,0x80000000,0x00000000	| 2^60
