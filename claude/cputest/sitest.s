| Sound input test app: asks the Sound Input Manager for its devices, opens
| the default one and records from it. Results live at A5-2000 (a4):
|   0 'B68KSITS'  8 status
|  12 Gestalt 'snd ' result   16 response
|  20 devices listed (long)
|  40 + 40*i, i = 0..3: SPBGetIndexedDevice(i+1) result.l, then name (32 bytes)
| 200 SPBOpenDevice("") result   204 refnum
| 208 SPBGetDeviceInfo 'name' result   212 name (32 bytes)
| 248 SPBCloseDevice result         252 a4 (Mac address, to find the buffers)
| 256 'srat' result 260 rate   264 'ssiz' result 268 size.w   272 'chan' result 276 channels.w
| 280 'twos' result 284 twos.w
| 288 buffer 1 (sync, 8-bit, 0.5 s)   292 buffer 2 (sync, 16-bit)   380 buffer 3 (async)
| 296 sync SPBRecord result  300 count  304 SPB error  308 ticks taken
| 312 'ssiz' 16 result  316 16-bit SPBRecord result  320 count  324 'ssiz' 8 result
| 328 async SPBRecord (1 s, interrupt and completion routines) result
| 332 interrupt routine calls  336 bytes they were given  340 completion routine ran
| 344 SPB error  348 count  352 ticks waited  372 last D1 (size)  376 last D0 (peak)
| 356 async SPBRecord (5 s) result  360 SPBStopRecording after 30 ticks  364 SPB error  368 count
| 988 empty string; 990 icon handle; 1000 Str255 buffer; 600 SPB (38 bytes)
	.text
	.globl	start
