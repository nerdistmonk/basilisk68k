| Fix c790a69b. Expect A7 moved -2 for both.
| PACK/UNPK with -(A7). Results at A5-400 (a4):
|   0 'B68KLINK'  8 status  (same tag as linktest.s)
|  12 PACK -(A7),-(A0): A7 moved    16 result byte
|  20 UNPK -(A0),-(A7): A7 moved    24 longword at A7 before - 4
| Each runs 50 times so the JIT would compile it. Waits for 'GO!!'.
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
	move.l	%sp,%d7
	lea	-64(%sp),%sp		| scratch below, d6 = its top
	move.l	%sp,%d6

	moveq	#49,%d2
1:	move.l	%d6,%sp
	move.l	#0x31323334,-4(%sp)
	lea	-32(%sp),%a0
	clr.l	-4(%a0)
	pack	-(%sp),-(%a0),#0
	move.l	%sp,%d1
	moveq	#0,%d0
	move.b	(%a0),%d0
	dbra	%d2,1b
	sub.l	%d6,%d1
	move.l	%d1,12(%a4)
	move.l	%d0,16(%a4)

	moveq	#49,%d2
1:	move.l	%d6,%sp
	move.l	#0xAAAAAAAA,-4(%sp)
	lea	-32(%sp),%a0
	move.b	#0x47,-(%a0)
	addq.l	#1,%a0
	unpk	-(%a0),-(%sp),#0x3030
	move.l	%sp,%d1
	move.l	%d6,%a1
	move.l	-4(%a1),%d0
	dbra	%d2,1b
	sub.l	%d6,%d1
	move.l	%d1,20(%a4)
	move.l	%d0,24(%a4)

	move.l	%d7,%sp
	move.l	#0x444F4E31,8(%a4)	| 'DON1'
2:	cmpi.l	#0x474F2121,8(%a4)
	bne.s	2b
	.short	0xA9F4
