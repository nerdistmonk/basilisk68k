| CPU core test app. Results live at A5-400 (a4):
|   0 'B68KCPU1'  8 status  12 handler continue address
|  16 stacked PC  20 frame format word  24 frame address field
|  32+4*n result slot n
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built in two halves so the tag is not in the code
	add.l	#0x00000003,%d0
	move.l	%d0,(%a4)
	move.l	#0x43505530,%d0
	addq.l	#1,%d0
	move.l	%d0,4(%a4)
	move.l	#0x52554E20,8(%a4)	| 'RUN '

	movec	%vbr,%a3
	move.l	0x18(%a3),-(%sp)
	move.l	0x1c(%a3),-(%sp)
	lea	handler(%pc),%a0
	move.l	%a0,0x18(%a3)
	move.l	%a0,0x1c(%a3)

| ---- slots 0-4: CHK.W
	lea	c1(%pc),%a0
	bsr	prep
	move.l	#-1,%d0
	moveq	#10,%d1
i1:	chk.w	%d1,%d0
c1:	lea	i1(%pc),%a0
	moveq	#0,%d6
	bsr	save

| ---- slots 5-9: TRAPT
	lea	c2(%pc),%a0
	bsr	prep
i2:	trapt
c2:	lea	i2(%pc),%a0
	moveq	#20,%d6
	bsr	save

| ---- slots 10-14: TRAPT.W #imm
	lea	c3(%pc),%a0
	bsr	prep
i3:	trapt.w	#0x1234
c3:	lea	i3(%pc),%a0
	moveq	#40,%d6
	bsr	save

| ---- slots 15-19: CHK2.L out of range
	lea	bounds(%pc),%a1
	clr.l	(%a1)
	move.l	#50,4(%a1)
	lea	c4(%pc),%a0
	bsr	prep
	moveq	#100,%d0
i4:	chk2.l	(%a1),%d0
c4:	lea	i4(%pc),%a0
	moveq	#60,%d6
	bsr	save

| ---- slots 20-23: CMP2.L flags (lower 10, upper 5 wraps)
	lea	bounds(%pc),%a1
	moveq	#10,%d0
	move.l	%d0,(%a1)
	moveq	#5,%d0
	move.l	%d0,4(%a1)
	moveq	#20,%d0
	cmp2.l	(%a1),%d0
	bsr	ccr_to_d7
	move.l	%d7,32+20*4(%a4)
	moveq	#3,%d0
	cmp2.l	(%a1),%d0
	bsr	ccr_to_d7
	move.l	%d7,32+21*4(%a4)
	moveq	#7,%d0
	cmp2.l	(%a1),%d0
	bsr	ccr_to_d7
	move.l	%d7,32+22*4(%a4)
	clr.l	(%a1)
	move.l	#50,4(%a1)
	moveq	#50,%d0
	cmp2.l	(%a1),%d0
	bsr	ccr_to_d7
	move.l	%d7,32+23*4(%a4)

| ---- slots 24-26: CAS2.L success
	lea	m1(%pc),%a0
	lea	m2(%pc),%a1
	moveq	#1,%d0
	move.l	%d0,(%a0)
	moveq	#2,%d1
	move.l	%d1,(%a1)
	moveq	#0x11,%d2
	moveq	#0x22,%d3
	cas2.l	%d0:%d1,%d2:%d3,(%a0):(%a1)
	bsr	ccr_to_d7
	move.l	(%a0),32+24*4(%a4)
	move.l	(%a1),32+25*4(%a4)
	move.l	%d7,32+26*4(%a4)

| ---- slots 27-32: CAS2.L failure
	moveq	#1,%d0
	move.l	%d0,(%a0)
	moveq	#2,%d0
	move.l	%d0,(%a1)
	moveq	#5,%d0
	moveq	#6,%d1
	moveq	#0x11,%d2
	moveq	#0x22,%d3
	cas2.l	%d0:%d1,%d2:%d3,(%a0):(%a1)
	bsr	ccr_to_d7
	move.l	%d0,32+27*4(%a4)
	move.l	%d1,32+28*4(%a4)
	move.l	%d2,32+29*4(%a4)
	move.l	%d3,32+30*4(%a4)
	move.l	(%a0),32+31*4(%a4)
	move.l	%d7,32+32*4(%a4)

| ---- slots 33-34: CAS2.W success
	move.w	#0x1111,(%a0)
	move.w	#0x2222,(%a1)
	move.l	#0x1111,%d0
	move.l	#0x2222,%d1
	move.l	#0xaaaa,%d2
	move.l	#0xbbbb,%d3
	cas2.w	%d0:%d1,%d2:%d3,(%a0):(%a1)
	clr.l	%d4
	move.w	(%a0),%d4
	move.l	%d4,32+33*4(%a4)
	move.w	(%a1),%d4
	move.l	%d4,32+34*4(%a4)

