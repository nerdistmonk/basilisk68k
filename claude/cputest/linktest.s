| Fix a18364b1 (JIT). Expect A7 after -12; pushed 0 (68030), -4 (68040).
| LINK A7: which stack pointer value is pushed. Results at A5-400 (a4):
|   0 'B68KLINK'  8 status
|  12 LINK.W: pushed - A7 before   16 A7 after - A7 before
|  20 LINK.L: pushed - A7 before   24 A7 after - A7 before
| Each runs 50 times so the JIT compiles it. Waits for 'GO!!' before exiting.
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' in two halves so the tag is not in the code
	add.l	#0x00000003,%d0
	move.l	%d0,(%a4)
	move.l	#0x4C494E48,%d0
	addq.l	#3,%d0
	move.l	%d0,4(%a4)
	move.l	%sp,%d7

	moveq	#49,%d2
1:	.short	0x4E57,0xFFF8		| link.w %a7,#-8
	move.l	%sp,%d1
	move.l	8(%sp),%d0		| the longword LINK pushed
	move.l	%d7,%sp
	dbra	%d2,1b
	sub.l	%d7,%d0
	move.l	%d0,12(%a4)
	sub.l	%d7,%d1
	move.l	%d1,16(%a4)

	moveq	#49,%d2
1:	.short	0x480F,0xFFFF,0xFFF8	| link.l %a7,#-8
	move.l	%sp,%d1
	move.l	8(%sp),%d0
	move.l	%d7,%sp
	dbra	%d2,1b
	sub.l	%d7,%d0
	move.l	%d0,20(%a4)
	sub.l	%d7,%d1
	move.l	%d1,24(%a4)

	move.l	#0x444F4E31,8(%a4)	| 'DON1'
2:	cmpi.l	#0x474F2121,8(%a4)
	bne.s	2b
	.short	0xA9F4			| _ExitToShell
