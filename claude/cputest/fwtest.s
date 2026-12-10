| FileWriter printer test app: Printer port (.BIn/.BOut) open, ESC ? self-ID
| query and reply, a page of text, color and graphics, close.
| Run with EXTRAPREFS="serialb filewriter" (see fwtest.py).
| Results live at A5-400 (a4), as longs:
|   0 'B68KFWRT'  8 status
|  12 Open .BIn result   16 Open .BOut result   20 .BIn refnum   24 .BOut refnum
|  28 Write ESC ? result  32 Write count
|  36 Read result (1: fewer than 6 bytes arrived in 5 s)  40 Read count
|  44 the bytes read (8)
|  52 Write page result  56 Write count
|  60 Close .BIn result  64 Close .BOut result                then DON1
| Parameter block at a4+200 (50 bytes), data buffer at a4+260.
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built in two halves so the tag is not in the code
	add.l	#0x00000003,%d0
	move.l	%d0,(%a4)
	move.l	#0x46575254,4(%a4)	| 'FWRT'
	move.l	#0x52554E20,8(%a4)	| 'RUN '
	clr.l	44(%a4)
	clr.l	48(%a4)
	lea	200(%a4),%a3		| parameter block

| ---- open both halves of the Printer port
	lea	binname(%pc),%a1
	bsr	open
	move.l	%d0,12(%a4)
	move.w	24(%a3),%d0
	ext.l	%d0
	move.l	%d0,20(%a4)
	lea	boutname(%pc),%a1
	bsr	open
	move.l	%d0,16(%a4)
	move.w	24(%a3),%d0
	ext.l	%d0
	move.l	%d0,24(%a4)

| ---- 9600 8N1, as the ImageWriter driver sets
	bsr	clrpb
	move.w	26(%a4),24(%a3)
	move.w	#8,26(%a3)
	move.w	#0x4C0A,28(%a3)
	move.l	%a3,%a0
	.short	0xA004			| _Control

| ---- ask the printer who it is
	lea	idq(%pc),%a1
	moveq	#idqend-idq,%d1
	bsr	write
	move.l	%d0,28(%a4)
	move.l	%d1,32(%a4)

| ---- wait up to 5 s for the 6-byte reply (SerGetBuf), then read it
	move.l	0x16a,%d5
	add.l	#300,%d5
1:	bsr	clrpb
	move.w	22(%a4),24(%a3)
	move.w	#2,26(%a3)
	move.l	%a3,%a0
	.short	0xA005			| _Status
	move.l	28(%a3),%d4
	cmp.l	#6,%d4
	bge.s	2f
	cmp.l	0x16a,%d5
	bhi.s	1b
	moveq	#1,%d0			| no full reply: read result 1, no read
	move.l	%d0,36(%a4)
	bra.s	3f
2:	moveq	#6,%d4
	bsr	clrpb
	move.w	22(%a4),24(%a3)		| .BIn refnum
	lea	44(%a4),%a0
	move.l	%a0,32(%a3)
	move.l	%d4,36(%a3)
	move.l	%a3,%a0
	.short	0xA002			| _Read
	ext.l	%d0
	move.l	%d0,36(%a4)
	move.l	40(%a3),40(%a4)
3:

| ---- print a page
	lea	page(%pc),%a1
	move.l	#pageend-page,%d1
	bsr	write
	move.l	%d0,52(%a4)
	move.l	%d1,56(%a4)

| ---- close both halves; the printer saves the page
	bsr	clrpb
	move.w	22(%a4),24(%a3)
	move.l	%a3,%a0
	.short	0xA001			| _Close
	ext.l	%d0
	move.l	%d0,60(%a4)
	bsr	clrpb
	move.w	26(%a4),24(%a3)
	move.l	%a3,%a0
	.short	0xA001			| _Close
	ext.l	%d0
	move.l	%d0,64(%a4)
	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

| open: a1 = Pascal name; d0 = result, refnum in 24(a3)
open:	bsr	clrpb
	move.l	%a1,18(%a3)
	move.l	%a3,%a0
	.short	0xA000			| _Open
	ext.l	%d0
	rts

| write: a1 = data, d1 = length; d0 = result, d1 = count written
write:	bsr	clrpb
	move.w	26(%a4),24(%a3)		| .BOut refnum
	move.l	%a1,32(%a3)
	move.l	%d1,36(%a3)
	move.l	%a3,%a0
	.short	0xA003			| _Write
	ext.l	%d0
	move.l	40(%a3),%d1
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

binname: .byte	4
	.ascii	".BIn"
boutname: .byte	5
	.ascii	".BOut"
idq:	.byte	0x1b
	.ascii	"?"
idqend:
| ESC c reset, a line of text, ESC K 2 magenta text, 72 dpi graphics:
| ESC G 0064 and 64 columns, then a form feed
page:	.byte	0x1b
	.ascii	"cFileWriter Printer in basilisk68k\r\n"
	.byte	0x1b
	.ascii	"!Bold "
	.byte	0x1b
	.ascii	"\"and "
	.byte	0x1b
	.ascii	"XUnderlined"
	.byte	0x1b
	.ascii	"Y\r\n"
	.byte	0x1b
	.ascii	"K2Magenta ribbon"
	.byte	0x1b
	.ascii	"K0\r\n"
	.byte	0x1b
	.ascii	"n"
	.byte	0x1b
	.ascii	"G0064"
	.rept	32
	.byte	0xff, 0x00
	.endr
	.ascii	"\r\n"
	.byte	0x0c
pageend:
	.even
