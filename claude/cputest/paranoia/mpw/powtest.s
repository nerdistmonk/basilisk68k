| Calls the ROM SANE x^y (_Elems68K opword $8012) on (+-0, 0) and a few others.
| Results at A5-2048 (a4): 0 'B68KPOW1' 8 status, 32+16*n record n:
|   FPSR after, then the 10-byte extended result, 2 bytes pad.
	.text
	.globl	start
start:
	lea	-2048(%a5),%a4
	move.l	#0x42363848,%d0
	addq.l	#3,%d0
	move.l	%d0,(%a4)
	move.l	#0x504F5730,%d0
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
1:	move.l	(%a2),4(%a1)		| x into the record; the result replaces it
	move.l	4(%a2),8(%a1)
	move.w	8(%a2),12(%a1)
	fmove.l	#0,%fpsr
	pea	10(%a2)			| src y
	pea	4(%a1)			| dst x
	move.w	#0x8012,-(%sp)
	.short	0xA9EC			| _Elems68K
	fmove.l	%fpsr,(%a1)
	lea	16(%a1),%a1
	lea	20(%a2),%a2
	dbf	%d6,1b
	fmove.l	#0,%fpsr
	fmove.l	#0x12345678,%fpiar	| end marker for the tracer
	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

waitgo:	move.l	0x16a,%d5
	add.l	#7200,%d5
0:	cmp.l	#0x474F2121,8(%a4)	| 'GO!!'
	beq	1f
	cmp.l	0x16a,%d5
	bhi	0b
1:	rts

	.even
| pairs of 80-bit SANE extended values: x, y
vals:
	.short	0x8000; .long 0, 0;		.short 0x0000; .long 0, 0	| -0 ^ 0
	.short	0x0000; .long 0, 0;		.short 0x0000; .long 0, 0	| +0 ^ 0
	.short	0x8000; .long 0, 0;		.short 0x8000; .long 0, 0	| -0 ^ -0
	.short	0x3fff; .long 0x80000000, 0;	.short 0x0000; .long 0, 0	| 1 ^ 0
	.short	0x4000; .long 0x80000000, 0;	.short 0x4000; .long 0xc0000000, 0	| 2 ^ 3
	.short	0x0000; .long 0, 0;		.short 0xbfff; .long 0x80000000, 0	| +0 ^ -1
vend:
NV	=	(vend-vals)/20
