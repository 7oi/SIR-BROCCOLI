/* SHRUB V1.33 bindings (XIP = 0x02000120 + app.bin offset) and Elite layout. */
shrub_irq_attach      = 0x020001C0; /* app+0x00A0 */
shrub_event_push      = 0x020012B2; /* app+0x1192 */
shrub_midi_receive    = 0x0200B210; /* app+0xB0F0 */
shrub_lcd_finish      = 0x02000D96; /* app+0x0C76 */
shrub_lcd_busy        = 0x02000DDC; /* app+0x0CBC */
shrub_lcd_command     = 0x02000E14; /* app+0x0CF4 */
shrub_lcd_data        = 0x02000E52; /* app+0x0D32 */
shrub_delay_ms        = 0x02000FC8; /* app+0x0EA8 */
memcpy                = 0x02000B88; /* app+0x0A68 */
memset                = 0x02000BEC; /* app+0x0ACC */
shrub_key_notes       = 0x0201D2E6; /* app+0x1D1C6 */
shrub_note            = 0x0200B484; /* app+0xB364 */
shrub_engine_note_on  = 0x0200B0B6; /* app+0xAF96 */
shrub_engine_note_off = 0x0200B0F4; /* app+0xAFD4 */
shrub_event_pop       = 0x020011DE; /* app+0x10BE */
shrub_fill_rect       = 0x02000F5E; /* app+0x0E3E */
shrub_splash_epilogue = 0x02004B90; /* app+0x4A70 */

ENTRY(elite_panel_init)
MEMORY {
  XIP  (rx)  : ORIGIN = 0x0208AC20, LENGTH = 0x7000   /* app+0x8AB00 */
  RAMA (rw)  : ORIGIN = 0x01C7B800, LENGTH = 0x800
  RAMB (rw)  : ORIGIN = 0x01C70F70, LENGTH = 0x590
}
SECTIONS {
  .text : { __elite_text_start = .; *(.text .text.*) } > XIP
  .rodata : { *(.rodata .rodata.* .srodata .srodata.*) *(.data.smk37_scan) } > XIP
  .data : { __elite_data_start = .; *(.data .data.* .sdata .sdata.*); . = ALIGN(4); __elite_data_end = .; } > RAMA AT> XIP
  __elite_data_load = LOADADDR(.data);
  .bss_b (NOLOAD) : { __elite_bss_b_start = .; *(.bss.window_b) *(.bss.hw_msg) *(.bss.trim_vm_cfg); . = ALIGN(4); __elite_bss_b_end = .; } > RAMB
  .bss (NOLOAD) : { __elite_bss_start = .; *(.bss .bss.* .sbss .sbss.* COMMON); . = ALIGN(4); __elite_bss_end = .; } > RAMA
  /DISCARD/ : { *(.comment) *(.note*) }
}
