| I/O buffer test app: the shared folder (a file "Unix:iobuf.dat" of 2048 bytes), the
| Modem port (a "|tee <file>" command that echoes) and sound input, with buffers at and
| past the end of RAM and in the frame buffer. Results live at A5-400 (a4), as longs:
|   0 'B68KIOBF'  8 status   12 RAM end (Gestalt 'ram '; RAM starts at 0)
| Shared folder:
|  16 Open result   20 refnum
|  24 read 512 from 0 into the I/O buffer
|  28 write 512 at 512 from RAM end-256 (half outside RAM)
|  32 read 512 from 0 into RAM end-256 (half outside RAM)
|  36 write 512 at 1024 from RAM end-512   40 read them back into RAM end-512
|  44 write 512 at 1536 from ScrnBase      48 read them back into ScrnBase
|  52 Close result
| Modem port:
|  56 Open .AIn result   60 Open .AOut result
|  64 SerStatus result   68 cumErrs.b, xOffSent.b, rdPend.b, wrPend.b of the status
|  72 _KillIO on .AIn (1: skipped, as rdPend or wrPend said a request was pending)
|  76 write 512 from RAM end-256 (half outside RAM)
|  80 read 512 into RAM end-256 (the same bytes, if 76 sent them)
|  84 write 512 from RAM end-512   88 read them back into RAM end-512
|  92 Close .AIn result   96 Close .AOut result
| Sound input:
| 100 SPBOpenDevice result   104 refnum
| 108 SPBRecord 512 bytes into RAM end-256 (half outside RAM)
| 112 SPBRecord 512 bytes into the I/O buffer
| 116 SPBCloseDevice result
| More, run before the closes above:
| 120 shared folder: write 512 at 512 from ROMBase   124 read 512 from 0 into ROMBase
| 128 Modem port: write 512 from ROMBase   132 read the echo into the I/O buffer   then DON1
| Parameter block at a4+200 (50 bytes), SPB at a4+260 (38 bytes);
| I/O buffer (1024 bytes) at A5-3000.
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built in two halves so the tag is not in the code
	add.l	#0x00000003,%d0
	move.l	%d0,(%a4)
	move.l	#0x494F4246,4(%a4)	| 'IOBF'
	move.l	#0x52554E20,8(%a4)	| 'RUN '
	lea	12(%a4),%a0
	moveq	#(136-12)/4-1,%d0
0:	clr.l	(%a0)+
	dbra	%d0,0b
	lea	200(%a4),%a3		| parameter block
	lea	-3000(%a5),%a2		| I/O buffer
	move.l	#0x72616D20,%d0		| Gestalt 'ram ': the end of RAM in d6
	.short	0xA1AD			| _Gestalt
	move.l	%a0,%d6
	move.l	%d6,12(%a4)

| ---- shared folder: open Unix:iobuf.dat, retrying for up to 10 s while the volume mounts
	move.l	0x16a,%d5
	add.l	#600,%d5
1:	lea	fname(%pc),%a1
	bsr	fopen
	move.l	%d0,16(%a4)
	beq.s	2f
	cmp.l	0x16a,%d5
	bhi.s	1b
	bra	serial
2:	move.w	24(%a3),%d4		| refnum for rd/wr (vRefNum 0)
	ext.l	%d4
	and.l	#0xffff,%d4
	move.l	%d4,20(%a4)

	move.l	%a2,%a1
	moveq	#0,%d2
	bsr	rd
	move.l	%d0,24(%a4)
	move.l	%d6,%a1
	sub.w	#256,%a1
	move.l	#512,%d2
	bsr	wr
	move.l	%d0,28(%a4)
	move.l	%d6,%a1
	sub.w	#256,%a1
	moveq	#0,%d2
	bsr	rd
	move.l	%d0,32(%a4)
	move.l	%d6,%a1
	sub.w	#512,%a1
	move.l	#1024,%d2
	bsr	wr
	move.l	%d0,36(%a4)
	move.l	%d6,%a1
	sub.w	#512,%a1
	move.l	#1024,%d2
	bsr	rd
	move.l	%d0,40(%a4)
	move.l	0x824,%a1		| ScrnBase
	move.l	#1536,%d2
	bsr	wr
	move.l	%d0,44(%a4)
	move.l	0x824,%a1
	move.l	#1536,%d2
	bsr	rd
	move.l	%d0,48(%a4)
	move.l	0x2ae,%a1		| ROMBase: write from it, but not read into it
	move.l	#512,%d2
	bsr	wr
	move.l	%d0,120(%a4)
	move.l	0x2ae,%a1
	moveq	#0,%d2
	bsr	rd
	move.l	%d0,124(%a4)
	bsr	clrpb
	move.w	%d4,24(%a3)
	move.l	%a3,%a0
	.short	0xA001			| _Close
	ext.l	%d0
	move.l	%d0,52(%a4)

| ---- Modem port
serial:	lea	ainname(%pc),%a1
	bsr	open
	move.l	%d0,56(%a4)
	move.w	24(%a3),%d3		| .AIn refnum in d3
	lea	aoutname(%pc),%a1
	bsr	open
	move.l	%d0,60(%a4)
	move.w	24(%a3),%d7		| .AOut refnum in d7
	tst.l	56(%a4)
	bne	sound
	tst.l	60(%a4)
	bne	sound

	bsr	clrpb			| SerStatus (csCode 8) on .AIn
	move.w	%d3,24(%a3)
	move.w	#8,26(%a3)
	move.l	%a3,%a0
	.short	0xA005			| _Status
	ext.l	%d0
	move.l	%d0,64(%a4)
	move.l	28(%a3),68(%a4)
	move.l	#1,72(%a4)		| KillIO only if nothing claims to be pending: it waits for them
	tst.w	70(%a4)
	bne.s	3f
	bsr	clrpb
	move.w	%d3,24(%a3)
	move.l	%a3,%a0
	.short	0xA006			| _KillIO
	ext.l	%d0
	move.l	%d0,72(%a4)

