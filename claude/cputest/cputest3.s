| CPU core test app 3: master stack, MOVEM, trace, odd jumps and illegal
| forms. Results live at A5-400 (a4):
|   0 'B68KCPU3'  8 status  12 handler continue address
|  16 stacked PC  20 frame format word  24 first trace PC  28 TRAP #8 mode
|  32+4*n result slot n
| Interrupts are masked while the tests run.
| Instructions the assembler rejects for -m68040 are written as .short.
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built in two halves so the tag is not in the code
	add.l	#0x00000003,%d0
	move.l	%d0,(%a4)
	move.l	#0x43505530,%d0
	addq.l	#3,%d0
	move.l	%d0,4(%a4)
	move.l	#0x52554E20,8(%a4)	| 'RUN '
	clr.l	32+27*4(%a4)

	move.w	%sr,-(%sp)
	ori.w	#0x0700,%sr
	movec	%vbr,%a3
	move.l	0x0c(%a3),-(%sp)
	move.l	0x10(%a3),-(%sp)
	move.l	0x24(%a3),-(%sp)
	move.l	0xa0(%a3),-(%sp)
	lea	aehandler(%pc),%a0
	move.l	%a0,0x0c(%a3)		| address error
	lea	handler(%pc),%a0
	move.l	%a0,0x10(%a3)		| illegal instruction
	lea	trhandler(%pc),%a0
	move.l	%a0,0x24(%a3)		| trace
	lea	htrap(%pc),%a0
	move.l	%a0,0xa0(%a3)		| TRAP #8

| ---- slot 0: MOVEC URP,D0 (legal on the 68040 only)
	lea	c0(%pc),%a0
	bsr	prep
	.short	0x4E7A,0x0806
c0:	moveq	#0,%d6
	bsr	savefmt

| ---- slots 1-4: TRAP #8 on the master stack (M set)
| 1 M bit in the handler, 2 handler A7 - MSP top, 3 A7 after RTE - MSP top,
| 4 A7 after clearing M - ISP before
	move.l	#1,28(%a4)
	move.l	%sp,%d7
	lea	mtop(%pc),%a0
	movec	%a0,%msp
	ori.w	#0x1000,%sr
	trap	#8
	move.l	%sp,32+3*4(%a4)
	andi.w	#0xefff,%sr
	move.l	%sp,%d0
	sub.l	%d7,%d0
	move.l	%d0,32+4*4(%a4)
	move.l	%d7,%sp
	lea	mtop(%pc),%a0
	move.l	%a0,%d0
	sub.l	%d0,32+2*4(%a4)
	sub.l	%d0,32+3*4(%a4)

| ---- slots 5-6: MOVEM to -(A0) with A0 in the list: stored A0 - initial A0
	moveq	#49,%d2
1:	lea	-64(%sp),%a0
	move.l	%a0,%d1
	movem.l	%d0/%a0,-(%a0)
	dbra	%d2,1b
	move.l	4(%a0),%d0
	sub.l	%d1,%d0
	move.l	%d0,32+5*4(%a4)
	moveq	#49,%d2
1:	lea	-64(%sp),%a0
	move.l	%a0,%d1
	movem.w	%a0,-(%a0)
	dbra	%d2,1b
	move.w	(%a0),%d0
	sub.w	%d1,%d0
	ext.l	%d0
	move.l	%d0,32+6*4(%a4)

| ---- slot 24: MOVEM.L A0/A1/A2,-(A0): A0 is stored after A2 and A1
	moveq	#49,%d2
1:	lea	-64(%sp),%a0
	move.l	%a0,%d1
	movem.l	%a0-%a2,-(%a0)
	dbra	%d2,1b
	move.l	(%a0),%d0
	sub.l	%d1,%d0
	move.l	%d0,32+24*4(%a4)

| ---- slots 7-8: first trace PC after TRAP #8 with T1 set,
| minus the handler (7) and minus the instruction after the next one (8)
	clr.l	28(%a4)
	clr.l	24(%a4)
	ori.w	#0x8000,%sr
	trap	#8
	nop
t1e:	nop
	andi.w	#0x3fff,%sr
	move.l	24(%a4),%d0
	lea	htrap(%pc),%a0
	sub.l	%a0,%d0
	move.l	%d0,32+7*4(%a4)
	move.l	24(%a4),%d0
	lea	t1e(%pc),%a0
	sub.l	%a0,%d0
	move.l	%d0,32+8*4(%a4)

| ---- slots 9-10: first trace PC with T0 set, over SUBQ.W #8,(A0) (no change
| of flow) then ANDI to SR, minus the ANDI (9) and minus the next one (10)
	clr.l	24(%a4)
	moveq	#1,%d0
	lea	-64(%sp),%a0
	ori.w	#0x4000,%sr
	subq.w	#8,(%a0)
