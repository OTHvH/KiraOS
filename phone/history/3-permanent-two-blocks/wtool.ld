SECTIONS { . = 0x70008000; .all : { *(.text.first) *(.text*) *(.rodata*) *(.data*) *(.bss*) . = ALIGN(4); } ASSERT(. < 0x70009800, "too long") /DISCARD/ : { *(.ARM.*) *(.comment) } }
