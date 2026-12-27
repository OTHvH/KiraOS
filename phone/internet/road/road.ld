OUTPUT_FORMAT("elf32-littlearm")
OUTPUT_ARCH(arm)
ENTRY(road)
SECTIONS {
	. = 0;
	.text : { *(.text.app) *(.text .text.*) *(.rodata .rodata.*) *(.data .data.*) . = ALIGN(4); }
	__size = .;
	.bss : { *(.bss .bss.*) *(COMMON) . = ALIGN(4); }
	__memory = .;
	/DISCARD/ : { *(*) }
}
