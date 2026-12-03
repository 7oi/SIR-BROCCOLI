/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * SHRUB V1.60 on the M-VAVE SMK-37 Elite: panel layer.
 * Replaces SHRUB's FM-1 scanner, LEDs, analog inputs and display setup with the
 * Elite board (M-VAVE smk37_open scanner, LED map and display init). Events are
 * delivered in SHRUB's own panel format, so every SHRUB page and shortcut works
 * as on the FM-1. RGB service adapted from smk37_open app/board/panel.c. */
#include "smk37_hw.h"
#include "shrub.h"

/* ---------------------------------------------------------------- helpers */
void elite_gpio_cfg(unsigned pin, unsigned reg, unsigned value)
{
    volatile uint32_t *r = (volatile uint32_t *)(uintptr_t)(0x50000u + (pin >> 4) * 0x40u + reg);
    uint32_t bit = 1u << (pin & 15u), s = smk_irq_save();
    if (value) *r |= bit; else *r &= ~bit;
    smk_irq_restore(s);
}

/* Same contract as the SDK kernel smk37_pad_history_step (disassembled). */
unsigned smk37_pad_history_step(int16_t h[4], int value)
{
    int a = h[1], b = h[2], c = h[3];
    int n = value > 300 ? value : c;
    h[0] = (int16_t)a; h[1] = (int16_t)b; h[2] = (int16_t)c; h[3] = (int16_t)n;
    if (a >= b) return 0;
    if (b >= c) return 1;
    if (c >= n) return 2;
    return 3;
}

/* ------------------------------------------------------------ calibration */
/* USRTRIM (Flash 0xC1000) through XIP once the plaintext window is open. The
 * window (start = relocated RES1) is programmed exactly as SHRUB does at 0xD220. */
#define XIP_PLAIN_START 0x02091000u
#define USRTRIM_XIP     (0x02000000u + 0xC1000u - 0x4000u)
#define TRIM_BYTES      548u

static void xip_plain_window(void)
{
    volatile uint32_t *w = (volatile uint32_t *)0x40300u;
    w[0] &= ~2u; w[3] = XIP_PLAIN_START; w[2] = 0x7ffffffu; w[0] |= 2u;
    __asm__ volatile("csync" ::: "memory");
    for (uint32_t a = USRTRIM_XIP; a < USRTRIM_XIP + TRIM_BYTES + 32u; a += 32u) {
        while (!(*(volatile uint32_t *)0x1eee008u & 0x4000u)) {}
        __asm__ volatile("flushinv [%0]" :: "r"(a) : "memory");
    }
    __asm__ volatile("csync" ::: "memory");
}

/* Scanner records 51..54 (keys 0-19, keys 20-36, pads, pedal), as the
 * Elite factory firmware stores them inside USRTRIM after "trimdat\0". */
int smk37_syscfg_read(uint16_t id, void *dst, uint16_t bytes)
{
    static const struct { uint16_t offset, rows; } blocks[4] = { {168,20}, {368,17}, {8,16}, {538,1} };
    const uint8_t *p = (const uint8_t *)USRTRIM_XIP;
    if (id < 51 || id > 54 || !dst) return -1;
    unsigned block = id - 51u, length = blocks[block].rows * 10u;
    if (bytes != length + 4u) return -1;
    static const uint8_t tag[8] = {'t','r','i','m','d','a','t',0};
    for (unsigned i = 0; i < 8; ++i) if (p[548 + i] != tag[i]) return -1;
    uint8_t *out = dst;
    out[0] = (uint8_t)block; out[1] = 1; out[2] = 0x4d; out[3] = 0x53;
    memcpy(out + 4, p + blocks[block].offset, length);
    return bytes;
}

/* ------------------------------------------------------------ panel state */
/* Elite buttons in scanner order (M-VAVE scan.c btnmap, left to right):
 *  0 KNOB BANK   1 FADER BANK   2 <   3 >   4 OCTAVE-   5 OCTAVE+
 *  6 ARP   7 NOTE REPEAT   8 SCALE   9 CHORD   10 GLOBE   11 BT
 * 12 PATCH 13 PARA         14 FX     15 SEQ    16 SEQ PLAY 17 SEQ REC  */
enum { EB_KNOB_BANK, EB_FADER_BANK, EB_LEFT, EB_RIGHT, EB_OCT_DOWN, EB_OCT_UP,
       EB_ARP, EB_NOTE_REPEAT, EB_SCALE, EB_CHORD, EB_GLOBE, EB_BT,
       EB_PATCH, EB_PARA, EB_FX, EB_SEQ, EB_SEQ_PLAY, EB_SEQ_REC, EB_COUNT };
#define NO_BUTTON 0xffu
#define SHIFT_HELD() ((phys_held & (1u << EB_KNOB_BANK)) != 0)

/* Every Elite button has one fixed SHRUB function. */
static const uint8_t button_map[EB_COUNT] = {
    [EB_KNOB_BANK] = NO_BUTTON,   /* SHIFT: K1-K8 become effect/glide/fat controls */
    [EB_FADER_BANK] = NO_BUTTON,  /* fader bank A (filter, envelope) / B (macros) */
    [EB_LEFT] = NO_BUTTON,        /* previous pad mode */
    [EB_RIGHT] = NO_BUTTON,       /* next pad mode */
    [EB_OCT_DOWN] = SB_OCT_DOWN, [EB_OCT_UP] = SB_OCT_UP,
    [EB_ARP] = SB_ARP, [EB_NOTE_REPEAT] = SB_LFO, [EB_SCALE] = SB_SCL,
    [EB_CHORD] = SB_ENV, [EB_GLOBE] = SB_GLO, [EB_BT] = SB_SAVE,
    [EB_PATCH] = SB_HOME, [EB_PARA] = SB_EDIT, [EB_FX] = SB_FX,
    [EB_SEQ] = SB_SEQ, [EB_SEQ_PLAY] = SB_PLAY, [EB_SEQ_REC] = SB_REC,
};
/* K1-K4 = KNOB 1-4, K5 PRESETS (0), K6 SELECT (1), K7 ALGORITHM (2); K8 = MASTER. */
static const uint8_t encoder_map[7] = {3, 4, 5, 6, 0, 1, 2};
/* SHIFT (KNOB BANK held) + K1..K8: SHRUB factory CCs, absolute 0..127. */
static const uint8_t shift_cc[8] = {91 /*REVERB*/, 94 /*DELAY*/, 93 /*CHORUS*/, 92 /*DISTORTION*/,
                                    95 /*PHASER*/, 102 /*FLANGER*/, 5 /*GLIDE*/, 79 /*FAT*/};
