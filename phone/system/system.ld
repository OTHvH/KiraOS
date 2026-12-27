OUTPUT_FORMAT("elf32-littlearm")
OUTPUT_ARCH(arm)
ENTRY(install)
SECTIONS {
	. = 0xF03D8000; __start = .;
	.text : { *(.text.install) *(.text .text.*) *(.rodata .rodata.*) *(.data .data.*) . = ALIGN(4); }
	__size = . - __start;
	.bss : { *(.bss .bss.*) *(COMMON) . = ALIGN(4); }
	__end = .;
	ASSERT(__end <= 0xF03EEA00, "too big for the free memory")
	/DISCARD/ : { *(*) }
}
