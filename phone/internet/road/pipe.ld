OUTPUT_FORMAT("elf32-littlearm")
OUTPUT_ARCH(arm)
SECTIONS {
	. = 0;
	.text : { *(.first) *(.text .text.*) *(.rodata .rodata.*) *(.data .data.*) *(.bss .bss.*) *(COMMON) . = ALIGN(4); }
	ASSERT(. <= 1900, "too big for one piece of the phone's memory")
	/DISCARD/ : { *(*) }
}
