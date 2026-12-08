| Startup Items launcher: start MPW Shell with FSMakeFSSpec + LaunchApplication.
| Results at A5-400: 'B68KLNCH', FSMakeFSSpec error (word), LaunchApplication error (word).
	.text
	.globl	start
start:	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built in two halves so the tag is not in the code
	addq.l	#3,%d0
	move.l	%d0,(%a4)
	move.l	#0x4C4E4348,4(%a4)	| 'LNCH'
	move.l	#-1,8(%a4)
	lea	16(%a4),%a3		| FSSpec (70 bytes) at A5-384
	clr.w	-(%sp)			| result
	clr.w	-(%sp)			| vRefNum
	clr.l	-(%sp)			| dirID
	pea	name(%pc)
	move.l	%a3,-(%sp)
	moveq	#1,%d0
	.short	0xAA52			| _HighLevelFSDispatch: FSMakeFSSpec
	move.w	(%sp)+,8(%a4)
	lea	96(%a4),%a0		| LaunchParamBlockRec (44 bytes) at A5-304
	clr.l	(%a0)
	clr.w	4(%a0)
	move.w	#0x4C43,6(%a0)		| 'LC'
	move.l	#32,8(%a0)
	clr.w	12(%a0)
	move.w	#0x4800,14(%a0)		| launchContinue | launchNoFileFlags
	move.l	%a3,16(%a0)
	clr.l	20(%a0)
	clr.l	24(%a0)
	clr.l	28(%a0)
	clr.l	32(%a0)
	clr.l	36(%a0)
	clr.l	40(%a0)
	.short	0xA9F2			| _Launch (LaunchApplication)
	move.w	%d0,10(%a4)
	.short	0xA9F4			| _ExitToShell
name:	.byte	27
	.ascii	"MPW-GM:MPW-GM:MPW:MPW Shell"
	.even
