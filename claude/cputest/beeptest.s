| Sound and machine type test app: Gestalt 'mach' and 'sndf', then three SysBeeps
| a second apart (the host checks them in an SDL disk audio capture).
| Results live at A5-400 (a4):
|   0 'B68KBEEP'  8 status  12 Gestalt('mach') error (word)  14 Gestalt('sndf') error (word)
|  16 'mach' response (long)  20 'sndf' response (long)                    then DON1
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built in two halves so the tag is not in the code
	add.l	#0x00000003,%d0
	move.l	%d0,(%a4)
	move.l	#0x42454550,4(%a4)	| 'BEEP'
	move.l	#0x52554E20,8(%a4)	| 'RUN '

	move.l	#0x6D616368,%d0		| 'mach'
	.short	0xA1AD			| _Gestalt
	move.w	%d0,12(%a4)
	move.l	%a0,16(%a4)
	move.l	#0x736E6466,%d0		| 'sndf'
	.short	0xA1AD			| _Gestalt
	move.w	%d0,14(%a4)
	move.l	%a0,20(%a4)

	moveq	#2,%d7
1:	move.w	#30,-(%sp)
	.short	0xA9C8			| _SysBeep
	move.l	0x16a,%d5		| Ticks: wait a second
	add.l	#60,%d5
2:	cmp.l	0x16a,%d5
	bhi.s	2b
	dbf	%d7,1b

	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	bsr	waitgo
	.short	0xA9F4			| _ExitToShell

waitgo:	move.l	0x16a,%d5		| Ticks; give up after 60 s
	add.l	#3600,%d5
1:	cmp.l	#0x474F2121,8(%a4)	| 'GO!!'
	beq	2f
	cmp.l	0x16a,%d5
	bhi	1b
2:	rts
