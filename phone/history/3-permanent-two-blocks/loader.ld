OUTPUT_ARCH(arm)
ENTRY(_start)
SECTIONS {
	. = 0xF03EEA00;
	.all : { *(.text.first) *(.text .text.*) *(.rodata .rodata.*) *(.data .data.* .bss .bss.* COMMON) . = ALIGN(4); }
	ASSERT(SIZEOF(.all) <= 0x400, "too long")
	/DISCARD/ : { *(*) }
}
