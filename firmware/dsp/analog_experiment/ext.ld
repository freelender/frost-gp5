ENTRY(frost_ana_render)
SECTIONS {
 .frost_ana_extra 0x51a5c : { KEEP(*(.frost_ana_extra)) *(.text*) *(.rodata*) }
 /DISCARD/ : { *(.ARM.exidx*) *(.comment) *(.ARM.attributes) }
}
ASSERT(SIZEOF(.frost_ana_extra)<0x16fcc,"extension exceeds existing XFLASH section");
frost_chain = 0x10018274;
frost_tuner = 0x20005044;
line_output = 0x20001938;
frost_global_mode = 0x20001930;
frost_nam_free = 0x10018e84;
fw_output_block = 0x507d;
frost_nam_spi_quiet = 0x6d15;
frost_irl_flash_control = 0x6dc9;

original_fw_command = 0x7d0d;
original_send_frame = 0x20000e01;