t0a:	andi.w	#0x3fff,%sr
t0b:	nop
	move.l	24(%a4),%d0
	lea	t0a(%pc),%a0
	sub.l	%a0,%d0
	move.l	%d0,32+9*4(%a4)
	move.l	24(%a4),%d0
	lea	t0b(%pc),%a0
	sub.l	%a0,%d0
	move.l	%d0,32+10*4(%a4)

| ---- slots 11-12: JMP to an odd address: frame format, 'NOEX' if none
	lea	c11(%pc),%a0
	bsr	prep
	clr.l	32+12*4(%a4)
	move.l	%sp,%d7
	lea	oddt+1(%pc),%a0
	jmp	(%a0)
oddcont:
	move.l	#0x4E4F4558,32+12*4(%a4)	| 'NOEX'
c11:	moveq	#11*4,%d6
	bsr	savefmt

| ---- slots 13-14: BCHG D0,(d16,PC): frame format, stacked PC - insn
	lea	c13(%pc),%a0
	bsr	prep
	moveq	#0,%d0
i13:	.short	0x017A
	.short	bchgw-.
c13:	moveq	#13*4,%d6
	bsr	savefmt
	lea	i13(%pc),%a0
	moveq	#14*4,%d6
	bsr	pcdiff

| ---- slot 15: BTST #0,#$FF: frame format
	lea	c15(%pc),%a0
	bsr	prep
	.short	0x083C,0x0000,0x00FF
c15:	moveq	#15*4,%d6
	bsr	savefmt

| ---- slots 16-23: BKPT #0, CALLM #0,(A0), RTM D0, MOVEC PCR,D0:
| frame format, stacked PC - insn
	lea	c16(%pc),%a0
	bsr	prep
i16:	.short	0x4848
c16:	moveq	#16*4,%d6
	bsr	savefmt
	lea	i16(%pc),%a0
	moveq	#17*4,%d6
	bsr	pcdiff

	lea	c18(%pc),%a0
	bsr	prep
	lea	bchgw(%pc),%a0
i18:	.short	0x06D0,0x0000
c18:	moveq	#18*4,%d6
	bsr	savefmt
	lea	i18(%pc),%a0
	moveq	#19*4,%d6
	bsr	pcdiff

	lea	c20(%pc),%a0
	bsr	prep
i20:	.short	0x06C0
c20:	moveq	#20*4,%d6
	bsr	savefmt
	lea	i20(%pc),%a0
	moveq	#21*4,%d6
	bsr	pcdiff

	lea	c22(%pc),%a0
	bsr	prep
i22:	.short	0x4E7A,0x0808
c22:	moveq	#22*4,%d6
	bsr	savefmt
	lea	i22(%pc),%a0
	moveq	#23*4,%d6
	bsr	pcdiff

| ---- slots 28-63 and 66-69: odd targets for the other jumps, 4 slots each
| (see oddrec). Each runs 20 times so the JIT compiles it; the last run is
| kept. 64-65: stacked SR after RTR and RTE.
	lea	tjsr(%pc),%a2
	bsr	run20
	lea	trts(%pc),%a2
	bsr	run20
	lea	trtd(%pc),%a2
	bsr	run20
	lea	trtr(%pc),%a2
	bsr	run20
	lea	trte(%pc),%a2
	bsr	run20
	lea	tbsr(%pc),%a2
	bsr	run20
	lea	tbne(%pc),%a2
	bsr	run20
	lea	tbeq(%pc),%a2
	bsr	run20
	lea	tdbf(%pc),%a2
	bsr	run20
	lea	tjmpx(%pc),%a2
	bsr	run20

| ---- slots 25-26: traces counted over BSR tsub (run 50 times first, so the
| JIT has compiled it) up to the ANDI that clears T: T0 (25) and T1 (26).
| Slot 27 holds the count address while counting.
	moveq	#49,%d2
1:	bsr	tsub
	dbra	%d2,1b
	lea	32+25*4(%a4),%a0
	clr.l	(%a0)
	move.l	%a0,32+27*4(%a4)
	ori.w	#0x4000,%sr
	bsr	tsub
	andi.w	#0x3fff,%sr
	lea	32+26*4(%a4),%a0
	clr.l	(%a0)
	move.l	%a0,32+27*4(%a4)
	ori.w	#0x8000,%sr
	bsr	tsub
	andi.w	#0x3fff,%sr
	clr.l	32+27*4(%a4)

	move.l	(%sp)+,0xa0(%a3)
	move.l	(%sp)+,0x24(%a3)
	move.l	(%sp)+,0x10(%a3)
	move.l	(%sp)+,0x0c(%a3)
	move.w	(%sp)+,%sr

	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo
	move.l	#0x444F4E32,8(%a4)	| 'DON2': no second phase
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

