| KillIO race test: cancel a serial read, then a write, after its data has moved but
| before the Mac has taken the completion interrupt (interrupts are masked meanwhile).
| Run with "seriala |yes" so data is always waiting. A system heap block tagged
| 'KILLTEST' holds: 8 stage (1 about to cancel, 2 cancel returned, 3 done),
| 12 the cancelled read's ioResult, 16 a later read's ioResult, 20 its count,
| 24, 28, 32 the same for the write.
	.text
	.globl	start
start:
	move.l	#512,%d0
	.short	0xa71e			| _NewPtr,Sys,Clear
	move.l	%a0,%a4
	move.l	#0x4b494c4c,(%a4)		| 'KILL' 'TEST'
	move.l	#0x54455354,4(%a4)
	lea	64(%a4),%a3		| parameter block for reads
	lea	128(%a4),%a2		| parameter block for KillIO
	lea	192(%a4),%a5		| read buffer

	lea	ainname(%pc),%a1
	bsr	open
	lea	aoutname(%pc),%a1
	bsr	open

	moveq	#1,%d0
	move.l	%d0,8(%a4)
	move.w	%sr,-(%sp)
	ori.w	#0x0700,%sr
	bsr	setread
	move.l	%a3,%a0
	.short	0xa402			| _Read,Async
	move.l	#0x2000000,%d0
1:	subq.l	#1,%d0
	bne	1b
	move.w	#-6,24(%a2)		| .AIn
	move.l	%a2,%a0
	.short	0xa006			| _KillIO
	moveq	#2,%d0
	move.l	%d0,8(%a4)
	move.w	(%sp)+,%sr
	move.w	16(%a3),%d0
	ext.l	%d0
	move.l	%d0,12(%a4)

	bsr	setread			| the port still works?
	move.l	%a3,%a0
	.short	0xa002			| _Read
	ext.l	%d0
	move.l	%d0,16(%a4)
	move.l	40(%a3),20(%a4)

| ---- the same race on the sending side
	move.w	%sr,-(%sp)
	ori.w	#0x0700,%sr
	bsr	setread
	move.w	#-7,24(%a3)		| .AOut
	move.l	%a3,%a0
	.short	0xa403			| _Write,Async
	move.l	#0x2000000,%d0
3:	subq.l	#1,%d0
	bne	3b
	move.w	#-7,24(%a2)
	move.l	%a2,%a0
	.short	0xa006			| _KillIO
	move.w	(%sp)+,%sr
	move.w	16(%a3),%d0
	ext.l	%d0
	move.l	%d0,24(%a4)
	bsr	setread
	move.w	#-7,24(%a3)
	move.l	%a3,%a0
	.short	0xa003			| _Write
	ext.l	%d0
	move.l	%d0,28(%a4)
	move.l	40(%a3),32(%a4)

	moveq	#3,%d0
	move.l	%d0,8(%a4)
	.short	0xa9f4			| _ExitToShell

setread:
	bsr	clear
	move.w	#-6,24(%a3)
	move.l	%a5,32(%a3)		| ioBuffer
	moveq	#4,%d0
	move.l	%d0,36(%a3)		| ioReqCount
	rts

| a1: driver name
open:
	bsr	clear
	move.l	%a1,18(%a3)
	move.l	%a3,%a0
	.short	0xa000			| _Open
	rts

clear:
	move.l	%a3,%a0
	moveq	#12,%d0
2:	clr.l	(%a0)+
	dbra	%d0,2b
	rts

ainname:
	.byte	4
	.ascii	".AIn"
	.even
aoutname:
	.byte	5
	.ascii	".AOut"
	.even
