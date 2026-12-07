| Startup for the SANE build of Paranoia (see sanert.c and ../build-sane.sh).
| The code is linked at address 0 and loaded by the Segment Loader at any
| address. build-sane.sh appends, at _end, a count and the offsets of every
| absolute (R_68K_32) address in the image; they are fixed up here first.

	.section .text.entry,"ax"
	.globl	_start
_start:
	lea	_start(%pc),%a0
	lea	_end(%pc),%a1
	move.l	(%a1)+,%d0
	move.l	%a0,%d2
	bra.s	2f
1:	move.l	(%a1)+,%d1
	add.l	%d2,(0,%a0,%d1.l)
2:	subq.l	#1,%d0
	bge.s	1b
	jsr	main(%pc)
	.short	0xA9F4			| _ExitToShell

	.text
| jmp_buf: d2-d7, a2-a6, sp, return address (13 longs)
	.globl	setjmp
setjmp:
	move.l	4(%sp),%a0
	movem.l	%d2-%d7/%a2-%a6,(%a0)
	move.l	%sp,44(%a0)
	move.l	(%sp),48(%a0)
	moveq	#0,%d0
	rts

	.globl	longjmp
longjmp:
	move.l	4(%sp),%a0
	move.l	8(%sp),%d0
	bne.s	1f
	moveq	#1,%d0
1:	movem.l	(%a0),%d2-%d7/%a2-%a6
	move.l	44(%a0),%sp
	move.l	48(%a0),(%sp)
	rts

	.section .note.GNU-stack,"",%progbits
