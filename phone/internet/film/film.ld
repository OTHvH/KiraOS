SECTIONS { . = 0; .text : { *(.first) *(.text*) *(.rodata*) } /DISCARD/ : { *(.ARM*) *(.comment) *(.note*) } }
