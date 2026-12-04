| Clipboard test app: Linux -> Mac with GetScrap, then Mac -> Linux with PutScrap.
| Results live at A5-400 (a4):
|   0 'B68KCLIP'  8 status  12 GetScrap result  16 ZeroScrap result  20 PutScrap result
|  32 the first 200 bytes GetScrap returned
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built in two halves so the tag is not in the code
	add.l	#0x00000003,%d0
	move.l	%d0,(%a4)
	move.l	#0x434C494D,%d0		| 'CLIP' likewise
	addq.l	#3,%d0
	move.l	%d0,4(%a4)
	move.l	#0x52554E20,8(%a4)	| 'RUN '

| ---- phase 1: GetScrap('TEXT') into a new handle
	moveq	#0,%d0
	.short	0xA122			| _NewHandle
	move.l	%a0,%a3
	clr.l	-(%sp)			| offset
	move.l	%sp,%a2
	subq.l	#4,%sp
	move.l	%a3,-(%sp)
	move.l	#0x54455854,-(%sp)	| 'TEXT'
	move.l	%a2,-(%sp)
	.short	0xA9FD			| _GetScrap
	move.l	(%sp)+,%d0
	addq.l	#4,%sp
	move.l	%d0,12(%a4)
	ble.s	1f
	move.l	(%a3),%a0
	lea	32(%a4),%a1
	cmp.l	#200,%d0
	ble.s	2f
	move.l	#200,%d0
2:	subq.l	#1,%d0
3:	move.b	(%a0)+,(%a1)+
	dbra	%d0,3b
1:	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo

| ---- phase 2: ZeroScrap, then PutScrap('TEXT')
	subq.l	#4,%sp
	.short	0xA9FC			| _ZeroScrap
	move.l	(%sp)+,16(%a4)
	subq.l	#4,%sp
	move.l	#msgend-msg,-(%sp)
	move.l	#0x54455854,-(%sp)	| 'TEXT'
	pea	msg(%pc)
	.short	0xA9FE			| _PutScrap
	move.l	(%sp)+,20(%a4)
	move.l	#0x444F4E32,8(%a4)	| 'DON2'
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

waitgo:	move.l	0x16a,%d5		| Ticks; give up after 60 s
	add.l	#3600,%d5
1:	cmp.l	#0x474F2121,8(%a4)	| 'GO!!'
	beq	2f
	cmp.l	0x16a,%d5
	bhi	1b
2:	rts

| Mac Roman: Mac “quoted” café<CR>line2 • €
msg:	.ascii	"Mac \322quoted\323 caf\216\rline2 \245 \333"
msgend:
	.even
