/* SHRUB V1.60 (FM-1_901) routines and state used by the SMK-37 Elite layer.
 * Addresses are bound in shrub_v160.ld; offsets refer to app.bin (XIP = 0x02000120 + offset).
 * Every binding was read from the V1.60 disassembly and matched against V1.59,
 * which was matched against V1.33 (V1.33 offsets in brackets); see
 * docs/porting-notes.md. RAM addresses are unchanged since V1.59. */
#ifndef SHRUB_H
#define SHRUB_H
#include <stdint.h>

/* app+0x00A0: vector[index] = handler, priority (as fm1_device_irq_attach). */
void shrub_irq_attach(unsigned index, void (*handler)(void), unsigned priority);
/* app+0x13B8 [0x1192]: append one panel event (type, id, value byte) to SHRUB's queue. */
void shrub_event_push(unsigned type, unsigned id, unsigned value);
/* app+0xE2FC [0xB0F0]: SHRUB's MIDI channel-message receiver (status, data1, data2). */
int shrub_midi_receive(unsigned status, unsigned data1, unsigned data2);
/* app+0x12B0 [0x10BE]: pop one panel event (used by elite_pop_hook). */
int shrub_event_pop(void *event);
/* app+0x222A4 [0x1D1C6]: SHRUB's note builder for a key: note (C3 = 48), octave -3..+3,
 * out[5]; applies scale correction and chord mode, returns 0..4 notes. */
unsigned shrub_key_notes(unsigned note, int octave, uint8_t *out);
/* app+0xE66A [0xB364]: local note on/off (engine + MIDI out), velocity via elite_velocity. */
void shrub_note(unsigned note, unsigned on);
/* app+0xE0CC / app+0xDFD6 [0xAF96 / 0xAFD4]: engine-only note on (note, velocity, 0)
 * and note off: the synth voice without MIDI out, arp or latch (as 0xE57A calls
 * them). Since V1.59 they count per note: a note sounds until every on has its off. */
int shrub_engine_note_on(unsigned note, unsigned velocity, unsigned flags);
int shrub_engine_note_off(unsigned note);
/* SHRUB's MIDI out (USB/TRS), called by 0xE66A as [0x1C0F780+124](bytes, 3). */
#define SHRUB_MIDI_OUT (*(void (*volatile *)(const uint8_t *, unsigned))0x01C0F7FCu)
/* Current page (0x1C1A910 + 28), written by app+0x21136 [0x1C64E]; 7 = ARP page. */
#define SHRUB_PAGE (*(volatile uint32_t *)0x01C1A92Cu)
#define SHRUB_PAGE_ARP 7u
/* Drum page (V1.59+): SEQ + HOME opens page 9 (app+0x238CC); the byte at UI +3
 * selects its view: 1 = "X0X STEPS", 2 = "LIVE PADS". UI +100 / +104 are step
 * edit/input modes and UI +8 another state, during which the keys and key LEDs
 * mean something else (main loop app+0xF996, test app+0x2391A). In X0X STEPS
 * the 16 steps are the white keys of F3..G5 (table app+0x573DF) and the drum
 * parts the black keys (app+0x573D4); SHRUB lights a step's key when it is set,
 * inverted at the playing step (app+0x23A62). */
#define SHRUB_PAGE_DRUM 9u
#define SHRUB_DRUM_VIEW  (*(volatile uint8_t *)0x01C1A913u)
#define SHRUB_DRUM_X0X   1u
#define SHRUB_UI_MODE_A  (*(volatile uint32_t *)0x01C1A974u)   /* UI +100 */
#define SHRUB_UI_MODE_B  (*(volatile uint32_t *)0x01C1A978u)   /* UI +104 */
#define SHRUB_UI_STATE8  (*(volatile uint8_t *)0x01C1A918u)    /* UI +8 */
/* UI +140: HOME is held in a drum view. app+0x23968 (HOME press/release on the
 * drum page) sets it and clears it on release; UI +144 records that the kit was
 * changed meanwhile (else the release toggles UI +9). */
