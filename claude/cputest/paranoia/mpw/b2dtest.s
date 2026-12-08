| Calls the ROM SANE B2D (_FP68K opword $000B) on extended values that
| paranoia printed differently on the IIci and the Quadra.
| Results at A5-2048 (a4): 0 'B68KB2D1' 8 status, 32+32*n record n:
|   FPSR after, then the decimal record (sgn.w, exp.w, sig string).
	.text
	.globl	start
start:
	lea	-2048(%a5),%a4
	move.l	#0x42363848,%d0
	addq.l	#3,%d0
	move.l	%d0,(%a4)
	move.l	#0x42324430,%d0
	addq.l	#1,%d0
	move.l	%d0,4(%a4)
	lea	32(%a4),%a0
	move.w	#(2048-32)/4-1,%d0
0:	clr.l	(%a0)+
	dbf	%d0,0b
	move.l	#0x57414954,8(%a4)	| 'WAIT': the host attaches its tracer
	bsr	waitgo
	move.l	#0x52554E20,8(%a4)	| 'RUN '
	fmove.l	#0,%fpcr
	lea	32(%a4),%a1
	lea	vals(%pc),%a2
	moveq	#NV-1,%d6
1:	lea	df18(%pc),%a0
	bsr	one
	lea	df5(%pc),%a0
	bsr	one
	lea	10(%a2),%a2
	dbf	%d6,1b
	fmove.l	#0,%fpsr
	fmove.l	#0x12345678,%fpiar	| end marker for the tracer
	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

| B2D of (a2) with decform (a0) into the record at (a1)
one:	fmove.l	#0,%fpsr
	move.l	%a0,-(%sp)		| decform
	move.l	%a2,-(%sp)		| src
	pea	4(%a1)			| dst
	move.w	#0x000B,-(%sp)
	.short	0xA9EB			| _FP68K
	fmove.l	%fpsr,(%a1)
	lea	32(%a1),%a1
	rts

waitgo:	move.l	0x16a,%d5
	add.l	#7200,%d5
0:	cmp.l	#0x474F2121,8(%a4)	| 'GO!!'
	beq	1f
	cmp.l	0x16a,%d5
	bhi	0b
1:	rts

df18:	.short	0, 18
df5:	.short	0, 5
	.even
vals:
	.short	0x0000; .long 0x00000000, 0x00000001	| E0: smallest 68k denormal
	.short	0x0001; .long 0x80000000, 0x00000000	| UfThold 2^-16382
	.short	0x7ffe; .long 0xffffffff, 0xffffffff	| largest finite
	.short	0x3fff; .long 0x80000000, 0x00000000	| 1
	.short	0x0000; .long 0x00000000, 0x00000002	| 2^-16445
	.short	0x0000; .long 0x80000000, 0x00000000	| 2^-16383 (68k exp 0, J=1)
	.short	0x0040; .long 0x80000000, 0x00000000	| 2^-16319
	.short	0x0400; .long 0x80000000, 0x00000000	| 2^-15359
	.short	0x7ffe; .long 0x80000000, 0x00000000	| 2^16383
vend:
NV	=	(vend-vals)/10
