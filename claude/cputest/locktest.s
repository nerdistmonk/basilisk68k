| Use a fresh floppy each run. Expect create 0, or -44 when locked.
| Is the floppy write-protected? Results at A5-400 (a4):
|  0 'B68KLINK'  8 status  (same tag as linktest.s)
|  12 ioVAtrb (-1 = no floppy volume)  16 Create result  20 FlushVol result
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
	moveq	#-1,%d0
	move.l	%d0,12(%a4)

	lea	-128(%sp),%sp
	moveq	#1,%d3			| volume index
next:	move.l	%sp,%a0
	moveq	#31,%d0
1:	clr.l	(%a0)+
	dbra	%d0,1b
	move.l	%sp,%a0
	move.w	%d3,28(%a0)
	.short	0xA207			| PBHGetVInfo
	tst.w	%d0
	bne.s	done
	addq.w	#1,%d3
	cmpi.w	#-5,68(%sp)		| .Sony driver
	bne.s	next

	moveq	#0,%d0
	move.w	38(%sp),%d0
	move.l	%d0,12(%a4)
	move.w	22(%sp),%d4		| vRefNum
	move.l	%sp,%a0
	lea	name(%pc),%a1
	move.l	%a1,18(%a0)
	move.w	%d4,22(%a0)
	clr.b	26(%a0)
	.short	0xA008			| PBCreate
	ext.l	%d0
	move.l	%d0,16(%a4)
	move.l	%sp,%a0
	clr.l	18(%a0)
	move.w	%d4,22(%a0)
	.short	0xA013			| PBFlushVol
	ext.l	%d0
	move.l	%d0,20(%a4)

done:	lea	128(%sp),%sp
	move.l	#0x444F4E31,8(%a4)	| 'DON1'
3:	cmpi.l	#0x474F2121,8(%a4)
	bne.s	3b
	.short	0xA9F4

name:	.byte	8
	.ascii	"LockTest"
	.byte	0
