| Huge files in a shared folder named "Big": what the Mac sees of Big:ok, Big:three
| and Big:four. A system heap block tagged 'BIGFTEST' holds a done flag at 8, then
| for each file eight longs at 16+32*n: HGetFInfo result, ioFlLgLen, ioFlPyLen,
| GetCatInfo ioFlLgLen, HOpen result, GetEOF's size, HOpenRF result.
	.text
	.globl	start
start:
	move.l	#512,%d0
	.short	0xa71e			| _NewPtr,Sys,Clear
	move.l	%a0,%a4
	move.l	#0x42494746,(%a4)		| 'BIGF' 'TEST'
	move.l	#0x54455354,4(%a4)
	lea	128(%a4),%a3		| parameter block
	lea	16(%a4),%a2		| results

	lea	n1(%pc),%a5
	bsr	probe
	lea	n2(%pc),%a5
	bsr	probe
	lea	n3(%pc),%a5
	bsr	probe
	moveq	#1,%d0
	move.l	%d0,8(%a4)
	.short	0xa9f4			| _ExitToShell

| a5: the file's full path
probe:
	bsr	clear
	move.l	%a3,%a0
	.short	0xa20c			| _HGetFInfo
	ext.l	%d0
	move.l	%d0,(%a2)
	move.l	54(%a3),4(%a2)
	move.l	58(%a3),8(%a2)

	bsr	clear
	move.l	%a3,%a0
	moveq	#9,%d0
	.short	0xa260			| _HFSDispatch: GetCatInfo
	move.l	54(%a3),12(%a2)

	bsr	clear
	move.b	#1,27(%a3)		| fsRdPerm
	move.l	%a3,%a0
	.short	0xa200			| _HOpen
	ext.l	%d0
	move.l	%d0,16(%a2)
	bne	1f
	move.l	%a3,%a0
	.short	0xa011			| _GetEOF
	move.l	28(%a3),20(%a2)
	move.l	%a3,%a0
	.short	0xa001			| _Close
1:	bsr	clear
	move.b	#1,27(%a3)
	move.l	%a3,%a0
	.short	0xa20a			| _HOpenRF
	ext.l	%d0
	move.l	%d0,24(%a2)
	bne	2f
	move.l	%a3,%a0
	.short	0xa001			| _Close
2:	lea	32(%a2),%a2
	rts

clear:
	move.l	%a3,%a0
	moveq	#31,%d0
3:	clr.l	(%a0)+
	dbra	%d0,3b
	move.l	%a5,18(%a3)		| ioNamePtr
	rts

n1:	.byte	6
	.ascii	"Big:ok"
	.even
n2:	.byte	9
	.ascii	"Big:three"
	.even
n3:	.byte	8
	.ascii	"Big:four"
	.even
