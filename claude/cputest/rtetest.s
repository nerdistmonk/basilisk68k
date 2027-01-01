| Fix 2352c741. Expect -8 twice; second trace bits 0 (68030), 0x4000 (68040).
| RTE with an unusable frame (format $5). Results at A5-400 (a4):
|   0 'B68KLINK'  8 status  (same tag as linktest.s)
|  12 error frame SP - SP at RTE   16 trace bits in the stacked SR
|  20 the same SP difference with T0 set   24 its stacked trace bits
| Real chips leave the bad frame, so the 8-byte error frame gives -8.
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
	move.l	0x24(%a3),-(%sp)
	move.l	0x38(%a3),-(%sp)
	lea	trh(%pc),%a0
	move.l	%a0,0x24(%a3)		| trace
	lea	ferr(%pc),%a0
	move.l	%a0,0x38(%a3)		| format error
	move.l	%sp,%d7
	lea	-64(%sp),%sp

	lea	12(%a4),%a2
	lea	1f(%pc),%a1
	move.w	#0x5000,-(%sp)
	clr.l	-(%sp)
	move.w	%sr,-(%sp)
	move.l	%sp,%d6
	rte
1:	lea	20(%a4),%a2
	lea	2f(%pc),%a1
	move.l	%d7,%sp
	lea	-64(%sp),%sp
	move.w	#0x5000,-(%sp)
	clr.l	-(%sp)
	move.w	%sr,-(%sp)
	move.l	%sp,%d6
	ori.w	#0x4000,%sr
	rte
2:	move.l	%d7,%sp
	move.l	(%sp)+,0x38(%a3)
	move.l	(%sp)+,0x24(%a3)
	move.w	(%sp)+,%sr

	move.l	#0x444F4E31,8(%a4)	| 'DON1'
3:	cmpi.l	#0x474F2121,8(%a4)
	bne.s	3b
	.short	0xA9F4

ferr:	move.l	%sp,%d0
	sub.l	%d6,%d0
	move.l	%d0,(%a2)+
	moveq	#0,%d0
	move.w	(%sp),%d0
	andi.w	#0xC000,%d0
	move.l	%d0,(%a2)
	move.l	%d7,%sp
	jmp	(%a1)
trh:	rte
