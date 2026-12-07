/* One flat image: code, constants, data and zeroed bss, linked at 0. */
SECTIONS {
	. = 0;
	.text : {
		*(.text.entry)
		*(.text .text.*)
		*(.rodata .rodata.*)
		*(.data .data.*)
		*(.bss .bss.*)
		*(COMMON)
		. = ALIGN(4);
		_end = .;
	}
	/DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.gnu*) }
}
