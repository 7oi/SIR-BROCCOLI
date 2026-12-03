/* SHRUB V1.60 bindings (XIP = 0x02000120 + app.bin offset) and Elite layout.
 * V1.59 offsets in brackets where they moved, for docs/porting-notes.md. */
shrub_irq_attach      = 0x020001C0; /* app+0x00A0  [0x00A0] */
shrub_event_push      = 0x020014D8; /* app+0x13B8  [0x1192] */
shrub_midi_receive    = 0x0200E41C; /* app+0xE2FC  [0xE20C] */
shrub_lcd_finish      = 0x02000E66; /* app+0x0D46  [0x0C76] */
shrub_lcd_busy        = 0x02000EAC; /* app+0x0D8C  [0x0CBC] */
shrub_lcd_command     = 0x02000EE4; /* app+0x0DC4  [0x0CF4] */
shrub_lcd_data        = 0x02000F22; /* app+0x0E02  [0x0D32] */
shrub_delay_ms        = 0x02001096; /* app+0x0F76  [0x0EA8] */
memcpy                = 0x02000C58; /* app+0x0B38  [0x0A68] */
memset                = 0x02000CBC; /* app+0x0B9C  [0x0ACC] */
shrub_key_notes       = 0x020223C4; /* app+0x222A4 [0x22198] */
shrub_note            = 0x0200E78A; /* app+0xE66A  [0xE57A] */
shrub_engine_note_on  = 0x0200E1EC; /* app+0xE0CC  [0xDFDC] */
shrub_engine_note_off = 0x0200E0F6; /* app+0xDFD6  [0xDEE6] */
shrub_event_pop       = 0x020013D0; /* app+0x12B0  [0x10BE] */
shrub_fill_rect       = 0x0200102C; /* app+0x0F0C  [0x0E3E] */
shrub_splash_epilogue = 0x02005C26; /* app+0x5B06 */
/* Sequencer state getters (read only), as used by the drum view's key LEDs (app+0x23A62). */
shrub_seq_playing     = 0x02008816; /* app+0x86F6:  [0x1C0EAA0+24], nonzero while playing */
shrub_drum_play_step  = 0x0200AC6E; /* app+0xAB4E:  playing step of the drum pattern */
shrub_drum_step_page  = 0x02023764; /* app+0x23644: page of 16 steps shown on the keys */
/* K6's encoder handler (signed clicks): presets, or DRUM KIT while HOME is held in a drum view. */
shrub_k6_turn         = 0x02021E36; /* app+0x21D16 */

ENTRY(elite_panel_init)
MEMORY {
  /* app+0x8DA1C, right after SHRUB's .data image (app+0x8D8C8-0x8DA1C, copied to
   * 0x1C08000 at boot). The firmware area must end below RES1 (Flash 0x95000):
   * build_port.py checks it exactly. */
  XIP  (rx)  : ORIGIN = 0x0208DB3C, LENGTH = 0x3600
  /* Dead SHRUB code. These FM-1 routines are entered only at their first
   * instruction, which build_port.py turns into a jump to the Elite layer; the
   * rest of each body never runs. Nothing else in V1.60 branches into them or
   * loads their addresses (checked over the whole image; the few 32-bit data
   * values in these ranges are packed tables). The holes start after the patched
   * jump. Rarely used layer functions live here; the linker stops if one grows
   * past its hole. */
  HOLE_TICK (rx) : ORIGIN = 0x02001540, LENGTH = 0x32C   /* app+0x1420-0x174C, panel tick (patched at 0x141C) */
  HOLE_MASK (rx) : ORIGIN = 0x02001870, LENGTH = 0x72    /* app+0x1750-0x17C2, key LED mask (0x174C) */
  HOLE_ADC  (rx) : ORIGIN = 0x020018E8, LENGTH = 0x4E    /* app+0x17C8-0x1816, ADC read (0x17C2) */
  HOLE_INIT (rx) : ORIGIN = 0x0200193A, LENGTH = 0x13C   /* app+0x181A-0x1956, panel init (0x1816) */
  /* After SHRUB's BSS (0x1C0A160-0x1C713C4). The main stack (0x1C71500-0x1C73800,
   * filled with 0x57AC57AC at boot) starts 0x13C bytes higher: the part of RAMA
   * above 0x1C71500 is taken from the bottom of that stack. elite_panel.c
   * watches the fill pattern just above RAMA. */
  RAMA (rw)  : ORIGIN = 0x01C713C8, LENGTH = 0x800
  /* Unused end of the 0x1C7C000 block (SHRUB V1.60 uses it up to 0x1C7C0E4),
   * below the interrupt stack (0x1C7C500-0x1C7E500). */
  RAMB (rw)  : ORIGIN = 0x01C7C100, LENGTH = 0x400
  /* SHRUB's TRS MIDI IN receive buffer (256 bytes): its UART is never started on
   * the Elite (app+0x371C), so neither DMA nor SHRUB reads it. */
  RAMU (rw)  : ORIGIN = 0x01C0B300, LENGTH = 0x100
}
SECTIONS {
  .hole_tick : { __hole_tick = .; *(.text.elite_panel_init) *(.text.calibration_read .text.unlikely.calibration_read) *(.text.elite_lcd_regs) } > HOLE_TICK
  .hole_mask : { __hole_mask = .; *(.text.foreign_journal) } > HOLE_MASK
  .hole_adc  : { __hole_adc = .;  *(.text.elite_flash_erase) } > HOLE_ADC
  .hole_init : { __hole_init = .; *(.text.elite_lcd_pins) *(.text.erase_sector) } > HOLE_INIT
  .text : { __elite_text_start = .; *(.text .text.*) } > XIP
  .rodata : { *(.rodata .rodata.* .srodata .srodata.*) *(.data.smk37_scan) } > XIP
  .data : { __elite_data_start = .; *(.data .data.* .sdata .sdata.*); . = ALIGN(4); __elite_data_end = .; } > RAMA AT> XIP
  __elite_data_load = LOADADDR(.data);
  .bss_b (NOLOAD) : { __elite_bss_b_start = .; *(.bss.window_b) *(.bss.key); . = ALIGN(4); __elite_bss_b_end = .; } > RAMB
  .bss_u (NOLOAD) : { __elite_bss_u_start = .; *(.bss.hw_msg); . = ALIGN(4); __elite_bss_u_end = .; } > RAMU
  .bss (NOLOAD) : { __elite_bss_start = .; *(.bss .bss.* .sbss .sbss.* COMMON); . = ALIGN(4); __elite_bss_end = .; } > RAMA
  /DISCARD/ : { *(.comment) *(.note*) }
}