3:	move.l	%d7,%d4			| write from half outside RAM, read the same bytes back
	and.l	#0xffff,%d4
	move.l	%d6,%a1
	sub.w	#256,%a1
	moveq	#0,%d2
	bsr	wr
	move.l	%d0,76(%a4)
	bsr	pause
	move.l	%d3,%d4
	and.l	#0xffff,%d4
	move.l	%d6,%a1
	sub.w	#256,%a1
	bsr	rd
	move.l	%d0,80(%a4)
	move.l	%d7,%d4			| the last 512 bytes of RAM, out and back
	and.l	#0xffff,%d4
	move.l	%d6,%a1
	sub.w	#512,%a1
	bsr	wr
	move.l	%d0,84(%a4)
	bsr	pause
	move.l	%d3,%d4
	and.l	#0xffff,%d4
	move.l	%d6,%a1
	sub.w	#512,%a1
	bsr	rd
	move.l	%d0,88(%a4)
	move.l	%d7,%d4			| ROMBase out; its echo into the I/O buffer
	and.l	#0xffff,%d4
	move.l	0x2ae,%a1
	bsr	wr
	move.l	%d0,128(%a4)
	bsr	pause
	move.l	%d3,%d4
	and.l	#0xffff,%d4
	move.l	%a2,%a1
	bsr	rd
	move.l	%d0,132(%a4)
	bsr	clrpb
	move.w	%d3,24(%a3)
	move.l	%a3,%a0
	.short	0xA001			| _Close
	ext.l	%d0
	move.l	%d0,92(%a4)
	bsr	clrpb
	move.w	%d7,24(%a3)
	move.l	%a3,%a0
	.short	0xA001
	ext.l	%d0
	move.l	%d0,96(%a4)

| ---- sound input: SPBOpenDevice("", siWritePermission, &refnum)
sound:	clr.l	104(%a4)
	clr.w	-(%sp)
	pea	empty(%pc)
	move.w	#1,-(%sp)
	pea	104(%a4)
	move.l	#0x05180014,%d0
	.short	0xA800			| _SoundDispatch
	move.w	(%sp)+,%d0
	ext.l	%d0
	move.l	%d0,100(%a4)
	bne	done
	move.l	%d6,%a1
	sub.w	#256,%a1
	bsr	record
	move.l	%d0,108(%a4)
	move.l	%a2,%a1
	bsr	record
	move.l	%d0,112(%a4)
	clr.w	-(%sp)
	move.l	104(%a4),-(%sp)
	move.l	#0x021C0014,%d0		| SPBCloseDevice
	.short	0xA800
	move.w	(%sp)+,%d0
	ext.l	%d0
	move.l	%d0,116(%a4)

done:	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

| record: synchronous SPBRecord of 512 bytes into a1; d0 = result
record:	lea	260(%a4),%a0
	move.l	104(%a4),(%a0)+		| inRefNum
	move.l	#512,(%a0)+		| count
	clr.l	(%a0)+			| milliseconds
	move.l	#512,(%a0)+		| bufferLength
	move.l	%a1,(%a0)+		| bufferPtr
	clr.l	(%a0)+			| completionRoutine
	clr.l	(%a0)+			| interruptRoutine
	clr.l	(%a0)+			| userLong
	clr.w	(%a0)+			| error
	clr.l	(%a0)			| unused1
	clr.w	-(%sp)
	pea	260(%a4)
	clr.w	-(%sp)			| synchronous
	move.l	#0x03200014,%d0		| SPBRecord
	.short	0xA800
	move.w	(%sp)+,%d0
	ext.l	%d0
	rts

| open: a1 = Pascal name; d0 = result, refnum in 24(a3). fopen: the same, read/write
fopen:	bsr	clrpb
	move.b	#3,27(%a3)		| fsRdWrPerm
	bra.s	1f
open:	bsr	clrpb
1:	move.l	%a1,18(%a3)		| ioNamePtr
	move.l	%a3,%a0
	.short	0xA000			| _Open
	ext.l	%d0
	rts

| rd, wr: d4 = refnum, a1 = buffer, d2 = position, 512 bytes; d0 = result
rd:	bsr	iopb
	.short	0xA002			| _Read
	ext.l	%d0
	rts
wr:	bsr	iopb
	.short	0xA003			| _Write
	ext.l	%d0
	rts
iopb:	bsr	clrpb
	move.l	%d4,22(%a3)		| ioVRefNum, ioRefNum
	move.l	%a1,32(%a3)
	move.l	#512,36(%a3)
	move.w	#1,44(%a3)		| fsFromStart
	move.l	%d2,46(%a3)
	move.l	%a3,%a0
	rts

| pause: half a second (30 ticks), so all of an echo has come back before a read
pause:	move.l	0x16a,%d0
	add.l	#30,%d0
1:	cmp.l	0x16a,%d0
	bhi.s	1b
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

fname:	.byte	14
	.ascii	"Unix:iobuf.dat"
ainname: .byte	4
	.ascii	".AIn"
aoutname: .byte	5
	.ascii	".AOut"
empty:	.byte	0
	.even
