| CPU core test app 2: control registers, MMU instructions and RTE frame
| formats. Results live at A5-400 (a4):
|   0 'B68KCPU2'  8 status  12 handler continue address
|  16 stacked PC  20 frame format word  24 frame address field
|  32+4*n result slot n
| Instructions the assembler rejects for -m68040 are written as .short.
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built in two halves so the tag is not in the code
	add.l	#0x00000003,%d0
	move.l	%d0,(%a4)
	move.l	#0x43505530,%d0
	addq.l	#2,%d0
	move.l	%d0,4(%a4)
	move.l	#0x52554E20,8(%a4)	| 'RUN '

	movec	%vbr,%a3
	move.l	0x10(%a3),-(%sp)
	move.l	0x20(%a3),-(%sp)
	move.l	0x2c(%a3),-(%sp)
	move.l	0x38(%a3),-(%sp)
	lea	handler(%pc),%a0
	move.l	%a0,0x10(%a3)		| illegal instruction
	move.l	%a0,0x20(%a3)		| privilege violation
	move.l	%a0,0x2c(%a3)		| line F
	move.l	%a0,0x38(%a3)		| format error
	lea	scratch(%pc),%a1

| ---- slot 0: MOVEC URP,D0 (legal on the 68040 only)
	lea	c0(%pc),%a0
	bsr	prep
	.short	0x4E7A,0x0806
c0:	moveq	#0,%d6
	bsr	savefmt

| ---- slot 1: 68030 PMOVE TC,(A1)
	lea	c1(%pc),%a0
	bsr	prep
	.short	0xF011,0x4200
c1:	moveq	#1*4,%d6
	bsr	savefmt

| ---- slots 2-3: CACR original, read back after setting bit 8 (68030 ED)
	movec	%cacr,%d0
	move.l	%d0,32+2*4(%a4)
	move.l	%d0,%d1
	or.l	#0x100,%d1
	movec	%d1,%cacr
	movec	%cacr,%d1
	move.l	%d1,32+3*4(%a4)
	movec	%d0,%cacr

| ---- slots 4-6: CAAR write fault, read back, read fault (68020/030 only)
	lea	c4(%pc),%a0
	bsr	prep
	move.l	#0x12345678,%d0
	.short	0x4E7B,0x0802
c4:	moveq	#4*4,%d6
	bsr	savefmt
	lea	c6(%pc),%a0
	bsr	prep
	moveq	#0,%d0
	.short	0x4E7A,0x0802
c6:	move.l	%d0,32+5*4(%a4)
	moveq	#6*4,%d6
	bsr	savefmt

| ---- slots 7-9: 68040 PTESTR (A1) fault, MMUSR after (cleared first), A1
	lea	c7(%pc),%a0
	bsr	prep
	moveq	#0,%d0
	.short	0x4E7B,0x0805
	.short	0xF569
c7:	moveq	#7*4,%d6
	bsr	savefmt
	lea	c8(%pc),%a0
	bsr	prep
	moveq	#-1,%d0
	.short	0x4E7A,0x0805
c8:	move.l	%d0,32+8*4(%a4)
	move.l	%a1,32+9*4(%a4)

| ---- slots 10-11: PFLUSHA in user mode (fault, 'NOEX' if none)
	move.l	%usp,%a2
	move.l	%a2,-(%sp)
	lea	c10(%pc),%a0
	bsr	prep
	clr.l	32+11*4(%a4)
	move.l	%sp,%usp
	andi.w	#0xdfff,%sr
	.short	0xF518
	move.l	#0x4E4F4558,32+11*4(%a4)	| 'NOEX'
	ori.w	#0x2000,%sr		| traps in user mode; the handler sets S
c10:	moveq	#10*4,%d6
	bsr	savefmt
	move.l	(%sp)+,%a2
	move.l	%a2,%usp

| ---- slots 12-15: RTE with a format 3, 4, 7 and 9 frame
	lea	c12(%pc),%a0
	bsr	prep
	move.l	%sp,%a2
	subq.w	#4,%sp
	move.w	#0x3000,-(%sp)
	pea	c12(%pc)
	move.w	%sr,-(%sp)
	rte
c12:	move.l	%a2,%sp
	moveq	#12*4,%d6
	bsr	savefmt

	lea	c13(%pc),%a0
	bsr	prep
	move.l	%sp,%a2
	subq.w	#8,%sp
	move.w	#0x4000,-(%sp)
	pea	c13(%pc)
	move.w	%sr,-(%sp)
	rte
c13:	move.l	%a2,%sp
	moveq	#13*4,%d6
	bsr	savefmt

	lea	c14(%pc),%a0
	bsr	prep
	move.l	%sp,%a2
	sub.w	#52,%sp
	move.w	#0x7000,-(%sp)
	pea	c14(%pc)
	move.w	%sr,-(%sp)
	rte
c14:	move.l	%a2,%sp
	moveq	#14*4,%d6
	bsr	savefmt

	lea	c15(%pc),%a0
	bsr	prep
	move.l	%sp,%a2
	sub.w	#12,%sp
	move.w	#0x9000,-(%sp)
	pea	c15(%pc)
	move.w	%sr,-(%sp)
	rte
c15:	move.l	%a2,%sp
	moveq	#15*4,%d6
	bsr	savefmt

| ---- slots 16-17: unknown 68040 MMU opcode 0xF520, format and stacked PC - insn
	lea	c16(%pc),%a0
	bsr	prep
i16:	.short	0xF520
c16:	moveq	#16*4,%d6
	bsr	savefmt
	move.l	16(%a4),%d0
	lea	i16(%pc),%a0
	sub.l	%a0,%d0
	move.l	%d0,32+17*4(%a4)

| ---- slot 18: 68030 PMOVE TC,(A1) in user mode
	move.l	%usp,%a2
	move.l	%a2,-(%sp)
	lea	c18(%pc),%a0
	bsr	prep
	move.l	%sp,%usp
	andi.w	#0xdfff,%sr
	.short	0xF011,0x4200
	ori.w	#0x2000,%sr
c18:	moveq	#18*4,%d6
	bsr	savefmt
	move.l	(%sp)+,%a2
	move.l	%a2,%usp

| ---- slot 19: 68030 PMOVE (A1),TT0 then PMOVE TT0,4(A1), read back
	lea	c19(%pc),%a0
	bsr	prep
	move.l	#0x00ff8107,(%a1)
	clr.l	4(%a1)
	.short	0xF011,0x0800
	.short	0xF029,0x0A00,4
c19:	move.l	4(%a1),32+19*4(%a4)

	move.l	(%sp)+,0x38(%a3)
	move.l	(%sp)+,0x2c(%a3)
	move.l	(%sp)+,0x20(%a3)
	move.l	(%sp)+,0x10(%a3)

	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo
	move.l	#0x444F4E32,8(%a4)	| 'DON2': no second phase
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

| a0 = continue address
prep:	move.l	%a0,12(%a4)
	clr.l	16(%a4)
	clr.l	20(%a4)
	clr.l	24(%a4)
	rts

| d6 = slot*4; stores the frame format word (0 if nothing trapped)
savefmt:
	move.l	20(%a4),32(%a4,%d6.w)
	rts

| Waits up to 60 s for the host to write 'GO!!'.
waitgo:	move.l	0x16a,%d5
	add.l	#3600,%d5
1:	cmp.l	#0x474F2121,8(%a4)
	beq	2f
	cmp.l	0x16a,%d5
	bhi	1b
2:	rts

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

	.even
scratch: .long	0,0,0,0