| a0 = continue address
prep:	move.l	%a0,12(%a4)
	clr.l	16(%a4)
	clr.l	20(%a4)
	rts

| d6 = slot*4; stores the frame format word (0 if nothing trapped)
savefmt:
	move.l	20(%a4),32(%a4,%d6.w)
	rts

| a0 = instruction, d6 = slot*4; stores stacked PC - instruction
pcdiff:	move.l	16(%a4),%d0
	sub.l	%a0,%d0
	move.l	%d0,32(%a4,%d6.w)
	rts

| Waits up to 60 s for the host to write 'GO!!'.
waitgo:	move.l	0x16a,%d5
	add.l	#3600,%d5
1:	cmp.l	#0x474F2121,8(%a4)
	beq	2f
	cmp.l	0x16a,%d5
	bhi	1b
2:	rts

| a2 = test routine; runs it 20 times.
run20:	moveq	#19,%d2
1:	jsr	(%a2)
	dbra	%d2,1b
	rts

| d6 = first slot*4, a0 = PC reference, a1 = fault address reference.
| Stores the frame format word, stacked PC - a0, handler A7 - d7 and
| fault address - a1.
oddrec:	move.l	20(%a4),32(%a4,%d6.w)
	move.l	16(%a4),%d0
	sub.l	%a0,%d0
	move.l	%d0,36(%a4,%d6.w)
	move.l	aerec(%pc),%d0
	sub.l	%d7,%d0
	move.l	%d0,40(%a4,%d6.w)
	move.l	aerec+4(%pc),%d0
	sub.l	%a1,%d0
	move.l	%d0,44(%a4,%d6.w)
	rts

| JSR (A0) to oddp+1 (A0 loaded from memory, so the JIT does not know it)
tjsr:	lea	1f(%pc),%a0
	bsr	prep
	move.l	%sp,%d7
	pea	oddp+1(%pc)
	move.l	(%sp)+,%a0
	jsr	(%a0)
1:	moveq	#28*4,%d6
	lea	oddp+1(%pc),%a0
	move.l	%a0,%a1
	bra	oddrec

| RTS to oddp+1
trts:	lea	1f(%pc),%a0
	bsr	prep
	move.l	%sp,%d7
	pea	oddp+1(%pc)
2:	rts
1:	move.w	#32*4,%d6
	lea	2b(%pc),%a0
	lea	oddp+1(%pc),%a1
	bra	oddrec

| RTD #8 to oddp+1 (16 bytes kept below the return address for the +8)
trtd:	lea	-16(%sp),%sp
	lea	1f(%pc),%a0
	bsr	prep
	move.l	%sp,%d7
	pea	oddp+1(%pc)
2:	.short	0x4E74,8
1:	move.w	#36*4,%d6
	lea	2b(%pc),%a0
	lea	oddp+1(%pc),%a1
	bsr	oddrec
	lea	16(%sp),%sp
	rts

| RTR to oddp+1 with CCR 0x1f popped over CCR 0
trtr:	lea	1f(%pc),%a0
	bsr	prep
	move.l	%sp,%d7
	pea	oddp+1(%pc)
	move.w	#0x1f,-(%sp)
	move.w	#0,%ccr
2:	.short	0x4E77
1:	move.w	#40*4,%d6
	lea	2b(%pc),%a0
	lea	oddp+1(%pc),%a1
	bsr	oddrec
	move.l	aerec+8(%pc),32+64*4(%a4)
	rts

| RTE (format 0, SR 0x271f) to oddp+1 from SR 0x2700
trte:	lea	1f(%pc),%a0
	bsr	prep
	move.l	%sp,%d7
	clr.w	-(%sp)
	pea	oddp+1(%pc)
	move.w	#0x271f,-(%sp)
	move.w	#0,%ccr
2:	rte
1:	move.w	#44*4,%d6
	lea	2b(%pc),%a0
	lea	oddp+1(%pc),%a1
	bsr	oddrec
	move.l	aerec+8(%pc),32+65*4(%a4)
	rts

| BSR.B +1; without the exception it ends at noex
tbsr:	lea	1f(%pc),%a0
	bsr	prep
	move.l	%sp,%d7
2:	.short	0x6101
	.byte	0x00,0x60,0x01,0x00
	bra	noex
1:	move.w	#48*4,%d6
	lea	2b(%pc),%a0
	lea	3(%a0),%a1
	bra	oddrec