/* Faders 1-4 share the analog multiplexer with the pads: on the units tested,
 * pad pressure moves the fader readings, so sending every reading turned each
 * pad hit into a burst of CUTOFF/RES/envelope changes (audible glitches, busy
 * screen, CC floods in the DAW).
 *   ELITE_FADERS 0  faders off (default release). FADER BANK still switches the
 *                   bank (and its LED) so the mapping is kept.
 *   ELITE_FADERS 1  raw: every reading is sent, as before (shows the problem).
 *   ELITE_FADERS 2  filtered, see fader_service(). */
#ifndef ELITE_FADERS
#define ELITE_FADERS 0
#endif
/* Faders: bank A (LED off) = CUTOFF, RES, ENV1 ATTACK, ENV1 RELEASE, audible on
 * every preset; bank B (LED on) = MACRO 1-4 (CC 16-19), for the preset's own matrix. */
static const uint8_t fader_cc[2][4] __attribute__((unused)) = {{74, 71, 73, 72}, {16, 17, 18, 19}};

/* Pad modes, cycled with < and >:
 *  KEYS  pads = SHRUB keys F3..G#4 (scale, chord, arp, octave as the keyboard)
 *  HIGH  pads = SHRUB keys E4..G5
 *  BASS  pads = F3..G#4 two octaves down through SHRUB's note builder (scale, chord)
 *  DRUM  pads = General MIDI drum notes 36..51 on MIDI channel 10 (USB/MIDI out),
 *        also played by the current SHRUB sound so the pads are heard standalone. */
enum { PAD_KEYS, PAD_HIGH, PAD_BASS, PAD_DRUM, PAD_MODES };
static const uint8_t pad_key_offset[PAD_MODES] = {0, 11, 0, 0};

static uint8_t key_owner[27];        /* bit0 Elite key, bit1 pad */
static uint8_t button_count[14];     /* physical buttons held per SHRUB button */
static uint8_t phys_target[EB_COUNT];
static uint32_t phys_held;
static uint8_t master = 127, fader_bank, pad_mode, pedal_down;
#if ELITE_FADERS == 1
static uint8_t fader_seen;
#elif ELITE_FADERS == 2
/* Filtered faders: readings are kept here and sent by fader_service() from the
 * panel tick. 255 = no reading yet / position not taken over yet. */
static uint8_t fader_raw[4] = {255, 255, 255, 255}, fader_sent[4] = {255, 255, 255, 255};
static uint32_t fader_moved[4], fader_last_send[4], pad_activity;
#endif
static uint8_t pad_notes[16][5], pad_count[16];
/* Pad pressure -> one channel aftertouch: the highest pressure of the pads held,
 * sent only when it changes, at most every 10 ms, and back to 0 on release.
 * Sending every pad's raw pressure made two held pads fight over the single
 * channel value (hundreds of jumps a second): jittery modulation, a flooded
 * USB MIDI out (DAW) and a busy main loop. */
static uint8_t pad_pressure[16], at_sent, at_dirty;
static uint16_t pad_ghost, pad_t[16];   /* crosstalk filter, see pad_crosstalk() */
static uint32_t at_last;
void elite_demo_tick(uint32_t now);
void elite_demo_stop(void);
void elite_demo_splash_done(void);
uint32_t elite_demo_pads(void);
static uint8_t pad_vel[16], wheel_value[2] = {64, 0};
static uint8_t shift_value[8];
static uint32_t last_scan;
/* Keys outside F3..G5 (Elite keys 0-4 and 32-36) go through SHRUB's own note
 * builder (scale, chord mode, octave) and note on/off, like the centre keys. */
static uint8_t extra_notes[10][5], extra_count[10];
volatile int32_t elite_octave;       /* written by elite_pop_hook (main loop sp+116) */
volatile uint8_t elite_velocity;     /* consumed by elite_noteon_vel */

static void shrub_button(unsigned id, unsigned down)
{
    if (id >= 14) return;
    if (down) {
        if (button_count[id]++) return;
        SHRUB_HELD_BUTTONS |= 1u << id;
    } else {
        if (!button_count[id] || --button_count[id]) return;
        SHRUB_HELD_BUTTONS &= ~(1u << id);
    }
    shrub_event_push(SHRUB_EV_BUTTON, id, down ? 1u : 0u);
}

/* SHRUB key ids 0..26 (F3..G5) can be held by a key and a pad at once. */
static void shrub_key(unsigned id, unsigned owner, unsigned velocity)
{
    if (id >= 27) return;
    unsigned before = key_owner[id];
    if (velocity) key_owner[id] |= (uint8_t)owner; else key_owner[id] &= (uint8_t)~owner;
    if (!before && key_owner[id]) {
        SHRUB_HELD_KEYS |= 1u << id;
        /* 2..127 is the played velocity (1 would mean SHRUB's fixed 100). */
        shrub_event_push(SHRUB_EV_KEY, id, velocity < 2 ? 2u : velocity);
    } else if (before && !key_owner[id]) {
        SHRUB_HELD_KEYS &= ~(1u << id);
        shrub_event_push(SHRUB_EV_KEY, id, 0);
    }
}

