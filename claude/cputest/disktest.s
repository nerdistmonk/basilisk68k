| Disk driver test app: Read and Write calls to the .Disk driver on the test drive, the
| one with 2048 blocks (a 1 MB HFS partition in a partitioned image, see disktest.py),
| at and past its end, and with buffers past the end of RAM and in the frame buffer.
| Results live at A5-400 (a4), as longs:
|   0 'B68KDSKT'  8 status
|  12 drive number << 16 | driver refnum (0: no 2048-block drive, no calls made)
|  16 read the last block (2047)
|  20 read block 2048 (past the end)     24 the first long it read
|  28 write block 2048 (past the end)
|  32 write 1024 bytes at block 2047 (half past the end)
|  36 write 512 from RAM end-256 (half outside RAM)
|  40 read 512 into RAM end-256 (half outside RAM; the same bytes, if 36 wrote them)
|  44 read 512 into RAM end-512 (the last 512 bytes of RAM)
|  48 write 512 from ScrnBase   52 read 512 into ScrnBase (the frame buffer)
|  56 read 512 at 64-bit position 2048 blocks (past the end)
|  60 RAM end (Gestalt 'ram '; RAM starts at 0)   64 ROMBase
|  68 write 512 from ROMBase (the same place as 48)   72 read 512 into ROMBase     then DON1
| Parameter block at a4+200 (50 bytes); I/O buffer (1024 bytes) at A5-3000.
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built in two halves so the tag is not in the code
	add.l	#0x00000003,%d0
	move.l	%d0,(%a4)
	move.l	#0x44534B54,4(%a4)	| 'DSKT'
	move.l	#0x52554E20,8(%a4)	| 'RUN '
	clr.l	12(%a4)
	lea	200(%a4),%a3		| parameter block
	lea	-3000(%a5),%a2		| I/O buffer
	move.l	#0x72616D20,%d0		| Gestalt 'ram ': the end of RAM in d6
	.short	0xA1AD			| _Gestalt
	move.l	%a0,%d6

| ---- find the 2048-block drive (DrvQHdr at 0x308, qHead at 0x30A)
	move.l	0x30a,%a0
1:	move.l	%a0,%d0
	beq	done
	cmp.l	#0x08000000,12(%a0)	| dQDrvSz 2048, dQDrvSz2 0
	beq.s	2f
	move.l	(%a0),%a0
	bra.s	1b
2:	move.w	6(%a0),12(%a4)		| dQDrive
	move.w	8(%a0),14(%a4)		| dQRefNum

	move.l	%a2,%a1			| read the last block
	move.l	#2047*512,%d2
	move.l	#512,%d1
	bsr	rd
	move.l	%d0,16(%a4)

	move.l	%a2,%a1			| read past the end
	clr.l	(%a2)
	move.l	#2048*512,%d2
	bsr	rd
	move.l	%d0,20(%a4)
	move.l	(%a2),24(%a4)

	move.l	#0x4241444C,(%a2)	| 'BADL': must not reach the next partition
	move.l	%a2,%a1			| write past the end
	move.l	#2048*512,%d2
	bsr	wr
	move.l	%d0,28(%a4)

	move.l	#0x4241444C,512(%a2)
	move.l	%a2,%a1			| write 1024 bytes at the last block
	move.l	#2047*512,%d2
	move.l	#1024,%d1
	bsr	wr
	move.l	%d0,32(%a4)

	move.l	%d6,%a1		| RAM end-256: write, then read the same bytes back
	sub.w	#256,%a1
	move.l	#2047*512,%d2
	move.l	#512,%d1
	bsr	wr
	move.l	%d0,36(%a4)
	move.l	%d6,%a1
	sub.w	#256,%a1
	bsr	rd
	move.l	%d0,40(%a4)

	move.l	%a2,%a1			| the last 512 bytes of RAM: save them, then read them back
	move.l	%d6,%a0
	sub.w	#512,%a0
	move.w	#127,%d0
3:	move.l	(%a0)+,(%a1)+
	dbra	%d0,3b
	move.l	%a2,%a1
	bsr	wr
	move.l	%d6,%a1
	sub.w	#512,%a1
	bsr	rd
	move.l	%d0,44(%a4)

	move.l	0x824,%a1		| ScrnBase: write, then read the same bytes back
	bsr	wr
	move.l	%d0,48(%a4)
	move.l	0x824,%a1
	bsr	rd
	move.l	%d0,52(%a4)
	move.l	0x2ae,%a1		| ROMBase: write from it, but not read into it
	bsr	wr
	move.l	%d0,68(%a4)
	move.l	0x2ae,%a1
	bsr	rd
	move.l	%d0,72(%a4)

	bsr	clrpb			| 64-bit position past the end
	move.l	%a2,32(%a3)
	move.l	#512,36(%a3)
	move.w	#0x0101,44(%a3)		| fsFromStart, 64-bit (ioWPosOffset at 46)
	clr.l	46(%a3)
	move.l	#2048*512,50(%a3)
	move.l	%a3,%a0
	move.w	12(%a4),22(%a3)
	move.w	14(%a4),24(%a3)
	.short	0xA002			| _Read
	ext.l	%d0
	move.l	%d0,56(%a4)

done:	move.l	%d6,60(%a4)
	move.l	0x2ae,64(%a4)
	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

| rd, wr: a1 = buffer, d1 = length, d2 = position; d0 = result
rd:	move.w	#0xA002,%d3		| _Read
	bra.s	io
wr:	move.w	#0xA003,%d3		| _Write
io:	bsr	clrpb
	move.w	12(%a4),22(%a3)
	move.w	14(%a4),24(%a3)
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
