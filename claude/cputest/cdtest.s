| CD test app: lists the drive queue, then makes the CD driver's audio calls on the first
| .AppleCD drive (refnum -62). For the real CD drive work (fake drive: fakecd.c).
| Results live at A5-400 (a4):
|   0 'B68KCDTS'  8 status
|  12 drive queue entries seen (long)   16 up to 8 entries: drive number.w, driver refnum.w
|  48 drive number used.w  50 refnum used.w (0: no CD drive, no calls made)
|  52 ReadTOC 1 result     56 first/last track (BCD, 2 bytes)
|  60 ReadTOC 2 result     64 lead-out M S F (BCD)
|  68 AudioPlay from track 2 result
|  72 AudioStatus result   76 status, play mode, control, M S F (6 bytes)        (2 s after play)
|  84 ReadTheQSubcode result  88 control, track, index, rel M S F, abs M S F (9 bytes)
| 100 AudioPause result    104 AudioStatus result  108 6 bytes (paused)
| 116 AudioPause off (resume) result
| 120 AudioScan forward from track 2 result (then 1 s of scanning)
| 124 AudioControl 128/64 result (after AudioPlay from track 3, result at 176; then 1 s)
| 128 ReadAudioVolume result  132 left, right
| 136 AudioStop result     140 AudioStatus result  144 6 bytes (stopped)
| 152 AudioPlay from logical block 2198 (track 2's first frame on the test discs) result
| 156 AudioStatus result   160 6 bytes (abs should be 00:31:23)
| 168 AudioStop result
| 176 AudioPlay from track 3 result                                              then DON1
| Parameter block at a4+200 (50 bytes).
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built in two halves so the tag is not in the code
	add.l	#0x00000003,%d0
	move.l	%d0,(%a4)
	move.l	#0x43445453,4(%a4)	| 'CDTS'
	move.l	#0x52554E20,8(%a4)	| 'RUN '
	clr.l	48(%a4)
	lea	200(%a4),%a3		| parameter block

| ---- walk the drive queue (DrvQHdr at 0x308, qHead at 0x30A)
	lea	16(%a4),%a1
	moveq	#0,%d7
	move.l	0x30a,%a0
1:	move.l	%a0,%d0
	beq.s	3f
	cmp.w	#8,%d7
	bge.s	2f
	move.w	6(%a0),(%a1)+		| dQDrive
	move.w	8(%a0),(%a1)+		| dQRefNum
2:	addq.w	#1,%d7
	cmp.w	#-62,8(%a0)
	bne.s	4f
	tst.w	50(%a4)
	bne.s	4f
	move.w	6(%a0),48(%a4)
	move.w	8(%a0),50(%a4)
4:	move.l	(%a0),%a0
	bra.s	1b
3:	ext.l	%d7
	move.l	%d7,12(%a4)
	tst.w	50(%a4)
	beq	done

| ---- ReadTOC 1 (first and last track) and 2 (lead-out)
	bsr	clrpb
	move.w	#1,28(%a3)
	move.w	#100,%d1
	bsr	ctl
	move.l	%d0,52(%a4)
	move.w	28(%a3),56(%a4)
	bsr	clrpb
	move.w	#2,28(%a3)
	move.w	#100,%d1
	bsr	ctl
	move.l	%d0,60(%a4)
	move.l	28(%a3),64(%a4)

| ---- AudioPlay from the start of track 2 (position type 2: track number, BCD), stereo
	bsr	clrpb
	move.w	#2,28(%a3)
	move.l	#2,30(%a3)
	move.b	#9,37(%a3)
	move.w	#104,%d1
	bsr	ctl
	move.l	%d0,68(%a4)

	move.l	#120,%a0		| 2 s
	.short	0xA03B			| _Delay

	bsr	status
	move.l	%d0,72(%a4)
	move.l	28(%a3),76(%a4)
	move.w	32(%a3),80(%a4)

	bsr	clrpb
	move.w	#101,%d1		| ReadTheQSubcode
	bsr	ctl
	move.l	%d0,84(%a4)
	move.l	28(%a3),88(%a4)
	move.l	32(%a3),92(%a4)
	move.w	36(%a3),96(%a4)

| ---- pause, status, resume
	bsr	clrpb
	move.l	#1,28(%a3)
	move.w	#105,%d1
	bsr	ctl
	move.l	%d0,100(%a4)
	bsr	status
	move.l	%d0,104(%a4)
	move.l	28(%a3),108(%a4)
	move.w	32(%a3),112(%a4)
	bsr	clrpb
	move.w	#105,%d1
	bsr	ctl
	move.l	%d0,116(%a4)

| ---- AudioScan forward from track 2
	bsr	clrpb
	move.w	#2,28(%a3)
	move.l	#2,30(%a3)
	move.w	#108,%d1
	bsr	ctl
	move.l	%d0,120(%a4)
	move.l	#60,%a0			| 1 s of scanning
	.short	0xA03B			| _Delay

| ---- track 3, then volume: set 128 left, 64 right, 1 s, read it back
	bsr	clrpb
	move.w	#2,28(%a3)
	move.l	#3,30(%a3)
	move.b	#9,37(%a3)
	move.w	#104,%d1
	bsr	ctl
	move.l	%d0,176(%a4)

	bsr	clrpb
	move.b	#128,28(%a3)
	move.b	#64,29(%a3)
	move.w	#109,%d1
	bsr	ctl
	move.l	%d0,124(%a4)
	move.l	#60,%a0
	.short	0xA03B			| _Delay
	bsr	clrpb
	move.w	#112,%d1
	bsr	ctl
	move.l	%d0,128(%a4)
	move.w	28(%a3),132(%a4)

| ---- stop now (position 0), status
	bsr	clrpb
	move.w	#106,%d1
	bsr	ctl
	move.l	%d0,136(%a4)
	bsr	status
	move.l	%d0,140(%a4)
	move.l	28(%a3),144(%a4)
	move.w	32(%a3),148(%a4)

| ---- AudioPlay from logical block 2198 (position type 0), status, stop
	bsr	clrpb
	move.l	#2198,30(%a3)
	move.b	#9,37(%a3)
	move.w	#104,%d1
	bsr	ctl
	move.l	%d0,152(%a4)
	bsr	status
	move.l	%d0,156(%a4)
	move.l	28(%a3),160(%a4)
	move.w	32(%a3),164(%a4)
	bsr	clrpb
	move.w	#106,%d1
	bsr	ctl
	move.l	%d0,168(%a4)

done:	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

| status: AudioStatus (107) into the parameter block; d0 = result
status:	bsr	clrpb
	move.w	#107,%d1
| ctl: d1.w = csCode, csParam already set; d0 = result
ctl:	move.w	48(%a4),22(%a3)
	move.w	50(%a4),24(%a3)
	move.w	%d1,26(%a3)
	move.l	%a3,%a0
	.short	0xA004			| _Control
	ext.l	%d0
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
	.even
