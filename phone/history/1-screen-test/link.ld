OUTPUT_FORMAT("elf32-littlearm")
OUTPUT_ARCH(arm)
ENTRY(_start)
SECTIONS {
	. = 0x70008000; __start = .;
	.text : { *(.text._start) *(.text .text.*) *(.rodata .rodata.*) *(.data .data.*) . = ALIGN(4); }
	.bss : { *(.bss .bss.*) *(COMMON) }
	ASSERT(SIZEOF(.bss) == 0, "give variables a place in .data")
	ASSERT(. - __start <= 0x2000, "too big")
	/DISCARD/ : { *(*) }
}