static void extra_key(unsigned key, unsigned velocity)
{
    unsigned slot = key < 5 ? key : key - 27;           /* 0-4, 32-36 -> 0-9 */
    if (slot >= 10) return;
    if (velocity) {
        if (extra_count[slot]) return;
        int octave = elite_octave;
        if (octave < -3 || octave > 3) octave = 0;
        unsigned n = shrub_key_notes(48 + key, octave, extra_notes[slot]);
        if (n > 4) n = 0;
        extra_count[slot] = (uint8_t)n;
        for (unsigned i = 0; i < n; ++i) {
            elite_velocity = (uint8_t)(velocity < 2 ? 2 : velocity);
            shrub_note(extra_notes[slot][i], 1);
        }
        elite_velocity = 0;
    } else {
        for (unsigned i = 0; i < extra_count[slot]; ++i) shrub_note(extra_notes[slot][i], 0);
        extra_count[slot] = 0;
    }
}

static void midi3(unsigned s, unsigned a, unsigned b) { (void)shrub_midi_receive(s, a & 127u, b & 127u); }

static void drum_out(unsigned status, unsigned note, unsigned velocity)
{
    void (*out)(const uint8_t *, unsigned) = SHRUB_MIDI_OUT;
    uint8_t m[4] = {(uint8_t)status, (uint8_t)(note & 127u), (uint8_t)(velocity & 127u), 0};
    if (out) out(m, 3);
}

static int bass_octave(void)
{
    int octave = elite_octave;
    if (octave < -3 || octave > 3) octave = 0;
    octave -= 2;
    return octave < -3 ? -3 : octave;
}

/* One pad pressed (velocity 1..127) or released (0) in the current mode. */
/* SHRUB's drum page, X0X STEPS view: the pads become the 16 steps, numbered as
 * in KEYS mode. Pad p plays the white key of step p (SHRUB toggles the step, as
 * from the keyboard), whatever the pad mode, and shows SHRUB's light for that
 * key: set steps lit, the playing step inverted. The black keys still select
 * the drum part. A pad keeps the key it pressed until it is released. */
