| Serial test app: Modem port (.AIn/.AOut) open, SerReset, SerSetBaud, write, read, close.
| Results live at A5-400 (a4), as longs:
|   0 'B68KSERL'  8 status
|  12 Open .AIn result   16 Open .AOut result   20 .AIn refnum   24 .AOut refnum
|  28 SerReset results, one per entry of cfgs (8 longs, to 56)
|  60 SerSetBaud 14400 result   64 rate it returned
|  68 SerSetBaud 3600 result    72 rate it returned
|  76 Write result   80 Write count                       then DON1
|  84 Read result (1: nothing arrived in 5 s)   88 Read count   92 the bytes read
|  96 Close .AIn result   100 Close .AOut result   then DON2
| 104 set by the host before GO at DON1: nonzero leaves the port open (quit-while-open test)
| (The Mac's clock stops while the emulator blocks, so a slow close is timed from strace -T.)
| Parameter block at a4+200 (50 bytes), data buffer at a4+260.
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built in two halves so the tag is not in the code
	add.l	#0x00000003,%d0
	move.l	%d0,(%a4)
	move.l	#0x5345524C,4(%a4)	| 'SERL'
	move.l	#0x52554E20,8(%a4)	| 'RUN '
	clr.l	104(%a4)
	lea	200(%a4),%a3		| parameter block

| ---- open both halves of the Modem port
	lea	ainname(%pc),%a1
	bsr	open
	move.l	%d0,12(%a4)
	move.w	24(%a3),%d0
	ext.l	%d0
	move.l	%d0,20(%a4)
	lea	aoutname(%pc),%a1
	bsr	open
	move.l	%d0,16(%a4)
	move.w	24(%a3),%d0
	ext.l	%d0
	move.l	%d0,24(%a4)

| ---- SerReset (csCode 8) with each config word
	lea	cfgs(%pc),%a2
	lea	28(%a4),%a1
	moveq	#7,%d6
1:	bsr	clrpb
	move.w	26(%a4),24(%a3)		| .AOut refnum
	move.w	#8,26(%a3)
	move.w	(%a2)+,28(%a3)
	move.l	%a3,%a0
	.short	0xA004			| _Control
	ext.l	%d0
	move.l	%d0,(%a1)+
	dbra	%d6,1b

| ---- SerSetBaud (csCode 13): 14400, then 3600
	move.w	#14400,%d1
	bsr	setbaud
	move.l	%d0,60(%a4)
	move.l	%d1,64(%a4)
	move.w	#3600,%d1
	bsr	setbaud
	move.l	%d0,68(%a4)
	move.l	%d1,72(%a4)

| ---- back to 9600 8N1, then write a line
	bsr	clrpb
	move.w	26(%a4),24(%a3)
	move.w	#8,26(%a3)
	move.w	#0x4C0A,28(%a3)
	move.l	%a3,%a0
	.short	0xA004			| _Control
	bsr	clrpb
	move.w	26(%a4),24(%a3)
	pea	msg(%pc)
	move.l	(%sp)+,32(%a3)
	move.l	#msgend-msg,36(%a3)
	move.l	%a3,%a0
	.short	0xA003			| _Write
	ext.l	%d0
	move.l	%d0,76(%a4)
	move.l	40(%a3),80(%a4)
	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo

| ---- wait up to 5 s for 4 bytes (SerGetBuf), so a missing reply cannot hang the read
	move.l	0x16a,%d5
	add.l	#300,%d5
1:	bsr	clrpb
	move.w	22(%a4),24(%a3)
	move.w	#2,26(%a3)
	move.l	%a3,%a0
	.short	0xA005			| _Status
	move.l	28(%a3),%d4
	cmp.l	#4,%d4
	bge.s	2f
	cmp.l	0x16a,%d5
	bhi.s	1b
	tst.l	%d4
	bne.s	3f
	moveq	#1,%d0			| nothing arrived: read result 1, no read
	move.l	%d0,84(%a4)
	bra.s	4f
2:	moveq	#4,%d4
3:	bsr	clrpb
	move.w	22(%a4),24(%a3)		| .AIn refnum
	lea	260(%a4),%a0
	move.l	%a0,32(%a3)
	move.l	%d4,36(%a3)
	move.l	%a3,%a0
	.short	0xA002			| _Read
	ext.l	%d0
	move.l	%d0,84(%a4)
	move.l	40(%a3),88(%a4)
	move.l	260(%a4),92(%a4)
4:

| ---- close both halves, unless the host asked to leave the port open
	tst.l	104(%a4)
	bne.s	5f
	bsr	clrpb
	move.w	22(%a4),24(%a3)
	move.l	%a3,%a0
	.short	0xA001			| _Close
	ext.l	%d0
	move.l	%d0,96(%a4)
	bsr	clrpb
	move.w	26(%a4),24(%a3)
	move.l	%a3,%a0
	.short	0xA001			| _Close
	ext.l	%d0
	move.l	%d0,100(%a4)
5:	move.l	#0x444F4E32,8(%a4)	| 'DON2'
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

| open: a1 = Pascal name; d0 = result, refnum in 24(a3)
open:	bsr	clrpb
	move.l	%a1,18(%a3)
	move.l	%a3,%a0
	.short	0xA000			| _Open
	ext.l	%d0
	rts

| setbaud: d1.w = rate; d0 = result, d1 = rate the driver returned
setbaud: bsr	clrpb
	move.w	26(%a4),24(%a3)
	move.w	#13,26(%a3)
	move.w	%d1,28(%a3)
	move.l	%a3,%a0
	.short	0xA004			| _Control
	ext.l	%d0
	moveq	#0,%d1
	move.w	28(%a3),%d1
	rts

clrpb:	move.l	%a3,%a0
	moveq	#24,%d0
1:	clr.w	(%a0)+
	dbra	%d0,1b
	rts

waitgo:	move.l	0x16a,%d5		| Ticks; give up after 60 s
	add.l	#3600,%d5
1:	cmp.l	#0x474F2121,8(%a4)	| 'GO!!'
	beq	2f
	cmp.l	0x16a,%d5
	bhi	1b
2:	rts

| stop bits | parity | data bits | baud constant (serial_defs.h)
cfgs:	.short	0x4C0A			| 9600 8N1
	.short	0x5C0A			| 9600 8 odd 1
	.short	0xF40A			| 9600 7 even 2
	.short	0x4C06			| 14400 8N1
	.short	0x4C02			| 28800 8N1
	.short	0x4C1E			| 3600 8N1
	.short	0x4C0E			| 7200 8N1
	.short	0x4C00			| 57600 8N1
ainname: .byte	4
	.ascii	".AIn"
aoutname: .byte	5
	.ascii	".AOut"
msg:	.ascii	"HELLO-B68K\r"
msgend:
	.even
