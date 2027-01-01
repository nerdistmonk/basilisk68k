| 68030 only. Expect A0 change 0, vector offset 0x2c.
| PMOVE with (A0)+ and -(A0), which the 68030 does not allow. Results at
| A5-400 (a4):  0 'B68KLINK'  8 status  (same tag as linktest.s)
|  12 (A0)+ : A0 change   16 exception vector offset
|  20 -(A0) : A0 change   24 exception vector offset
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

	move.w	%sr,-(%sp)
	ori.w	#0x0700,%sr
	movec	%vbr,%a3
	move.l	0x2c(%a3),-(%sp)
	lea	fline(%pc),%a0
	move.l	%a0,0x2c(%a3)		| F-line
	move.l	%sp,%d7
	lea	-64(%sp),%sp

	lea	12(%a4),%a2
	lea	1f(%pc),%a1
	lea	32(%sp),%a0
	move.l	%a0,%d6
	.short	0xF018,0x4200		| pmove tc,(a0)+
1:	lea	-64(%sp),%sp
	lea	20(%a4),%a2
	lea	2f(%pc),%a1
	lea	32(%sp),%a0
	move.l	%a0,%d6
	.short	0xF020,0x4200		| pmove tc,-(a0)
2:	move.l	(%sp)+,0x2c(%a3)
	move.w	(%sp)+,%sr

	move.l	#0x444F4E31,8(%a4)	| 'DON1'
3:	cmpi.l	#0x474F2121,8(%a4)
	bne.s	3b
	.short	0xA9F4

fline:	move.l	%a0,%d0
	sub.l	%d6,%d0
	move.l	%d0,(%a2)+
	moveq	#0,%d0
	move.w	6(%sp),%d0
	andi.w	#0x0fff,%d0
	move.l	%d0,(%a2)
	move.l	%d7,%sp
	jmp	(%a1)
