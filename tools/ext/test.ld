/* 外付けモジュールのテスト: 0x07500000 に置いて先頭から呼ぶ */
ENTRY(ext_entry)
SECTIONS
{
    . = 0x07500000;
    .text : { KEEP(*(.text.entry)) *(.text*) }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    .bss : { *(.bss*) *(COMMON) }
    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.attributes) *(.comment) }
}
