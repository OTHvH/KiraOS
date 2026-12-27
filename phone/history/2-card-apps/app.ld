OUTPUT_FORMAT("elf32-littlearm")
OUTPUT_ARCH(arm)
ENTRY(app)
SECTIONS {
	. = 0; __start = .;
	.text : { *(.text.app) *(.text .text.*) *(.rodata .rodata.*) *(.data .data.*) . = ALIGN(4); }
	__size = .;
	.bss : { *(.bss .bss.*) *(COMMON) . = ALIGN(4); }
	__memory = .;
	ASSERT(__memory <= 0x2200, "the app is too big")
	/DISCARD/ : { *(*) }
}
