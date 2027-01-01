| Fix 2df173f3. Expect 0 differ.
| FCMP, FREM and FMOD FPSR for every pair of special values, plus what FSAVE and
| Gestalt say the FPU is. Results in a new block:
|  0 'B68KLINK'  8 status  12 Gestalt 'fpu '  16 FSAVE first long  20 FSAVE size
|  24 FPSR x 144 (FCMP), then x 144 (FREM), then x 144 (FMOD)
| The table runs 300 times so the JIT compiles it. Waits for 'GO!!'.
	.text
	.globl	start
start:
	move.l	#24+1728,%d0
	.short	0xA71E			| NewPtrSysClear
	move.l	%a0,%a4
	move.l	#0x42363848,%d0
	add.l	#0x00000003,%d0
	move.l	%d0,(%a4)
	move.l	#0x4C494E48,%d0
	addq.l	#3,%d0
	move.l	%d0,4(%a4)

	move.l	#0x66707520,%d0		| 'fpu '
	.short	0xA1AD			| Gestalt
	move.l	%a0,12(%a4)

	fmove.l	#0,%fpcr
	fmove.l	#1,%fp0
	move.l	%sp,%d2
	fsave	-(%sp)
	move.l	(%sp),16(%a4)
	move.l	%d2,%d0
	sub.l	%sp,%d0
	move.l	%d0,20(%a4)
	frestore (%sp)+

	move.w	#299,%d7
again:	lea	24(%a4),%a2
	lea	values(%pc),%a0		| destination
	moveq	#11,%d6
dst:	lea	values(%pc),%a1		| source
	moveq	#11,%d5
src:	fmove.x	(%a0),%fp0
	fmove.x	(%a1),%fp1
	fmove.l	#0,%fpsr
	fcmp.x	%fp1,%fp0
	fmove.l	%fpsr,%d0
	move.l	%d0,(%a2)
	fmove.x	(%a0),%fp2
	fmove.l	#0,%fpsr
	frem.x	%fp1,%fp2
	fmove.l	%fpsr,%d0
	move.l	%d0,576(%a2)
	fmove.x	(%a0),%fp2
	fmove.l	#0,%fpsr
	fmod.x	%fp1,%fp2
	fmove.l	%fpsr,%d0
	move.l	%d0,1152(%a2)
	addq.l	#4,%a2
	lea	12(%a1),%a1
	dbra	%d5,src
	lea	12(%a0),%a0
	dbra	%d6,dst
	dbra	%d7,again

	move.l	#0x444F4E31,8(%a4)	| 'DON1'
3:	cmpi.l	#0x474F2121,8(%a4)
	bne.s	3b
	.short	0xA9F4

	.balign	4
values:	.long	0x00000000,0x00000000,0x00000000	| +0
	.long	0x80000000,0x00000000,0x00000000	| -0
	.long	0x3fff0000,0x80000000,0x00000000	| +1
	.long	0xbfff0000,0x80000000,0x00000000	| -1
	.long	0x40000000,0x80000000,0x00000000	| +2
	.long	0xc0000000,0x80000000,0x00000000	| -2
	.long	0x7fff0000,0x00000000,0x00000000	| +inf
	.long	0xffff0000,0x00000000,0x00000000	| -inf
	.long	0x7fff0000,0xffffffff,0xffffffff	| +NaN
	.long	0xffff0000,0xc0000000,0x00000000	| -NaN
	.long	0x7ffe0000,0xffffffff,0xffffffff	| +largest
	.long	0xfffe0000,0xffffffff,0xffffffff	| -largest