#define SHRUB_DRUM_HOME_HELD (*(volatile uint8_t *)0x01C1A99Cu)
/* Encoder events (type 3): id 0 is K5, id 1 is K6. K6 (app+0x21D16) browses the
 * presets; in a drum view (page 9, view != 0) with HOME held (UI +140) or in step
 * input (UI +104) it steps the DRUM KIT instead (UI +11, app+0x21DB0). K5
 * (app+0x21906) first offers the turn to app+0x215CE, which takes it on most pages. */
enum { SHRUB_ENC_K5 = 0, SHRUB_ENC_K6 = 1 };
/* app+0x21D16: K6's handler, called directly for the kit combo (signed clicks). */
void shrub_k6_turn(int clicks);
/* Read-only sequencer getters (bound in shrub_v160.ld). The drum view's playing
 * step is shrub_drum_play_step() - 16 * shrub_drum_step_page() while playing. */
int shrub_seq_playing(void);
int shrub_drum_play_step(void);
int shrub_drum_step_page(void);
/* app+0x0D8C [0x0CBC]: 1 while an LCD DMA transfer is still running; once it is done it
 * finishes it (as app+0x0D46) and returns 0. Never waits. */
int shrub_lcd_busy(void);
/* app+0x0F0C [0x0E3E]: fill x0..x1, y0..y1 (inclusive, clipped to 239) with an RGB565
 * colour; the fifth argument is passed on the stack, as SHRUB's own callers do. */
void shrub_fill_rect(int x0, int y0, int x1, int y1, unsigned rgb565);
/* app+0x0D46 [0x0C76]: finish a pending LCD DMA transfer and deselect the panel. */
void shrub_lcd_finish(void);
/* app+0x0DC4 [0x0CF4]: LCD command byte; app+0x0E02 [0x0D32]: LCD data (RAM buffer, bytes). */
void shrub_lcd_command(unsigned command);
void shrub_lcd_data(const void *data, unsigned bytes);
/* app+0x0F76 [0x0EA8]: delay in milliseconds (busy wait on TIMER4). */
void shrub_delay_ms(unsigned ms);
/* SRAM Flash primitives (copied at boot from app+0x80B80 to 0x01C00000). */
/* Called through pointers, as SHRUB does: SRAM is out of direct call range from XIP. */
#define shrub_flash_erase_raw ((int (*)(uint32_t))0x01C0160Cu)
#define shrub_flash_read_raw  ((int (*)(uint32_t, void *, uint32_t))0x01C01558u)
#define shrub_flash_write_raw ((int (*)(uint32_t, const void *, uint32_t))0x01C01642u)

/* Panel event types used by SHRUB. */
enum { SHRUB_EV_KEY = 1, SHRUB_EV_BUTTON = 2, SHRUB_EV_ENCODER = 3 };
/* SHRUB button ids (FM-1 panel). */
enum { SB_FX, SB_SCL, SB_ENV, SB_LFO, SB_EDIT, SB_GLO, SB_HOME, SB_SAVE,
       SB_ARP, SB_SEQ, SB_PLAY, SB_REC, SB_OCT_DOWN, SB_OCT_UP };

/* Old FM-1 scanner block at 0x01C0A5A0 [0x01C0B080]: SHRUB reads the held masks
 * directly. V1.59 reordered it: event queue indices at +20/+24 [+4/+8], a second
 * 32-entry queue at +28/+32 (app+0x118C), and SHRUB's held-button read
 * (app+0x1956) returns [+64] | [+4]. */
#define SHRUB_PANEL ((volatile uint8_t *)0x01C0A5A0u)
#define SHRUB_MASTER_FILTER (*(volatile uint32_t *)0x01C0A5A8u) /* +8  [+36], MASTER ADC << 4 */
#define SHRUB_HELD_KEYS    (*(volatile uint32_t *)0x01C0A5DCu) /* +60 [+40], bit = key id */
#define SHRUB_HELD_BUTTONS (*(volatile uint32_t *)0x01C0A5E0u) /* +64 [+44], bit = button id */
#endif
