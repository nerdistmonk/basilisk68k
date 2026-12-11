| Floppy and CD driver test app: Read, Write and Control 'SC' calls to .Sony on the first
| floppy (a 1.44 MB HFS image) and Read calls to .AppleCD on the first CD drive (an HFS
| image), with buffers at and past the end of RAM and in the frame buffer.
| Results live at A5-400 (a4), as longs:
|   0 'B68KFDCD'  8 status
|  12 floppy drive number << 16 | refnum (0: none)   16 the same for the CD (0: none)
|  20 RAM end (Gestalt 'ram '; RAM starts at 0)
| Floppy:
|  24 read the last block (2879)
|  28 write 512 from RAM end-256 (half outside RAM)
|  32 read 512 into RAM end-256 (half outside RAM; the same bytes, if 28 wrote them)
|  36 read 512 into RAM end-512 (the last 512 bytes of RAM, written there first)
|  40 write 512 from ScrnBase   44 read 512 into ScrnBase (the frame buffer)
|  48 NewPtrSys of 1.44 MB (0: failed, 52 and 56 not made)
|  52 read the whole disk into it   56 'SC' (format and write) from it: the same bytes
|  60 'SC' from RAM end-1.44 MB+512 (its last 512 bytes outside RAM)
| CD:
|  64 read block 0 into the I/O buffer   68 read 512 into ScrnBase
|  72 read 512 into RAM end-256 (half outside RAM)                                 then DON1
| Parameter block at a4+200 (50 bytes); I/O buffer (1024 bytes) at A5-3000.
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built in two halves so the tag is not in the code
	add.l	#0x00000003,%d0
	move.l	%d0,(%a4)
	move.l	#0x46444344,4(%a4)	| 'FDCD'
	move.l	#0x52554E20,8(%a4)	| 'RUN '
	clr.l	12(%a4)
	clr.l	16(%a4)
	clr.l	48(%a4)
	lea	200(%a4),%a3		| parameter block
	lea	-3000(%a5),%a2		| I/O buffer
	move.l	#0x72616D20,%d0		| Gestalt 'ram ': the end of RAM in d6
	.short	0xA1AD			| _Gestalt
	move.l	%a0,%d6
	move.l	%d6,20(%a4)

| ---- the first .Sony (-5) and .AppleCD (-62) drives (DrvQHdr at 0x308, qHead at 0x30A)
	move.l	0x30a,%a0
1:	move.l	%a0,%d0
	beq.s	3f
	cmp.w	#-5,8(%a0)
	bne.s	2f
	tst.l	12(%a4)
	bne.s	2f
	move.l	6(%a0),12(%a4)		| dQDrive, dQRefNum
2:	cmp.w	#-62,8(%a0)
	bne.s	4f
	tst.l	16(%a4)
	bne.s	4f
	move.l	6(%a0),16(%a4)
4:	move.l	(%a0),%a0
	bra.s	1b
3:	tst.l	12(%a4)
	beq	cd

| ---- floppy
	move.l	12(%a4),%d4		| drive and refnum for rd/wr
	move.l	%a2,%a1			| read the last block
	move.l	#2879*512,%d2
	move.l	#512,%d1
	bsr	rd
	move.l	%d0,24(%a4)

	move.l	%d6,%a1			| RAM end-256: write, then read the same bytes back
	sub.w	#256,%a1
	bsr	wr
	move.l	%d0,28(%a4)
	move.l	%d6,%a1
	sub.w	#256,%a1
	bsr	rd
	move.l	%d0,32(%a4)

	move.l	%a2,%a1			| the last 512 bytes of RAM: save them, then read them back
	move.l	%d6,%a0
	sub.w	#512,%a0
	move.w	#127,%d0
5:	move.l	(%a0)+,(%a1)+
	dbra	%d0,5b
	move.l	%a2,%a1
	bsr	wr
	move.l	%d6,%a1
	sub.w	#512,%a1
	bsr	rd
	move.l	%d0,36(%a4)

	move.l	0x824,%a1		| ScrnBase: write, then read the same bytes back
	bsr	wr
	move.l	%d0,40(%a4)
	move.l	0x824,%a1
	bsr	rd
	move.l	%d0,44(%a4)

	move.l	#2880*512,%d0		| the whole disk, then 'SC' writes it back unchanged
	.short	0xA51E			| _NewPtrSys
	move.l	%a0,48(%a4)
	beq.s	6f
	move.l	%a0,%a1
	moveq	#0,%d2
	move.l	#2880*512,%d1
	bsr	rd
	move.l	%d0,52(%a4)
	tst.l	%d0
	bne.s	6f
	move.l	48(%a4),%a1
	bsr	sc
	move.l	%d0,56(%a4)
6:	move.l	%d6,%a1			| 'SC' with its last 512 bytes outside RAM
	sub.l	#2880*512-512,%a1
	bsr	sc
	move.l	%d0,60(%a4)

| ---- CD
cd:	tst.l	16(%a4)
	beq	done
	move.l	16(%a4),%d4
	move.l	%a2,%a1
	moveq	#0,%d2
	move.l	#512,%d1
	bsr	rd
	move.l	%d0,64(%a4)
	move.l	0x824,%a1
	bsr	rd
	move.l	%d0,68(%a4)
	move.l	%d6,%a1
	sub.w	#256,%a1
	bsr	rd
	move.l	%d0,72(%a4)

done:	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

| rd, wr: d4 = drive << 16 | refnum, a1 = buffer, d1 = length, d2 = position; d0 = result
rd:	move.w	#0xA002,%d3		| _Read
	bra.s	io
wr:	move.w	#0xA003,%d3		| _Write
io:	bsr	clrpb
	move.l	%d4,22(%a3)		| ioVRefNum, ioRefNum
	move.l	%a1,32(%a3)
	move.l	%d1,36(%a3)
	move.w	#1,44(%a3)		| fsFromStart
	move.l	%d2,46(%a3)
	move.l	%a3,%a0
	cmp.w	#0xA002,%d3
	bne.s	1f
	.short	0xA002
	bra.s	2f
1:	.short	0xA003
2:	ext.l	%d0
	rts

| sc: Control 'SC' on the floppy, a1 = data; d0 = result
sc:	bsr	clrpb
	move.l	12(%a4),22(%a3)
	move.w	#0x5343,26(%a3)		| csCode 'SC'
	move.l	%a1,30(%a3)		| csParam+2
	move.l	%a3,%a0
	.short	0xA004			| _Control
	ext.l	%d0
	rts

clrpb:	move.l	%a3,%a0
	moveq	#29,%d0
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
	.even
