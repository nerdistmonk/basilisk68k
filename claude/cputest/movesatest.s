| Fix 78051d87. Expect +4, -4, +2, -2.
| MOVES of an address register through itself. Results at A5-400 (a4):
|   0 'B68KLINK'  8 status  (same tag as linktest.s)
|  12 MOVES.L A0,(A0)+ : stored - A0 before    16 MOVES.L A0,-(A0)
|  20 MOVES.W A0,(A0)+                         24 MOVES.W A0,-(A0)
| Waits for 'GO!!'.
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0
	add.l	#0x00000003,%d0
	move.l	%d0,(%a4)
	move.l	#0x4C494E48,%d0
	addq.l	#3,%d0
	move.l	%d0,4(%a4)
	lea	-64(%sp),%sp

	lea	16(%sp),%a0
	move.l	%a0,%d1
	moves.l	%a0,(%a0)+
	move.l	16(%sp),%d0
	sub.l	%d1,%d0
	move.l	%d0,12(%a4)

	lea	24(%sp),%a0
	move.l	%a0,%d1
	moves.l	%a0,-(%a0)
	move.l	20(%sp),%d0
	sub.l	%d1,%d0
	move.l	%d0,16(%a4)

	lea	32(%sp),%a0
	move.l	%a0,%d1
	moves.w	%a0,(%a0)+
	move.w	32(%sp),%d0
	sub.w	%d1,%d0
	ext.l	%d0
	move.l	%d0,20(%a4)

	lea	40(%sp),%a0
	move.l	%a0,%d1
	moves.w	%a0,-(%a0)
	move.w	38(%sp),%d0
	sub.w	%d1,%d0
	ext.l	%d0
	move.l	%d0,24(%a4)

	lea	64(%sp),%sp
	move.l	#0x444F4E31,8(%a4)	| 'DON1'
2:	cmpi.l	#0x474F2121,8(%a4)
	bne.s	2b
	.short	0xA9F4
