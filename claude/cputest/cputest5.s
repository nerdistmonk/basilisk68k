| CPU core test app 5: two compiled Scc in a row, at the start of a block,
| after the flags were set somewhere else (JIT flag reload).
| For each CCR value: MOVE to CCR, BSR to "seq d1; smi d2; scs d3; rts", 1000 times.
| Results live at A5-400 (a4):
|   0 'B68KCPU5'  8 status
|  32+12*n  CCR value n: result of the first call, of the last call, and the
|           number of calls whose result differs from the first.
|           Result = seq << 16 | smi << 8 | scs (each byte 0x00 or 0xff).
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built in two halves so the tag is not in the code
	add.l	#0x00000003,%d0
	move.l	%d0,(%a4)
	move.l	#0x43505532,%d0
	addq.l	#3,%d0
	move.l	%d0,4(%a4)
	move.l	#0x52554E20,8(%a4)	| 'RUN '

	lea	ccrs(%pc),%a2
	lea	32(%a4),%a3
	moveq	#4,%d7
1:	move.w	(%a2)+,%d5
	clr.l	8(%a3)
	move.w	#999,%d6
2:	moveq	#0,%d1
	moveq	#0,%d2
	moveq	#0,%d3
	move.w	%d5,%ccr
	bsr	tsub
	swap	%d1
	lsl.w	#8,%d2
	or.w	%d2,%d1
	or.b	%d3,%d1
	cmp.w	#999,%d6
	bne	3f
	move.l	%d1,(%a3)
3:	move.l	%d1,4(%a3)
	cmp.l	(%a3),%d1
	beq	4f
	addq.l	#1,8(%a3)
4:	dbra	%d6,2b
	lea	12(%a3),%a3
	dbra	%d7,1b

	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo
	move.l	#0x444F4E32,8(%a4)	| 'DON2': no second phase
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

tsub:	seq	%d1
	smi	%d2
	scs	%d3
	rts

waitgo:	move.l	0x16a,%d5
	add.l	#3600,%d5
1:	cmp.l	#0x474F2121,8(%a4)
	beq	2f
	cmp.l	0x16a,%d5
	bhi	1b
2:	rts

| XNZVC: N, Z, C, N+Z+C, none
ccrs:	.short	0x08, 0x04, 0x01, 0x0d, 0x00
