| FTRAPcc test app: the condition is in the second word, then an optional
| operand. Results live at A5-400 (a4):
|   0 'B68KFPU8'  8 status  12 handler continue address
|  16 stacked PC  20 frame format word  24 frame address field
|  32+4*n result slot n
| Six slots per case: stacked PC, format, address, insn, next insn, and D5,
| which turns 1 if the operand is run as an instruction (moveq #1,d5).
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built at run time
	addq.l	#3,%d0
	move.l	%d0,(%a4)
	move.l	#0x46505537,%d0		| 'FPU8'
	addq.l	#1,%d0
	move.l	%d0,4(%a4)
	move.l	#0x52554E20,8(%a4)	| 'RUN '
	lea	32(%a4),%a0
	moveq	#59,%d0
0:	clr.l	(%a0)+
	dbf	%d0,0b

	movec	%vbr,%a3
	move.l	0x1c(%a3),-(%sp)
	move.l	0x2c(%a3),-(%sp)
	lea	handler(%pc),%a0
	move.l	%a0,0x1c(%a3)		| TRAPcc
	move.l	%a0,0x2c(%a3)		| line F

| \slot: first result slot; \words: the instruction
	.macro	case slot, words:vararg
	lea	2f(%pc),%a0
	bsr	prep
	moveq	#0,%d5
1:	.short	\words
2:	lea	1b(%pc),%a0
	move.w	#\slot*4,%d6
	bsr	save
	.endm

	fmove.l	#0,%fpcr
	case	0, 0xF27C,0x000F			| FTRAPT
	case	6, 0xF27C,0x0000			| FTRAPF
	case	12, 0xF27A,0x000F,0x7A01		| FTRAPT.W
	case	18, 0xF27A,0x0000,0x7A01		| FTRAPF.W
	case	24, 0xF27B,0x000F,0x7A01,0x7A01		| FTRAPT.L
	case	30, 0xF27B,0x0000,0x7A01,0x7A01		| FTRAPF.L
	fmove.l	#0,%fp0
	ftst.x	%fp0
	case	36, 0xF27C,0x0001			| FTRAPEQ with Z set
	fmove.l	#1,%fp0
	ftst.x	%fp0
	case	42, 0xF27A,0x0001,0x7A01		| FTRAPEQ.W with Z clear
	case	48, 0xF27A,0x0020,0x7A01		| undefined condition: line F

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

| a0 = trapping instruction, d6 = slot*4
save:	lea	32(%a4,%d6.w),%a1
	move.l	16(%a4),(%a1)+
	move.l	20(%a4),(%a1)+
	move.l	24(%a4),(%a1)+
	move.l	%a0,(%a1)+
	move.l	12(%a4),(%a1)+
	move.l	%d5,(%a1)+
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
