/* SHRUB V1.33 (FM-1_901) routines and state used by the SMK-37 Elite layer.
 * Addresses are bound in shrub_v133.ld; offsets refer to app.bin (XIP = 0x02000120 + offset).
 * Every binding was read from the V1.33 disassembly; see PORTING-SPEC.md. */
#ifndef SHRUB_H
#define SHRUB_H
#include <stdint.h>

/* app+0x00A0: vector[index] = handler, priority (as fm1_device_irq_attach). */
void shrub_irq_attach(unsigned index, void (*handler)(void), unsigned priority);
/* app+0x1192: append one panel event (type, id, value byte) to SHRUB's queue. */
void shrub_event_push(unsigned type, unsigned id, unsigned value);
/* app+0xB0F0: SHRUB's MIDI channel-message receiver (status, data1, data2). */
int shrub_midi_receive(unsigned status, unsigned data1, unsigned data2);
/* app+0x10BE: pop one panel event (used by elite_pop_hook). */
int shrub_event_pop(void *event);
/* app+0x1D1C6: SHRUB's note builder for a key: note (C3 = 48), octave -3..+3,
 * out[5]; applies scale correction and chord mode, returns 0..4 notes. */
unsigned shrub_key_notes(unsigned note, int octave, uint8_t *out);
/* app+0xB364: local note on/off (engine + MIDI out), velocity via elite_velocity. */
void shrub_note(unsigned note, unsigned on);
/* app+0xAF96 / app+0xAFD4: engine-only note on (note, velocity, 0) and note off:
 * the synth voice without MIDI out, arp or latch (as 0xB364 calls them). */
void shrub_engine_note_on(unsigned note, unsigned velocity, unsigned flags);
void shrub_engine_note_off(unsigned note);
/* SHRUB's MIDI out (USB/TRS), called by 0xB364 as [0x1C0FEB0+56](bytes, 3). */
#define SHRUB_MIDI_OUT (*(void (*volatile *)(const uint8_t *, unsigned))0x01C0FEE8u)
/* Current page (0x1C1AE60 + 12), written by app+0x1C64E; 7 = ARP page. */
#define SHRUB_PAGE (*(volatile uint32_t *)0x01C1AE6Cu)
#define SHRUB_PAGE_ARP 7u
/* app+0x0CBC: 1 while an LCD DMA transfer is still running; once it is done it
 * finishes it (as app+0x0C76) and returns 0. Never waits. */
int shrub_lcd_busy(void);
/* app+0x0E3E: fill x0..x1, y0..y1 (inclusive, clipped to 239) with an RGB565
 * colour; the fifth argument is passed on the stack, as SHRUB's own callers do. */
void shrub_fill_rect(int x0, int y0, int x1, int y1, unsigned rgb565);
/* app+0x0C76: finish a pending LCD DMA transfer and deselect the panel. */
void shrub_lcd_finish(void);
/* app+0x0CF4: LCD command byte; app+0x0D32: LCD data (RAM buffer, bytes). */
void shrub_lcd_command(unsigned command);
void shrub_lcd_data(const void *data, unsigned bytes);
/* app+0x0EA8: delay in milliseconds (busy wait on TIMER4). */
void shrub_delay_ms(unsigned ms);
/* SRAM Flash primitives (copied at boot from app+0x7E4B4 to 0x01C00000). */
/* Called through pointers, as SHRUB does: SRAM is out of direct call range from XIP. */
#define shrub_flash_erase_raw ((int (*)(uint32_t))0x01C01608u)
#define shrub_flash_read_raw  ((int (*)(uint32_t, void *, uint32_t))0x01C01554u)
#define shrub_flash_write_raw ((int (*)(uint32_t, const void *, uint32_t))0x01C0163Eu)

/* Panel event types used by SHRUB. */
enum { SHRUB_EV_KEY = 1, SHRUB_EV_BUTTON = 2, SHRUB_EV_ENCODER = 3 };
/* SHRUB button ids (FM-1 panel). */
enum { SB_FX, SB_SCL, SB_ENV, SB_LFO, SB_EDIT, SB_GLO, SB_HOME, SB_SAVE,
       SB_ARP, SB_SEQ, SB_PLAY, SB_REC, SB_OCT_DOWN, SB_OCT_UP };

/* Old FM-1 scanner block at 0x01C0B080: SHRUB reads the held masks directly. */
#define SHRUB_PANEL ((volatile uint8_t *)0x01C0B080u)
#define SHRUB_HELD_KEYS    (*(volatile uint32_t *)0x01C0B0A8u) /* +40, bit = key id */
#define SHRUB_HELD_BUTTONS (*(volatile uint32_t *)0x01C0B0ACu) /* +44, bit = button id */
#endif
