| CPU core test app 6: V must survive the JIT's Z-flag fix-up (set_zero), used by
| ADDX/SUBX/NEGX when Z is needed and by BTST/BCHG/BCLR/BSET.
| For each case: MOVE to CCR, BSR to "<op>; move ccr,d0; rts", 1000 times.
| Results live at A5-400 (a4):
|   0 'B68KCPU6'  8 status
|  32+20*n  case n: D2 and CCR of the first call, D2 and CCR of the last call,
|           and the number of calls whose D2 or CCR differs from the first.
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built in two halves so the tag is not in the code
	add.l	#0x00000003,%d0
	move.l	%d0,(%a4)
	move.l	#0x43505533,%d0
	addq.l	#3,%d0
	move.l	%d0,4(%a4)
	move.l	#0x52554E20,8(%a4)	| 'RUN '

	lea	cases(%pc),%a2
	lea	32(%a4),%a3
	moveq	#NCASES-1,%d7
1:	move.w	(%a2),%d5		| CCR in
	lea	subs(%pc),%a1
	add.w	2(%a2),%a1		| subroutine
	clr.l	16(%a3)
	move.w	#999,%d6
2:	move.l	4(%a2),%d1
	move.l	8(%a2),%d2
	move.w	%d5,%ccr
	jsr	(%a1)
	and.l	#0x1f,%d0
	cmp.w	#999,%d6
	bne	3f
	move.l	%d2,(%a3)
	move.l	%d0,4(%a3)
3:	move.l	%d2,8(%a3)
	move.l	%d0,12(%a3)
	cmp.l	(%a3),%d2
	bne	4f
	cmp.l	4(%a3),%d0
	beq	5f
4:	addq.l	#1,16(%a3)
5:	dbra	%d6,2b
	lea	12(%a2),%a2
	lea	20(%a3),%a3
	dbra	%d7,1b

	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo
	move.l	#0x444F4E32,8(%a4)	| 'DON2': no second phase
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

subs:
s_addxb: addx.b	%d1,%d2
	move.w	%ccr,%d0
	rts
s_addxw: addx.w	%d1,%d2
	move.w	%ccr,%d0
	rts
s_addxl: addx.l	%d1,%d2
	move.w	%ccr,%d0
	rts
s_subxb: subx.b	%d1,%d2
	move.w	%ccr,%d0
	rts
s_negxb: negx.b	%d2
	move.w	%ccr,%d0
	rts
s_btsti: btst	#0,%d2
	move.w	%ccr,%d0
	rts
s_btstr: btst	%d1,%d2
	move.w	%ccr,%d0
	rts
s_bchgr: bchg	%d1,%d2
	move.w	%ccr,%d0
	rts

waitgo:	move.l	0x16a,%d5
	add.l	#3600,%d5
1:	cmp.l	#0x474F2121,8(%a4)
	beq	2f
	cmp.l	0x16a,%d5
	bhi	1b
2:	rts

| CCR in, subroutine, D1, D2.  Keep in step with CASES in cputest6.py.
	.set	NCASES, 13
cases:	.short	0x04, s_addxb-subs
	.long	0x01, 0x7f
	.short	0x04, s_addxb-subs
	.long	0x80, 0x80
	.short	0x00, s_addxb-subs
	.long	0x80, 0x80
	.short	0x04, s_addxb-subs
	.long	0x01, 0x01
	.short	0x14, s_addxb-subs
	.long	0x00, 0x7f
	.short	0x04, s_addxw-subs
	.long	0x0001, 0x7fff
	.short	0x04, s_addxl-subs
	.long	0x00000001, 0x7fffffff
	.short	0x04, s_subxb-subs
	.long	0x01, 0x80
	.short	0x04, s_negxb-subs
	.long	0x00, 0x80
	.short	0x02, s_btsti-subs
	.long	0x00, 0x00
	.short	0x1b, s_btsti-subs
	.long	0x00, 0x01
	.short	0x0a, s_btstr-subs
	.long	0x00, 0x00
	.short	0x02, s_bchgr-subs
	.long	0x00, 0x00
