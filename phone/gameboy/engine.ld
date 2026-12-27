OUTPUT_FORMAT("elf32-littlearm")
OUTPUT_ARCH(arm)
ENTRY(engine)
SECTIONS {
	. = 0; __start = .;
	.text : { *(.text.engine) *(.text .text.*) *(.rodata .rodata.*) *(.data .data.*) . = ALIGN(4); }
	__size = .;
	.bss : { *(.bss .bss.*) *(COMMON) . = ALIGN(4); }
	__memory = .;
	/DISCARD/ : { *(*) }
}