| BNE.S +1, taken
tbne:	lea	1f(%pc),%a0
	bsr	prep
	move.l	%sp,%d7
	moveq	#1,%d0
2:	.short	0x6601
	.byte	0x00,0x60,0x01,0x00
	bra	noex
1:	move.w	#52*4,%d6
	lea	2b(%pc),%a0
	lea	3(%a0),%a1
	bra	oddrec

| BEQ.S +1, not taken: falls through to noex unless it traps
tbeq:	lea	1f(%pc),%a0
	bsr	prep
	move.l	%sp,%d7
	moveq	#1,%d0
2:	.short	0x6701
	bra.s	noex
1:	move.w	#56*4,%d6
	lea	2b(%pc),%a0
	lea	3(%a0),%a1
	bra	oddrec

| DBF D0,+1 with D0 = 0 (the loop ends): falls through to noex unless it traps
tdbf:	lea	1f(%pc),%a0
	bsr	prep
	move.l	%sp,%d7
	moveq	#0,%d0
2:	.short	0x51C8,0x0001
	bra	noex
1:	move.w	#60*4,%d6
	lea	2b(%pc),%a0
	lea	3(%a0),%a1
	bra	oddrec

| JMP (0,A0,D0.W) to oddp+1: the stacked PC is the JMP + 6 (fs-uae)
tjmpx:	lea	1f(%pc),%a0
	bsr	prep
	move.l	%sp,%d7
	lea	oddp+1(%pc),%a0
	moveq	#0,%d0
2:	.short	0x4EF0,0x0000
1:	move.w	#66*4,%d6
	lea	2b(%pc),%a0
	lea	oddp+1(%pc),%a1
	bra	oddrec

| No exception: back to the continue address with format 0.
noex:	move.l	%d7,%sp
	move.l	12(%a4),%a0
	jmp	(%a0)

| Records the first exception only, then returns to the continue address
| in supervisor mode.
handler:
	tst.w	22(%a4)
	bne	1f
	move.l	2(%sp),16(%a4)
	move.w	6(%sp),22(%a4)
1:	move.l	12(%a4),2(%sp)
	ori.w	#0x2000,(%sp)
	rte

| Address error: records the frame (and A7, fault address and SR in aerec),
| then drops it (A7 from d7) and goes to the continue address.
aehandler:
	tst.w	22(%a4)
	bne	1f
	move.l	2(%sp),16(%a4)
	move.w	6(%sp),22(%a4)
	lea	aerec(%pc),%a0
	move.l	%sp,(%a0)
	clr.l	8(%a0)
	move.w	(%sp),10(%a0)
	move.l	8(%sp),4(%a0)		| format 2: fault address
	cmp.b	#0x20,6(%sp)
	beq	1f
	move.l	0x10(%sp),4(%a0)	| format B: data cycle fault address
1:	move.l	%d7,%sp
	move.l	12(%a4),%a0
	jmp	(%a0)

| Trace: when slot 27 holds an address, counts there and returns with T kept;
| otherwise records the first stacked PC and clears T1/T0 in the stacked SR.
trhandler:
	tst.l	32+27*4(%a4)
	beq	2f
	move.l	%a0,-(%sp)
	move.l	32+27*4(%a4),%a0
	addq.l	#1,(%a0)
	move.l	(%sp)+,%a0
	rte
2:	tst.l	24(%a4)
	bne	1f
	move.l	2(%sp),24(%a4)
1:	andi.w	#0x3fff,(%sp)
	rte

| Under T0: BSR, two taken BNEs, BRA and RTS change the flow (5 traces, 6 with
| the ANDI to SR after). Under T1: 9 instructions here (11 with BSR and ANDI).
tsub:	moveq	#3,%d1
1:	subq.w	#1,%d1
	bne.s	1b
	bra.s	2f
	nop
2:	rts

| TRAP #8: in mode 1 records the M bit and A7, then returns.
htrap:	tst.l	28(%a4)
	beq	1f
	move.w	%sr,%d0
	and.l	#0x1000,%d0
	move.l	%d0,32+1*4(%a4)
	move.l	%sp,32+2*4(%a4)
	clr.l	28(%a4)
1:	rte

| Odd jump target: at oddt+1 the word 0x6005 is BRA.S to oddt+8.
	.even
oddt:	.byte	0x00,0x60,0x05,0x00
	.short	0,0
	bra	oddcont

| Odd target pad: at oddp+1 the word 0x6003 is BRA.S to oddp+6.
	.even
oddp:	.byte	0x00,0x60,0x03,0x00
	.short	0
	bra	noex

| Address error handler record: A7, fault address, stacked SR (long)
	.even
aerec:	.space	12

	.even
bchgw:	.short	0
mstack:	.space	64
mtop:
