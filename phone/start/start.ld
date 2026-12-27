SECTIONS {
	. = 0x70008000;
	.first : { LONG(0xE51FF004) LONG(_start) }
	. = 0x70008400;
	.module : { module_start = .; *(.module) . = ALIGN(4); module_end = .; }
	.text : { *(.text.first) *(.text*) *(.rodata*) *(.data*) }
	.bss (NOLOAD) : { *(.bss*) *(COMMON) }
	end = .;
	ASSERT(end < 0x7000BF00, "too long")
	/DISCARD/ : { *(.ARM.*) *(.comment) *(.note*) }
}