start:
	lea	-2000(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built in two halves so the tag is not in the code
	add.l	#0x00000003,%d0
	move.l	%d0,(%a4)
	move.l	#0x53495453,4(%a4)	| 'SITS'
	move.l	#0x52554E20,8(%a4)	| 'RUN '
	lea	12(%a4),%a0		| clear the results
	move.w	#(400-12)/4-1,%d0
0:	clr.l	(%a0)+
	dbra	%d0,0b
	move.l	%a4,252(%a4)
	clr.w	988(%a4)

	move.l	#0x736E6420,%d0		| 'snd '
	.short	0xA1AD			| _Gestalt
	ext.l	%d0
	move.l	%d0,12(%a4)
	move.l	%a0,16(%a4)

| ---- SPBGetIndexedDevice(1..4)
	moveq	#1,%d6
	moveq	#0,%d7
	lea	40(%a4),%a2
1:	clr.b	1000(%a4)
	clr.w	-(%sp)
	move.w	%d6,-(%sp)
	pea	1000(%a4)
	pea	990(%a4)
	move.l	#0x05140014,%d0
	.short	0xA800			| _SoundDispatch
	move.w	(%sp)+,%d0
	ext.l	%d0
	move.l	%d0,(%a2)
	lea	1000(%a4),%a0
	lea	4(%a2),%a1
	moveq	#31,%d1
2:	move.b	(%a0)+,(%a1)+
	dbra	%d1,2b
	tst.l	%d0
	bne.s	3f
	addq.l	#1,%d7
3:	lea	40(%a2),%a2
	addq.w	#1,%d6
	cmp.w	#4,%d6
	ble.s	1b
	move.l	%d7,20(%a4)

| ---- SPBOpenDevice("", siWritePermission, &refnum)
	clr.l	204(%a4)
	clr.w	-(%sp)
	pea	988(%a4)
	move.w	#1,-(%sp)
	pea	204(%a4)
	move.l	#0x05180014,%d0
	.short	0xA800
	move.w	(%sp)+,%d0
	ext.l	%d0
	move.l	%d0,200(%a4)
	bne	done

| ---- SPBGetDeviceInfo: name, rate, size, channels, two's complement
	clr.b	1000(%a4)
	move.l	#0x6E616D65,%d1		| 'name'
	lea	1000(%a4),%a1
	bsr	getinfo
	move.l	%d0,208(%a4)
	lea	1000(%a4),%a0
	lea	212(%a4),%a1
	moveq	#31,%d1
4:	move.b	(%a0)+,(%a1)+
	dbra	%d1,4b
	move.l	#0x73726174,%d1		| 'srat'
	lea	260(%a4),%a1
	bsr	getinfo
	move.l	%d0,256(%a4)
	move.l	#0x7373697A,%d1		| 'ssiz'
	lea	268(%a4),%a1
	bsr	getinfo
	move.l	%d0,264(%a4)
	move.l	#0x6368616E,%d1		| 'chan'
	lea	276(%a4),%a1
	bsr	getinfo
	move.l	%d0,272(%a4)
	move.l	#0x74776F73,%d1		| 'twos'
	lea	284(%a4),%a1
	bsr	getinfo
	move.l	%d0,280(%a4)

| ---- buffers
	move.l	#11128,%d0
	.short	0xA11E			| _NewPtr
	move.l	%a0,288(%a4)
	move.l	#11128,%d0
	.short	0xA11E
	move.l	%a0,292(%a4)
	move.l	#111272,%d0
	.short	0xA11E
	move.l	%a0,380(%a4)
	tst.l	288(%a4)
	beq	close
	tst.l	292(%a4)
	beq	close
	tst.l	380(%a4)
	beq	close

| ---- synchronous recording, 8-bit, 0.5 s
	move.l	#11127,%d0
	move.l	288(%a4),%a1
	bsr	spbinit
	move.l	0x16a,%d6
	clr.w	-(%sp)
	pea	600(%a4)
	clr.w	-(%sp)			| synchronous
	move.l	#0x03200014,%d0		| SPBRecord
	.short	0xA800
	move.w	(%sp)+,%d0
	ext.l	%d0
	move.l	%d0,296(%a4)
	move.l	0x16a,%d0
	sub.l	%d6,%d0
	move.l	%d0,308(%a4)
	move.l	604(%a4),300(%a4)
	move.w	632(%a4),%d0
	ext.l	%d0
	move.l	%d0,304(%a4)

| ---- 16-bit, 0.25 s
	move.w	#16,1000(%a4)
	move.l	#0x7373697A,%d1		| 'ssiz'
	lea	1000(%a4),%a1
	bsr	setinfo
	move.l	%d0,312(%a4)
	move.l	#11128,%d0
	move.l	292(%a4),%a1
	bsr	spbinit
	clr.w	-(%sp)
	pea	600(%a4)
	clr.w	-(%sp)
	move.l	#0x03200014,%d0
	.short	0xA800
	move.w	(%sp)+,%d0
	ext.l	%d0
	move.l	%d0,316(%a4)
	move.l	604(%a4),320(%a4)
	move.w	#8,1000(%a4)
	move.l	#0x7373697A,%d1
	lea	1000(%a4),%a1
	bsr	setinfo
	move.l	%d0,324(%a4)

| ---- asynchronous, 1 s, with interrupt and completion routines
	move.l	#22254,%d0
	move.l	380(%a4),%a1
	bsr	spbinit
	lea	compl(%pc),%a0
	move.l	%a0,620(%a4)
	lea	intr(%pc),%a0
	move.l	%a0,624(%a4)
	clr.w	-(%sp)
	pea	600(%a4)
	move.w	#0x0100,-(%sp)		| asynchronous
	move.l	#0x03200014,%d0
	.short	0xA800
	move.w	(%sp)+,%d0
	ext.l	%d0
	move.l	%d0,328(%a4)
	bne.s	6f
	move.l	0x16a,%d6
	move.l	%d6,%d5
	add.l	#300,%d5
5:	tst.w	632(%a4)		| error > 0 while recording
	ble.s	6f
	cmp.l	0x16a,%d5
	bhi.s	5b
6:	move.l	0x16a,%d0
	sub.l	%d6,%d0
	move.l	%d0,352(%a4)
	move.w	632(%a4),%d0
	ext.l	%d0
	move.l	%d0,344(%a4)
	move.l	604(%a4),348(%a4)

| ---- asynchronous, 5 s, stopped after 30 ticks
	move.l	#111272,%d0
	move.l	380(%a4),%a1
	bsr	spbinit
	clr.w	-(%sp)
	pea	600(%a4)
	move.w	#0x0100,-(%sp)
	move.l	#0x03200014,%d0
	.short	0xA800
	move.w	(%sp)+,%d0
	ext.l	%d0
	move.l	%d0,356(%a4)
	bne.s	close
	move.l	0x16a,%d5
	add.l	#30,%d5
7:	cmp.l	0x16a,%d5
	bhi.s	7b
	clr.w	-(%sp)
	move.l	204(%a4),-(%sp)
	move.l	#0x02300014,%d0		| SPBStopRecording
	.short	0xA800
	move.w	(%sp)+,%d0
	ext.l	%d0
	move.l	%d0,360(%a4)
	move.l	0x16a,%d5
	add.l	#120,%d5
8:	tst.w	632(%a4)
	ble.s	9f
	cmp.l	0x16a,%d5
	bhi.s	8b
9:	move.w	632(%a4),%d0
	ext.l	%d0
	move.l	%d0,364(%a4)
	move.l	604(%a4),368(%a4)

| ---- SPBCloseDevice(refnum)
close:	clr.w	-(%sp)
	move.l	204(%a4),-(%sp)
	move.l	#0x021C0014,%d0
	.short	0xA800
	move.w	(%sp)+,%d0
	ext.l	%d0
	move.l	%d0,248(%a4)

done:	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

| getinfo/setinfo: d1 = selector, a1 = data; d0 = result
getinfo: move.l	#0x06380014,%d2
	bra.s	1f
setinfo: move.l	#0x063C0014,%d2
1:	clr.w	-(%sp)
	move.l	204(%a4),-(%sp)
	move.l	%d1,-(%sp)
	move.l	%a1,-(%sp)
	move.l	%d2,%d0
	.short	0xA800
	move.w	(%sp)+,%d0
	ext.l	%d0
	rts

| spbinit: d0 = count and buffer length, a1 = buffer
spbinit: lea	600(%a4),%a0
	move.l	204(%a4),(%a0)+		| inRefNum
	move.l	%d0,(%a0)+		| count
	clr.l	(%a0)+			| milliseconds
	move.l	%d0,(%a0)+		| bufferLength
	move.l	%a1,(%a0)+		| bufferPtr
	clr.l	(%a0)+			| completionRoutine
	clr.l	(%a0)+			| interruptRoutine
	move.l	%a4,(%a0)+		| userLong: our results
	clr.w	(%a0)+			| error
	clr.l	(%a0)			| unused1
	rts

| Sound input interrupt routine: A0 SPB, A1 samples, D0 peak, D1 size; keeps all registers
intr:	move.l	%a1,-(%sp)
	move.l	28(%a0),%a1
	addq.l	#1,332(%a1)
	add.l	%d1,336(%a1)
	move.l	%d1,372(%a1)
	move.l	%d0,376(%a1)
	move.l	(%sp)+,%a1
	rts

| Completion routine: pascal (SPBPtr)
compl:	move.l	(%sp)+,%a1
	move.l	(%sp)+,%a0
	move.l	28(%a0),%a0
	move.l	#1,340(%a0)
	jmp	(%a1)

waitgo:	move.l	0x16a,%d5		| Ticks; give up after 60 s
	add.l	#3600,%d5
1:	cmp.l	#0x474F2121,8(%a4)	| 'GO!!'
	beq	2f
	cmp.l	0x16a,%d5
	bhi	1b
2:	rts
	.even
