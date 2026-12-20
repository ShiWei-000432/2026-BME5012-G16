ENTRY(preview)
tail = 0x08002ab4;
SECTIONS {
 .baud 0x08001d66 : { *(.baud) }
 .skip 0x0800218c : { *(.skip) }
 .hook 0x080025dc : { *(.hook) }
 .stream 0x0800c000 : { *(.entry) *(.text*) *(.rodata*) }
 .unused : { *(.data*) *(.bss*) }
 ASSERT(SIZEOF(.unused)==0,"unexpected RAM")
 ASSERT(SIZEOF(.hook)<=0x44,"literal pool overlap")
}
