| SCSI Manager test app: what the Mac gets with no SCSI devices (the emulator has no
| SCSI pass-through), and that an unknown SCSIDispatch selector returns an error.
| Results live at A5-400 (a4), as longs:
|   0 'B68KSCSI'  8 status
|  12 SCSIReset result
|  16 IDs 0-6: SCSIGet result << 16 | SCSISelect result (7 longs, to 43)
|  44 SCSIStat value   48 SCSIMgrBusy value
|  52 SCSICmd without a selected target   56 SCSIRead   60 SCSIComplete
|  64 SCSIComplete's stat word   68 its message word
|  72 SCSIMsgIn result   76 SCSIMsgOut result                                then DON1
|  80 set by the host before GO: nonzero calls selector 7 (no parameters) and 20
|  84 selector 7 result   88 selector 20 result   92 1 if a7 came back where it was   then DON2
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built in two halves so the tag is not in the code
	add.l	#0x00000003,%d0
	move.l	%d0,(%a4)
	move.l	#0x53435349,4(%a4)	| 'SCSI'
	move.l	#0x52554E20,8(%a4)	| 'RUN '
	clr.l	80(%a4)
	move.w	#0x5555,66(%a4)		| stat and message words, to see them written
	move.w	#0x5555,70(%a4)

	moveq	#0,%d1			| SCSIReset
	bsr	disp0
	move.l	%d0,12(%a4)

| ---- every ID: SCSIGet, then SCSISelect
	lea	16(%a4),%a2
	moveq	#0,%d7
1:	moveq	#1,%d1			| SCSIGet
	bsr	disp0
	swap	%d0
	clr.w	%d0
	move.l	%d0,(%a2)
	subq.l	#2,%sp
	move.w	%d7,-(%sp)
	move.w	#2,-(%sp)		| SCSISelect
	.short	0xA815			| _SCSIDispatch
	move.w	(%sp)+,%d0
	move.w	%d0,2(%a2)
	addq.l	#4,%a2
	addq.w	#1,%d7
	cmp.w	#7,%d7
	blt.s	1b

	moveq	#10,%d1			| SCSIStat
	bsr	disp0
	move.l	%d0,44(%a4)
	moveq	#14,%d1			| SCSIMgrBusy
	bsr	disp0
	move.l	%d0,48(%a4)

| ---- a command with no target selected
	subq.l	#2,%sp
	pea	cdb(%pc)
	move.w	#6,-(%sp)
	move.w	#3,-(%sp)		| SCSICmd
	.short	0xA815
	move.w	(%sp)+,%d0
	ext.l	%d0
	move.l	%d0,52(%a4)
	subq.l	#2,%sp
	pea	tib(%pc)
	move.w	#5,-(%sp)		| SCSIRead
	.short	0xA815
	move.w	(%sp)+,%d0
	ext.l	%d0
	move.l	%d0,56(%a4)
	subq.l	#2,%sp
	pea	66(%a4)			| stat
	pea	70(%a4)			| message
	move.l	#60,-(%sp)		| 1 s
	move.w	#4,-(%sp)		| SCSIComplete
	.short	0xA815
	move.w	(%sp)+,%d0
	ext.l	%d0
	move.l	%d0,60(%a4)
	move.w	66(%a4),%d0
	ext.l	%d0
	move.l	%d0,64(%a4)
	move.w	70(%a4),%d0
	ext.l	%d0
	move.l	%d0,68(%a4)
	subq.l	#2,%sp
	pea	96(%a4)
	move.w	#12,-(%sp)		| SCSIMsgIn
	.short	0xA815
	move.w	(%sp)+,%d0
	ext.l	%d0
	move.l	%d0,72(%a4)
	subq.l	#2,%sp
	clr.w	-(%sp)
	move.w	#13,-(%sp)		| SCSIMsgOut
	.short	0xA815
	move.w	(%sp)+,%d0
	ext.l	%d0
	move.l	%d0,76(%a4)

	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo

| ---- unknown selectors, if the host asks (before the fix this ends the emulator)
	tst.l	80(%a4)
	beq.s	2f
	move.l	%sp,%d6
	moveq	#7,%d1
	bsr	disp0
	move.l	%d0,84(%a4)
	moveq	#20,%d1
	bsr	disp0
	move.l	%d0,88(%a4)
	moveq	#0,%d0
	cmp.l	%sp,%d6
	seq	%d0
	and.l	#1,%d0
	move.l	%d0,92(%a4)
2:	move.l	#0x444F4E32,8(%a4)	| 'DON2'
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

| disp0: SCSIDispatch selector d1.w with no parameters; d0 = result
disp0:	subq.l	#2,%sp
	move.w	%d1,-(%sp)
	.short	0xA815			| _SCSIDispatch
	move.w	(%sp)+,%d0
	ext.l	%d0
	rts

waitgo:	move.l	0x16a,%d5		| Ticks; give up after 60 s
	add.l	#3600,%d5
1:	cmp.l	#0x474F2121,8(%a4)	| 'GO!!'
	beq	2f
	cmp.l	0x16a,%d5
	bhi	1b
2:	rts

cdb:	.byte	0x12, 0, 0, 0, 36, 0	| INQUIRY
tib:	.short	2			| scNoInc
	.long	0x1000, 36
	.short	7			| scStop
	.long	0, 0
	.even