static const uint8_t xox_step_key[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static uint8_t pad_xox_key[16];      /* key id + 1 held by a pad in the X0X view, 0 = none */
#define OWNER_XOX 4u
static int xox_view(void)
{
    return SHRUB_PAGE == SHRUB_PAGE_DRUM && SHRUB_DRUM_VIEW == SHRUB_DRUM_X0X
        && !SHRUB_UI_MODE_A && !SHRUB_UI_MODE_B && !SHRUB_UI_STATE8;
}

static void pad_play(unsigned p, unsigned velocity)
{
    unsigned v = velocity < 2 ? 2 : velocity;
    if (pad_xox_key[p]) {
        if (!velocity) { shrub_key(pad_xox_key[p] - 1u, OWNER_XOX, 0); pad_xox_key[p] = 0; }
        return;
    }
    if (velocity && !pad_count[p] && xox_view()) {
        pad_xox_key[p] = (uint8_t)(xox_step_key[p] + 1u);
        shrub_key(xox_step_key[p], OWNER_XOX, velocity);
        return;
    }
    switch (pad_mode) {
    case PAD_BASS:
        if (velocity) {
            if (pad_count[p]) return;
            unsigned n = shrub_key_notes(53 + p, bass_octave(), pad_notes[p]);
            if (n > 4) n = 0;
            pad_count[p] = (uint8_t)n;
            for (unsigned i = 0; i < n; ++i) { elite_velocity = (uint8_t)v; shrub_note(pad_notes[p][i], 1); }
            elite_velocity = 0;
        } else {
            for (unsigned i = 0; i < pad_count[p]; ++i) shrub_note(pad_notes[p][i], 0);
            pad_count[p] = 0;
        }
        break;
    case PAD_DRUM:
        if (velocity) {
            if (pad_count[p]) return;
            pad_count[p] = 1;
            drum_out(0x99, 36 + p, v);
            shrub_engine_note_on(36 + p, v, 0);
        } else if (pad_count[p]) {
            pad_count[p] = 0;
            drum_out(0x89, 36 + p, 0);
            shrub_engine_note_off(36 + p);
        }
        break;
    default:
        shrub_key(p + pad_key_offset[pad_mode], 2, velocity);
        break;
    }
}

static void pads_release(void)
{
    for (unsigned p = 0; p < 16; ++p) {
        if (pad_vel[p] || pad_count[p]) { pad_vel[p] = 0; pad_play(p, 0); }
        pad_pressure[p] = 0;
    }
    pad_ghost = 0;
    at_dirty = 1;
}

/* Pad crosstalk filter. The 16 pad sensors share one analog multiplexer: a
 * hard, fast hit can lift a neighbour's reading over its threshold, so an
 * untouched pad lit up and played. A press is taken as crosstalk when it comes
 * within 30 ms of a hit at least ~1.7x stronger (or is barely above zero); the
 * weaker pad is ignored until it is released. A weak press that came first is
 * cancelled when the strong hit arrives. Two fingers hitting with similar force
 * are both kept. */
#define XT_UNIT(t)   ((uint16_t)((t) >> 14))       /* ~0.68 ms */
#define XT_WINDOW    44u                           /* ~30 ms */
static int pad_crosstalk(unsigned id, unsigned value)
{
    uint16_t bit = (uint16_t)(1u << id), now = XT_UNIT(fm1_device_ticks());
    if (!value) {
        if (!(pad_ghost & bit)) return 0;
        pad_ghost &= (uint16_t)~bit;
        return 1;
    }
    if (value < 4) { pad_ghost |= bit; return 1; }
    for (unsigned p = 0; p < 16; ++p) {
        if (p == id || (uint16_t)(now - pad_t[p]) > XT_WINDOW) continue;
        if (pad_vel[p] && value * 10u < pad_vel[p] * 6u) { pad_ghost |= bit; return 1; }
        if (pad_vel[p] && pad_vel[p] * 10u < value * 6u) {       /* the earlier one was the ghost */
            pad_vel[p] = 0; pad_pressure[p] = 0; at_dirty = 1;
            pad_play(p, 0);
            pad_ghost |= (uint16_t)(1u << p);
        }
    }
    pad_t[id] = now;
    return 0;
}

static void aftertouch_service(uint32_t now)
{
    if (!at_dirty || (uint32_t)(now - at_last) < 24000u * 10u) return;
    unsigned top = 0;
    for (unsigned p = 0; p < 16; ++p) if (pad_vel[p] && pad_pressure[p] > top) top = pad_pressure[p];
    at_dirty = 0;
    int d = (int)top - (int)at_sent;
    if (d == 0 || ((d == 1 || d == -1) && top != 0 && top != 127)) return;
    at_sent = (uint8_t)top; at_last = now;
    midi3(0xD0, top, 0);
}

static void show_banks(void)
{
    smk37_led(EB_FADER_BANK, fader_bank);
    /* KEYS: <   HIGH: >   BASS: < and >   DRUM: both off (pads light the mode). */
    smk37_led(EB_LEFT, pad_mode == PAD_KEYS || pad_mode == PAD_BASS);
    smk37_led(EB_RIGHT, pad_mode == PAD_HIGH || pad_mode == PAD_BASS);
}

static void pad_mode_step(int step)
{
    pads_release();
    pad_mode = (uint8_t)((pad_mode + PAD_MODES + step) % PAD_MODES);
    show_banks();
}

void smk37_controls_panic(void)
{
    for (unsigned i = 0; i < 10; ++i) if (extra_count[i]) extra_key(i < 5 ? i : i + 27, 0);
    pads_release();
    for (unsigned i = 0; i < 27; ++i) if (key_owner[i]) { key_owner[i] = 1; shrub_key(i, 1, 0); }
    for (unsigned i = 0; i < 14; ++i) if (button_count[i]) { button_count[i] = 1; shrub_button(i, 0); }
    for (unsigned i = 0; i < EB_COUNT; ++i) phys_target[i] = NO_BUTTON;
    for (unsigned p = 0; p < 16; ++p) { pad_vel[p] = 0; pad_pressure[p] = 0; }
    at_dirty = 1;
    phys_held = 0;
    midi3(0xB0, 64, 0); midi3(0xB0, 123, 0);
    pedal_down = 0;
}

void smk37_control_event(unsigned kind, unsigned id, int value)
{
    /* Demo build: any key, pad, button or knob stops the self-playing demo. */
    if (value && (kind == SMK37_KEY || kind == SMK37_PAD || kind == SMK37_BUTTON || kind == SMK37_ENCODER))
        elite_demo_stop();
    switch (kind) {
    case SMK37_KEY:
        if (id >= 37) break;
        if (id >= 5 && id < 32) shrub_key(id - 5, 1, (unsigned)value);
        else extra_key(id, (unsigned)value);
        break;
    case SMK37_PAD:
#if ELITE_FADERS == 2
        pad_activity = fm1_device_ticks();    /* before the crosstalk filter: ghosts count too */
#endif
        if (id >= 16) break;
        if (pad_crosstalk(id, (unsigned)value)) break;
        pad_vel[id] = (uint8_t)value;
        if (!value) { pad_pressure[id] = 0; at_dirty = 1; }
        pad_play(id, (unsigned)value);
        break;
    case SMK37_PRESSURE:
#if ELITE_FADERS == 2
        pad_activity = fm1_device_ticks();
#endif
        if (id < 16 && pad_vel[id] && pad_mode != PAD_DRUM && !pad_xox_key[id]) { pad_pressure[id] = (uint8_t)value; at_dirty = 1; }
        break;
    case SMK37_BUTTON: {
        if (id >= EB_COUNT) break;
        unsigned bit = 1u << id;
        if (value) {
            phys_held |= bit;
            phys_target[id] = NO_BUTTON;
            switch (id) {
            case EB_KNOB_BANK: smk37_led(EB_KNOB_BANK, 1); break;
            case EB_FADER_BANK:
                fader_bank ^= 1;
#if ELITE_FADERS == 1
                fader_seen = 0;
#elif ELITE_FADERS == 2
                for (unsigned i = 0; i < 4; ++i) fader_sent[i] = 255;
#endif
                show_banks(); break;
            /* < / >: pad mode. SHIFT (KNOB BANK held) + < / >: one click of K6
             * (previous / next preset); in a drum view one click of K5 instead,
             * which selects the drum part there. */
            case EB_LEFT:
            case EB_RIGHT:
                if (SHIFT_HELD())
                    shrub_event_push(SHRUB_EV_ENCODER,
                                     SHRUB_PAGE == SHRUB_PAGE_DRUM && SHRUB_DRUM_VIEW ? SHRUB_ENC_K5 : SHRUB_ENC_K6,
                                     id == EB_LEFT ? 0xFFu : 1u);
                else pad_mode_step(id == EB_LEFT ? -1 : 1);
                break;
            /* SHIFT + OCT- / OCT+ in a drum view: previous / next DRUM KIT, as SHRUB
             * does for K6 with HOME held there: HOME's "held" flag is set around a
             * direct call of K6's handler. This runs in SHRUB's main loop (panel
             * tick), as SHRUB's own event handling does. Otherwise OCT- / OCT+. */
            case EB_OCT_DOWN:
            case EB_OCT_UP:
                if (SHIFT_HELD() && SHRUB_PAGE == SHRUB_PAGE_DRUM && SHRUB_DRUM_VIEW) {
                    uint8_t home_held = SHRUB_DRUM_HOME_HELD;
                    SHRUB_DRUM_HOME_HELD = 1;
                    shrub_k6_turn(id == EB_OCT_DOWN ? -1 : 1);
                    SHRUB_DRUM_HOME_HELD = home_held;
                    break;
                }
                phys_target[id] = button_map[id];
                if (phys_target[id] != NO_BUTTON) shrub_button(phys_target[id], 1);
                break;
            case EB_ARP:
                /* SHRUB: the first ARP press opens the arp page, the next one
                 * turns the arp on or off. Here ARP always switches it (the
                 * page opens too); SHIFT + ARP keeps SHRUB's plain press. */
                if (!SHIFT_HELD() && SHRUB_PAGE != SHRUB_PAGE_ARP) {
                    shrub_event_push(SHRUB_EV_BUTTON, SB_ARP, 1);
                    shrub_event_push(SHRUB_EV_BUTTON, SB_ARP, 0);
                }
                phys_target[id] = SB_ARP;
                shrub_button(SB_ARP, 1);
                break;
            default:
                phys_target[id] = button_map[id];
                if (phys_target[id] != NO_BUTTON) shrub_button(phys_target[id], 1);
            }
        } else {
            phys_held &= ~bit;
            if (id == EB_KNOB_BANK) smk37_led(EB_KNOB_BANK, 0);
            if (phys_target[id] != NO_BUTTON) shrub_button(phys_target[id], 0);
            phys_target[id] = NO_BUTTON;
        }
        break;
    }
    case SMK37_ENCODER: {
        int d = (int16_t)value;
        if (id >= 8) break;
        if (SHIFT_HELD()) {
            int next = shift_value[id] + d;
            next = next < 0 ? 0 : next > 127 ? 127 : next;
            if (next != shift_value[id]) { shift_value[id] = (uint8_t)next; midi3(0xB0, shift_cc[id], (unsigned)next); }
        } else if (id < 7) {
            while (d) {
                int step = d > 127 ? 127 : d < -127 ? -127 : d;
                shrub_event_push(SHRUB_EV_ENCODER, encoder_map[id], (unsigned)(uint8_t)(int8_t)step);
                d -= step;
            }
        } else {
            int next = master + d;
            master = (uint8_t)(next < 0 ? 0 : next > 127 ? 127 : next);
        }
        break;
    }
    case SMK37_FADER:
        if (id < 4) {
#if ELITE_FADERS == 1
            /* The first reading after start or a bank change only sets the position. */
            unsigned mask = 1u << id;
            if (fader_seen & mask) midi3(0xB0, fader_cc[fader_bank][id], (unsigned)value);
            fader_seen |= (uint8_t)mask;
#elif ELITE_FADERS == 2
            unsigned v = value < 0 ? 0u : value > 127 ? 127u : (unsigned)value;
            int dv = (int)v - fader_raw[id];
            if (fader_raw[id] == 255 || dv > 1 || dv < -1) fader_moved[id] = fm1_device_ticks();
            fader_raw[id] = (uint8_t)v;
#endif
        } else if (id == 4) {
            unsigned v = (unsigned)value;
            if (v == wheel_value[0]) break;
            wheel_value[0] = (uint8_t)v;
            unsigned bend = v == 64 ? 8192u : (v * 16383u + 63u) / 127u;
            midi3(0xE0, bend & 127u, bend >> 7);
        } else if (id == 5) {
            /* Ignore a one-step wobble (pad pressure shares the ADC); the ends always pass. */
            int dv = (int)value - wheel_value[1];
            if (dv == 0 || ((dv == 1 || dv == -1) && value != 0 && value != 127)) break;
            wheel_value[1] = (uint8_t)value;
            midi3(0xB0, 1, (unsigned)value);
        }
        break;
    case SMK37_PEDAL: {
        unsigned down = pedal_down ? value > 40 : value > 80;
        if (down != pedal_down) { pedal_down = (uint8_t)down; midi3(0xB0, 64, down ? 127 : 0); }
        break;
    }
    default: break;
    }
}

/* ------------------------------------------------------------------- LEDs */
volatile uint32_t elite_canary[4];
static uint32_t key_leds_forced, key_leds_scale;
static uint8_t scale_enabled;
static uint8_t rgb_buffer[420] __attribute__((aligned(4), section(".bss.window_b")));
static uint32_t rgb_colors[16];
static uint32_t rgb_dirty = 0xffff, rgb_last;
static const uint8_t rgb_map[16] = {0,15,14,13,12,11,10,9,1,2,3,4,5,6,7,8};

/* SHRUB button id -> Elite button (its LED has the same index). */
static const uint8_t button_led[14] = {
    [SB_FX] = EB_FX, [SB_SCL] = EB_SCALE, [SB_ENV] = EB_CHORD, [SB_LFO] = EB_NOTE_REPEAT,
    [SB_EDIT] = EB_PARA, [SB_GLO] = EB_GLOBE, [SB_HOME] = EB_PATCH, [SB_SAVE] = EB_BT,
    [SB_ARP] = EB_ARP, [SB_SEQ] = EB_SEQ, [SB_PLAY] = EB_SEQ_PLAY, [SB_REC] = EB_SEQ_REC,
    [SB_OCT_DOWN] = EB_OCT_DOWN, [SB_OCT_UP] = EB_OCT_UP,
};

/* app+0x19A4 [V1.33 0x1776]: button LED. */
void elite_led_button(unsigned id, unsigned on)
{
    if (id < 14) smk37_led(button_led[id], on);
}
/* app+0x198C [0x175E]: one key LED (sounding notes, cursor). */
/* The X0X playing step as SHRUB saw it when it computed these LEDs. It is read
 * here, in the same main-loop pass as SHRUB's mask (app+0xF996), and not later
 * in rgb_service(): the sequencer moves on in between, and a fresh read put the
 * playhead colour on the wrong pad for a frame (often pad 1, at the wrap). Every
 * step change flips at least the old and the new playing step, so this runs on
 * every step. */
static int8_t xox_head = -1;
void elite_led_key(unsigned id, unsigned on)
{
    if (id > 26) return;
    if (on) key_leds_forced |= 1u << id; else key_leds_forced &= ~(1u << id);
    int head = -1;
    if (xox_view() && shrub_seq_playing()) {
        head = shrub_drum_play_step() - 16 * shrub_drum_step_page();
        if (head < 0 || head > 15) head = -1;
    }
    xox_head = (int8_t)head;
}
/* app+0x174C [0x1524]: r0 = LED brightness (0, 24..144), r1 = 0 when nothing is lit,
 * r2 = 27-bit key mask (scale / layout), r3 = group. */
static uint8_t led_level = 96;
void elite_led_keys_mask(unsigned level, unsigned time_b, unsigned mask, unsigned group)
{
    (void)group;
    led_level = (uint8_t)(level > 144 ? 144 : level);
    key_leds_scale = mask & 0x7ffffffu;
    scale_enabled = time_b != 0;
}

static uint32_t scale_rgb(uint32_t rgb, unsigned num, unsigned den)
{
    uint32_t r = ((rgb >> 16) & 255u) * num / den, g = ((rgb >> 8) & 255u) * num / den, b = (rgb & 255u) * num / den;
    return (r << 16) | (g << 8) | b;
}

static void rgb_set(unsigned id, uint32_t rgb)
{
    if (rgb_colors[id] != rgb) { rgb_colors[id] = rgb; rgb_dirty |= 1u << id; }
}

/* Pads: always lit in the mode colour (shades of blue), light broccoli green
 * only while touched. They do not mirror SHRUB's key lights: on the Elite that
 * lit pads that were not touched (keyboard notes, blinking cursors) and sent a
 * new LED frame on every change. Levels stay within the M-VAVE firmware's own
 * range (at most 0x30 a channel), which keeps the USB supply quiet. */
#define PAD_TOUCH 0x183008u
#define PAD_STACK_ALARM 0x300000u
/* X0X view colours. SHRUB marks the playing step by inverting its key LED;
 * here it gets its own colour and the step's real state stays visible. */
#define PAD_STEP_ON       0x281800u   /* step set (amber) */
#define PAD_STEP_OFF      0x000208u   /* step not set (dim blue) */
#define PAD_STEP_HEAD_ON  0x303018u   /* playing step, set (bright yellow-white) */
#define PAD_STEP_HEAD_OFF 0x101010u   /* playing step, not set (dim white) */
static const uint32_t pad_rest[PAD_MODES] = {0x000420u, 0x000C20u, 0x080220u, 0x001218u};

/* Main stack guard. Since SHRUB V1.59 the layer's RAM (RAMA in shrub_v160.ld)
 * reaches about 1.5 KB into the bottom of SHRUB's main stack (0x1C71500-
 * 0x1C73800), which SHRUB fills with 0x57AC57AC at boot. If SHRUB ever runs the
 * stack down to the words just above RAMA, the resting pads turn red for good
 * (and elite_canary[3] counts the hit): please report it. */
extern uint8_t __elite_bss_end[];
#define MAIN_STACK_LOW 0x01C71500u
#define STACK_FILL     0x57AC57ACu
#define GUARD_WORDS    8u
static const volatile uint32_t *stack_guard;
static uint8_t stack_alarm;
static void stack_guard_init(void)
{
    uintptr_t a = ((uintptr_t)__elite_bss_end + 3u) & ~(uintptr_t)3u;
    if (a < MAIN_STACK_LOW) a = MAIN_STACK_LOW;
    stack_guard = (const volatile uint32_t *)a;
    for (unsigned i = 0; i < GUARD_WORDS; ++i)
        if (stack_guard[i] != STACK_FILL) { stack_guard = 0; break; }   /* no fill: nothing to watch */
}
static void stack_guard_check(void)
{
    if (!stack_guard || stack_alarm) return;
    for (unsigned i = 0; i < GUARD_WORDS; ++i)
        if (stack_guard[i] != STACK_FILL) { stack_alarm = 1; ++elite_canary[3]; return; }
}

/* One SPI1 DMA of the pad LED stream; 420 bytes take about 1 ms, give up after
 * 4 ms (24 MHz ticks). The rgb_buffer bytes 0..35 are always zero. */
static unsigned rgb_dma(const uint8_t *data, unsigned bytes)
{
    JL_SPI1->CON |= BIT(14);
    __asm__ volatile("csync" ::: "memory");
    JL_SPI1->ADR = (uint32_t)(uintptr_t)data; JL_SPI1->CNT = bytes;
    for (uint32_t start = fm1_device_ticks(); (uint32_t)(fm1_device_ticks() - start) < 24000u * 4u;)
        if (JL_SPI1->CON & BIT(15)) { JL_SPI1->CON |= BIT(14); return 1; }
    return 0;
}
static void rgb_hold_low(void)
{
    for (uint32_t start = fm1_device_ticks(); (uint32_t)(fm1_device_ticks() - start) < 24u * 300u;) {}
}

static void rgb_service(void)
{
    (void)led_level; (void)key_leds_scale; (void)scale_enabled;
    uint32_t demo = elite_demo_pads(), rest = stack_alarm ? PAD_STACK_ALARM : pad_rest[pad_mode];
    int xox = xox_view(), head = xox_head;
    for (unsigned p = 0; p < 16; ++p) {
        uint32_t c = rest;
        if (xox) {
            unsigned set = (key_leds_forced >> xox_step_key[p]) & 1u;
            if ((int)p == head) c = set ? PAD_STEP_HEAD_OFF : PAD_STEP_HEAD_ON;   /* SHRUB's LED is inverted there */
            else c = set ? PAD_STEP_ON : stack_alarm ? PAD_STACK_ALARM : PAD_STEP_OFF;
        }
        rgb_set(p, (pad_vel[p] || (demo & (1u << p))) ? PAD_TOUCH : c);
    }
    uint32_t now = fm1_device_ticks();
    if (!rgb_dirty || (uint32_t)(now - rgb_last) < 24000u * 20u) return;
    /* SPI1 is shared with the display. Never wait for SHRUB's transfer (a full
     * screen takes long enough to starve the panel and audio): try again on a
     * later tick, as the M-VAVE firmware does with fm1_screen_pending(). */
    if (shrub_lcd_busy()) return;
    static const uint32_t nibble[16] = {
        0xc0c0c0c0,0xf0c0c0c0,0xc0f0c0c0,0xf0f0c0c0,0xc0c0f0c0,0xf0c0f0c0,0xc0f0f0c0,0xf0f0f0c0,
        0xc0c0c0f0,0xf0c0c0f0,0xc0f0c0f0,0xf0f0c0f0,0xc0c0f0f0,0xf0c0f0f0,0xc0f0f0f0,0xf0f0f0f0};
    for (unsigned i = 0; i < 16; ++i) {
        if (!(rgb_dirty & (1u << i))) continue;
        uint32_t rgb = rgb_colors[i], grb = ((rgb & 0xff00u) << 8) | ((rgb >> 8) & 0xff00u) | (rgb & 255u);
        for (unsigned n = 0; n < 6; ++n) {
            uint32_t word = nibble[(grb >> (20 - 4 * n)) & 15u];
            memcpy(rgb_buffer + 36 + 24 * rgb_map[i] + 4 * n, &word, 4);
        }
    }
    shrub_lcd_finish();
    rgb_last = now;
    JL_IOMAP->CON1 |= BIT(4); JL_SPI1->BAUD = 8;
    /* The LEDs only start a frame after the data line has been low for their reset
     * time (up to about 280 us on newer parts), and latch it after the same time.
     * Taking the line over from the display can leave it high for a moment, and
     * the 36 leading zero bytes are only about 45 us: that glitch was then read as
     * a data bit, which shifted the whole frame (every pad flickered, pad 1 caught
     * the spare bit). So: drive the line low with the zero bytes, keep it low for
     * 300 us, send the frame, keep it low for 300 us, then give the line back. */
    unsigned ok = rgb_dma(rgb_buffer, 36);
    rgb_hold_low();
    ok &= rgb_dma(rgb_buffer, sizeof rgb_buffer);
    rgb_hold_low();
    JL_IOMAP->CON1 &= ~BIT(4); JL_SPI1->BAUD = 4;
    if (ok) rgb_dirty = 0;
}

/* --------------------------------------------------------- analog inputs */
/* app+0x17C2 [0x159A]: ADC read. Channel 4 was the FM-1 MASTER potentiometer (now K8),
 * channel 3 the battery divider (the Elite runs on USB: report full). */
unsigned elite_adc(unsigned channel)
{
    if (channel == 4) return (master * 1023u + 63u) / 127u;
    if (channel == 3) return 700u;
    return 0;
}

/* ---------------------------------------------------------------- display */
/* Replaces the FM-1 pin setup inside app+0x0FC2 [0x0EF4] (SPI1 itself is set up by SHRUB). */
void elite_lcd_pins(void)
{
    /* PA2: the M-VAVE SDK drives it high at power-on and the scanner keeps it
     * as a pulled-up input (key row). The FM-1 code drove it low here; on the
     * Elite it must stay high, so it becomes the scanner's pulled-up input now. */
    gpio_set_die(2, 1); gpio_set_pull_down(2, 0); gpio_set_pull_up(2, 1); gpio_direction_input(2);
    gpio_direction_output(40, 1);       /* PC8 LCD CS */
    gpio_set_direction(21, 0);          /* PB5 LCD DC */
    gpio_set_direction(22, 0);          /* PB6 SPI clock */
    gpio_set_direction(23, 1);          /* PB7 shared SPI data route */
    gpio_direction_output(42, 0);       /* PC10 RGB route */
    *(volatile uint32_t *)0x51020u &= ~(1u << 4);
}

/* app+0x0F9A [0x0ECC]: panel registers. Elite ST7789 setup (smk37_open lcd.inc) with
 * SHRUB's pixel format; sleep-out, clear and display-on stay in SHRUB. */
void elite_lcd_regs(void)
{
    static const uint8_t setup[] = {
        0x36,1,0x00, 0x3a,1,0x55,
        0xb2,5,0x0c,0x0c,0x00,0x33,0x33, 0xb7,1,0x35, 0xbb,1,0x32,
        0xc2,1,0x01, 0xc3,1,0x15, 0xc4,1,0x20, 0xc6,1,0x0f, 0xd0,2,0xa4,0xa1,
        0xe0,14,0xd0,0x08,0x0e,0x09,0x09,0x05,0x31,0x33,0x48,0x17,0x14,0x15,0x31,0x34,
        0xe1,14,0xd0,0x08,0x0e,0x09,0x09,0x05,0x31,0x33,0x48,0x17,0x14,0x15,0x31,0x34,
        0x21,0, 0x13,0
    };
    uint8_t payload[16] __attribute__((aligned(4)));
    for (unsigned i = 0; i < sizeof setup;) {
        unsigned command = setup[i++], length = setup[i++];
        shrub_lcd_command(command);
        if (length) {
            for (unsigned n = 0; n < length; ++n) payload[n] = setup[i + n];
            shrub_lcd_data(payload, length);
            shrub_lcd_finish();
            i += length;
        }
    }
}

/* ------------------------------------------------------------- boot label */
/* At the end of SHRUB's boot animation a broccoli-green label covers the
 * SHRUB title and reads "broccoli" (this port's nickname). 5x7 glyphs drawn
 * at 4x; each glyph row is 5 bits, MSB = left column. */
#define BROC_BAND  0x8E09u   /* broccoli green #8BC34A */
#define BROC_TEXT  0x10A3u   /* SHRUB's splash background */
#define BROC_SCALE 4
#define BROC_GAP   5
static const uint8_t broc_glyph[6][7] = {
    {0x10,0x10,0x16,0x19,0x11,0x11,0x1E},   /* b */
    {0x00,0x00,0x16,0x19,0x10,0x10,0x10},   /* r */
    {0x00,0x00,0x0E,0x11,0x11,0x11,0x0E},   /* o */
    {0x00,0x00,0x0E,0x10,0x10,0x11,0x0E},   /* c */
    {0x0C,0x04,0x04,0x04,0x04,0x04,0x0E},   /* l */
    {0x04,0x00,0x0C,0x04,0x04,0x04,0x0E},   /* i */
};
static const uint8_t broc_word[8] = {0, 1, 2, 3, 3, 2, 4, 5};   /* b r o c c o l i */
void elite_broccoli(void)
{
    const int width = 8 * 5 * BROC_SCALE + 7 * BROC_GAP;          /* 195 */
    const int x0 = (240 - width) / 2, y0 = 50 - 7 * BROC_SCALE / 2;
    shrub_fill_rect(8, 12, 231, 88, BROC_BAND);
    for (int c = 0; c < 8; ++c) {
        const uint8_t *g = broc_glyph[broc_word[c]];
        int cx = x0 + c * (5 * BROC_SCALE + BROC_GAP);
        for (int row = 0; row < 7; ++row) {
            int y = y0 + row * BROC_SCALE;
            for (int col = 0; col < 5;) {
                if (!(g[row] & (0x10 >> col))) { ++col; continue; }
                int run = col;
                while (run < 5 && (g[row] & (0x10 >> run))) ++run;
                shrub_fill_rect(cx + col * BROC_SCALE, y, cx + run * BROC_SCALE - 1, y + BROC_SCALE - 1, BROC_TEXT);
                col = run;
            }
        }
    }
    shrub_lcd_finish();
    elite_demo_splash_done();
}

/* ------------------------------------------------------------ entry points */
extern uint8_t __elite_data_load[], __elite_data_start[], __elite_data_end[];
extern uint8_t __elite_bss_start[], __elite_bss_b_start[], __elite_bss_b_end[];
extern uint8_t __elite_bss_u_start[], __elite_bss_u_end[];
/* Firmware name for M-Flasher, which reads it from app.bin:
 *  - "SMK-37 Elite_933" is the MODEL_NNN form every M-Flasher understands
 *    (shown as "SMK-37 Elite 933"; 933 sorts above SHRUB's own FM-1_901);
 *  - "SMK-37 ELITE SHRB 1.60.11" is the full name (SHRUB 1.60, port build 11),
 *    shown by an M-Flasher with the rule in tools/m-flasher-shrb.patch. */
#ifndef ELITE_DEMO
#define ELITE_DEMO 0
#endif
#if ELITE_DEMO   /* self-playing demo build: "SMK-37 Elite 939" in M-Flasher */
static const char elite_ident[] __attribute__((aligned(4))) =
    "SMK-37 Elite_939\0SMK-37 ELITE SHRB 1.60.11";
#else
static const char elite_ident[] __attribute__((aligned(4))) =
    "SMK-37 Elite_933\0SMK-37 ELITE SHRB 1.60.11";
#endif
volatile const char *elite_ident_ref;
volatile int elite_format_result;
int elite_first_boot_format(void);

/* app+0x1816 [0x15EE]: panel init. Also sets SHRUB's MASTER filter as 0x1816 did. */
void elite_panel_init(void)
{
    memset(__elite_bss_start, 0, (size_t)(__elite_bss_end - __elite_bss_start));
    memset(__elite_bss_b_start, 0, (size_t)(__elite_bss_b_end - __elite_bss_b_start));
    memset(__elite_bss_u_start, 0, (size_t)(__elite_bss_u_end - __elite_bss_u_start));
    memcpy(__elite_data_start, __elite_data_load, (size_t)(__elite_data_end - __elite_data_start));
    stack_guard_init();
    for (unsigned i = 0; i < EB_COUNT; ++i) phys_target[i] = NO_BUTTON;
    elite_canary[0] = 0x454C4954u; elite_canary[1] = 0x45313630u;
    elite_ident_ref = elite_ident;
    SHRUB_HELD_KEYS = 0; SHRUB_HELD_BUTTONS = 0;
    xip_plain_window();
    elite_format_result = elite_first_boot_format();
    smk37_scan_init();
    SHRUB_MASTER_FILTER = elite_adc(4) << 4;
    last_scan = fm1_device_ticks();
    show_banks();
}

#if ELITE_FADERS == 2
/* Filtered faders (ELITE_FADERS 2), from the panel tick:
 *  - nothing is sent while a pad is held or within 80 ms of any pad or pad
 *    pressure event (ghost hits included): that is when the shared multiplexer
 *    disturbs the fader readings;
 *  - a new position must hold (within +-1) for 20 ms before it is sent;
 *  - changes of one step are ignored (the ends 0 and 127 always pass);
 *  - at most one CC per fader every 10 ms.
 * The first reading after start or a bank change only takes the position.
 * Cost: a fader moved while pads are played is sent once the pads are quiet. */
#define T_MS 24000u
static void fader_service(uint32_t now)
{
    if ((uint32_t)(now - pad_activity) < 80u * T_MS) return;
    for (unsigned p = 0; p < 16; ++p) if (pad_vel[p]) return;
    for (unsigned i = 0; i < 4; ++i) {
        unsigned v = fader_raw[i];
        if (v == 255) continue;
        if (fader_sent[i] == 255) { fader_sent[i] = (uint8_t)v; continue; }
        int dv = (int)v - fader_sent[i];
        if (!dv || ((dv == 1 || dv == -1) && v != 0 && v != 127)) continue;
        if ((uint32_t)(now - fader_moved[i]) < 20u * T_MS) continue;
        if ((uint32_t)(now - fader_last_send[i]) < 10u * T_MS) continue;
        fader_sent[i] = (uint8_t)v; fader_last_send[i] = now;
        midi3(0xB0, fader_cc[fader_bank][i], v);
    }
}
#else
static void fader_service(uint32_t now) { (void)now; }
#endif

/* app+0x141C [0x11F6]: panel tick from SHRUB's main loop. */
void elite_tick(void)
{
    uint32_t now = fm1_device_ticks();
    if ((uint32_t)(now - last_scan) < 12000u) return;   /* 0.5 ms */
    last_scan = now;
    smk37_scan_read();
    aftertouch_service(now);
    fader_service(now);
    elite_demo_tick(now);
    stack_guard_check();
    rgb_service();
    ++elite_canary[2];
}