| ---- slots 35-38: CAS2.W failure
	move.w	#0x1234,(%a0)
	move.w	#0x5678,(%a1)
	move.l	#0xffff0000,%d0
	move.l	#0xeeee0000,%d1
	moveq	#0x11,%d2
	moveq	#0x22,%d3
	cas2.w	%d0:%d1,%d2:%d3,(%a0):(%a1)
	move.l	%d0,32+35*4(%a4)
	move.l	%d1,32+36*4(%a4)
	move.l	%d2,32+37*4(%a4)
	move.l	%d3,32+38*4(%a4)

| ---- slots 39-40: CAS.B / CAS.W failure keep the upper part of Dc
	move.b	#0x99,(%a0)
	move.l	#0x12345678,%d1
	moveq	#0,%d2
	cas.b	%d1,%d2,(%a0)
	move.l	%d1,32+39*4(%a4)
	move.w	#0x8001,(%a0)
	move.l	#0x12345678,%d1
	cas.w	%d1,%d2,(%a0)
	move.l	%d1,32+40*4(%a4)

| ---- slots 41-46: bitfields on Dn that wrap past bit 0
	move.l	#0x80000001,%d0
	bfextu	%d0{#31:#2},%d1
	move.l	%d1,32+41*4(%a4)
	moveq	#0,%d0
	moveq	#3,%d1
	bfins	%d1,%d0{#31:#2}
	move.l	%d0,32+42*4(%a4)
	moveq	#-1,%d0
	move.l	#0x100,%d1
	bfins	%d1,%d0{#0:#8}
	bsr	ccr_to_d7
	move.l	%d7,32+43*4(%a4)
	move.l	%d0,32+44*4(%a4)
	move.l	#0x80000001,%d0
	bfchg	%d0{#31:#2}
	move.l	%d0,32+45*4(%a4)
	move.l	#0x80000000,%d0
	bfffo	%d0{#31:#2},%d1
	move.l	%d1,32+46*4(%a4)

| ---- slots 47-48: MULU.L / MULS.L 32-bit result flags
	move.l	#0x10000,%d0
	mulu.l	#0x10000,%d0
	bsr	ccr_to_d7
	move.l	%d7,32+47*4(%a4)
	move.l	#0x10000,%d0
	muls.l	#0x8000,%d0
	bsr	ccr_to_d7
	move.l	%d7,32+48*4(%a4)

| ---- slots 49-50: ROR.L by a register count of 32
	move.l	#0x87654321,%d0
	moveq	#32,%d1
	ror.l	%d1,%d0
	bsr	ccr_to_d7
	move.l	%d0,32+49*4(%a4)
	move.l	%d7,32+50*4(%a4)

| ---- slots 51-52: FRESTORE of a NULL frame resets the FPU
	fmove.l	#0x30,%fpcr
	fmove.l	#1,%fp0
	clr.l	-(%sp)
	frestore (%sp)+
	fmove.l	%fpcr,%d0
	move.l	%d0,32+51*4(%a4)
	fmove.s	%fp0,%d0
	move.l	%d0,32+52*4(%a4)
	fmove.l	#0,%fpcr

	move.l	(%sp)+,0x1c(%a3)
	move.l	(%sp)+,0x18(%a3)

	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo

| ---- phase 2, slots 60-64: signed divide overflow (INT_MIN / -1)
	move.l	#0x50483220,8(%a4)	| 'PH2 '
	move.l	#0x80000000,%d0
	moveq	#-1,%d1
	divs.w	%d1,%d0
	bsr	ccr_to_d7
	move.l	%d0,32+60*4(%a4)
	move.l	%d7,32+61*4(%a4)
	moveq	#0,%d0
	move.l	#0x80000000,%d1
	moveq	#-1,%d2
	divs.l	%d2,%d1:%d0
	bsr	ccr_to_d7
	move.l	%d0,32+62*4(%a4)
	move.l	%d1,32+63*4(%a4)
	move.l	%d7,32+64*4(%a4)
	move.l	#0x444F4E32,8(%a4)	| 'DON2'
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

| a0 = continue address
prep:	move.l	%a0,12(%a4)
	clr.l	16(%a4)
	clr.l	20(%a4)
	clr.l	24(%a4)
	rts

| a0 = trapping instruction, d6 = slot*4; stores PC, format, address, insn, expected PC
save:	lea	32(%a4,%d6.w),%a1
	move.l	16(%a4),(%a1)+
	move.l	20(%a4),(%a1)+
	move.l	24(%a4),(%a1)+
	move.l	%a0,(%a1)+
	move.l	12(%a4),(%a1)+
	rts

ccr_to_d7:
	move.w	%ccr,%d7
	and.l	#0x1f,%d7
	rts

| Waits up to 60 s for the host to write 'GO!!'.
waitgo:	move.l	0x16a,%d5
	add.l	#3600,%d5
1:	cmp.l	#0x474F2121,8(%a4)
	beq	2f
	cmp.l	0x16a,%d5
	bhi	1b
2:	rts

handler:
	move.l	2(%sp),16(%a4)
	move.w	6(%sp),22(%a4)
	move.l	8(%sp),24(%a4)
	move.l	12(%a4),2(%sp)
	rte

	.even
bounds:	.long	0,0
m1:	.long	0
m2:	.long	0
