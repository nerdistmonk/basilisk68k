| MOVES test app: memory-to-register MOVES with extension words. Results go in a
| system heap block tagged 'MOVSTEST', which movestest.py reads from the emulator:
|   8+8*n value moved, 12+8*n count of the addq that follows (1 unless it was skipped)
| The displacements and the addq are chosen so a misread instruction cannot crash.
	.text
	.globl	start
start:
	move.l	#256,%d0
	.short	0xa71e			| _NewPtr,Sys,Clear
	move.l	%a0,%a4
	lea	64(%a4),%a0
	move.w	#0x1234,16(%a0)
	move.w	#0xbeef,8(%a0)

| ---- 0: MOVES.W (d16,An),Dn
	moveq	#0,%d1
	moveq	#0,%d3
	moves.w	16(%a0),%d1
	addq.l	#1,%d3
	move.l	%d1,8(%a4)
	move.l	%d3,12(%a4)

| ---- 1: MOVES.W (d8,An,Xn),Dn
	lea	64(%a4),%a0
	moveq	#4,%d2
	moveq	#0,%d1
	moveq	#0,%d3
	moves.w	4(%a0,%d2.w),%d1
	addq.l	#1,%d3
	move.l	%d1,16(%a4)
	move.l	%d3,20(%a4)

| ---- 2: MOVES.W Dn,(d16,An)
	lea	64(%a4),%a0
	move.l	#0x5a5a,%d1
	moveq	#0,%d3
	moves.w	%d1,24(%a0)
	addq.l	#1,%d3
	moveq	#0,%d1
	move.w	24(%a0),%d1
	move.l	%d1,24(%a4)
	move.l	%d3,28(%a4)

	move.l	#0x4d4f5653,%d0		| 'MOVS' 'TEST', written last
	move.l	%d0,(%a4)
	move.l	#0x54455354,4(%a4)
	.short	0xa9f4			| _ExitToShell
