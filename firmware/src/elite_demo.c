/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * SHRUB on the SMK-37 Elite: self-playing demo (built only with -DELITE_DEMO=1).
 *
 * A few seconds after the boot animation the Elite plays a short random song
 * on SHRUB's own engine, to show on video that the port runs on the hardware:
 * random key (major or minor), tempo and chord progression, four sections
 * (chords, chords + bass, arpeggio + bass, full with melody), each on the next
 * preset (pushed as PRESETS knob turns, so the screen shows every sound). Notes
 * go through SHRUB's note path, so they also leave on USB MIDI. The pads light
 * with the steps and the melody. Any key, pad, button or knob stops the demo
 * for good (until the next power-on); the instrument then works as usual.
 * The music is generated on the unit: nothing is copied from existing songs. */
#include "smk37_hw.h"
#include "shrub.h"

#ifndef ELITE_DEMO
#define ELITE_DEMO 0
#endif

extern volatile uint8_t elite_velocity;

#if ELITE_DEMO
#define MS 24000u                       /* TIMER4 ticks per millisecond */
enum { DEMO_BOOT, DEMO_GAP, DEMO_PLAY, DEMO_STOPPED };
enum { SECTIONS = 4, BARS = 4, STEPS = 16 * BARS };

static uint8_t state, section, scale_minor, root, bpm;
static uint8_t prog[BARS];
static uint32_t rng, t_ref, t_next, step_ticks, pads;
static uint16_t step, gstep;
static uint8_t splash_seen;
static struct { uint8_t note; uint16_t off; } act[16];
static unsigned nact;

static const uint8_t scale_major[7] = {0, 2, 4, 5, 7, 9, 11};
static const uint8_t scale_minor7[7] = {0, 2, 3, 5, 7, 8, 10};
/* Chord progressions as scale degrees (0 = I). */
static const uint8_t progressions[6][BARS] = {
    {0, 5, 3, 4}, {0, 3, 4, 4}, {5, 3, 0, 4}, {0, 4, 5, 3}, {0, 3, 0, 4}, {5, 4, 3, 4},
};

static uint32_t rnd(uint32_t n)
{
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    return n ? rng % n : rng;
}

/* Scale degree (any integer, may exceed 6) to a MIDI note around root. */
static unsigned degree_note(int degree, int octave)
{
    int o = octave;
    while (degree < 0) { degree += 7; --o; }
    o += degree / 7;
    const uint8_t *sc = scale_minor ? scale_minor7 : scale_major;
    int n = root + 12 * o + sc[degree % 7];
    return (unsigned)(n < 0 ? 0 : n > 127 ? 127 : n);
}

static void note_on(unsigned note, unsigned velocity, unsigned length)
{
    if (nact >= sizeof act / sizeof act[0]) return;
    for (unsigned i = 0; i < nact; ++i)       /* retrigger: end the old one first */
        if (act[i].note == note) { shrub_note(note, 0); act[i] = act[--nact]; break; }
    elite_velocity = (uint8_t)velocity;
    shrub_note(note, 1);
    elite_velocity = 0;
    act[nact].note = (uint8_t)note; act[nact].off = (uint16_t)(gstep + (length ? length : 1)); ++nact;
    pads |= 1u << (note % 16u);
}

static void notes_due(int all)
{
    for (unsigned i = 0; i < nact;)
        if (all || (int16_t)(gstep - act[i].off) >= 0) { shrub_note(act[i].note, 0); act[i] = act[--nact]; }
        else ++i;
}

static void new_song(void)
{
    static const uint8_t roots[6] = {48, 50, 52, 53, 55, 57};   /* C3 D3 E3 F3 G3 A3 */
    root = roots[rnd(6)];
    scale_minor = (uint8_t)rnd(2);
    bpm = (uint8_t)(100 + rnd(25));
    step_ticks = 60u * 1000u * MS / (4u * bpm);               /* one 16th note */
    const uint8_t *p = progressions[rnd(6)];
    for (unsigned i = 0; i < BARS; ++i) prog[i] = p[i];
    section = 0;
}

static void start_gap(uint32_t now)
{
    /* Next preset: one or two PRESETS knob clicks; SHRUB loads it after a pause. */
    unsigned clicks = 1 + rnd(2);
    shrub_event_push(SHRUB_EV_ENCODER, 0, clicks);
    state = DEMO_GAP; t_ref = now;
}

static void play_step(void)
{
    unsigned bar = step / 16, pos = step % 16;
    int d = prog[bar];
    unsigned v = 82 + rnd(26);
    pads = 1u << (step % 16);
    switch (section) {
    case 0:                                   /* chords */
        if (pos == 0) for (int k = 0; k < 3; ++k) note_on(degree_note(d + 2 * k, 1), v, 15);
        break;
    case 1:                                   /* chords + bass in eighths */
        if (pos == 0) for (int k = 0; k < 3; ++k) note_on(degree_note(d + 2 * k, 1), v - 10, 15);
        if (pos % 2 == 0) note_on(degree_note(d, pos % 4 ? 0 : -1), v, 1);
        break;
    case 2:                                   /* arpeggio + bass */
        note_on(degree_note(d + 2 * (int)(pos % 3), 1 + (int)((pos / 3) % 2)), v - 6, 1);
        if (pos == 0 || pos == 8) note_on(degree_note(d, -1), v, 7);
        break;
    default:                                  /* stabs + bass + melody */
        if (pos == 0 || pos == 6 || pos == 12) for (int k = 0; k < 3; ++k) note_on(degree_note(d + 2 * k, 1), v - 14, 2);
        if (pos % 2 == 0) note_on(degree_note(d, -1), v, 1);
        if (bar == BARS - 1 && pos == 12) { note_on(degree_note(0, 2), v, 12); break; }
        if (pos % 2 == 0 && rnd(10) < 7) {
            static const int8_t pick[7] = {0, 2, 4, 1, 3, 5, 7};   /* chord tones first */
            note_on(degree_note(d + pick[rnd(rnd(3) ? 3 : 7)], 2), v + 8, 1 + rnd(3));
        }
        break;
    }
}

void elite_demo_splash_done(void) { splash_seen = 1; t_ref = fm1_device_ticks(); }

void elite_demo_stop(void)
{
    if (state == DEMO_STOPPED) return;
    notes_due(1);
    pads = 0;
    state = DEMO_STOPPED;
}

uint32_t elite_demo_pads(void) { return state == DEMO_PLAY ? pads : 0; }

void elite_demo_tick(uint32_t now)
{
    switch (state) {
    case DEMO_BOOT:
        if (!t_ref) t_ref = now | 1u;
        /* 2.5 s after the boot animation (8 s after the first tick without one). */
        if ((uint32_t)(now - t_ref) < (splash_seen ? 2500u : 8000u) * MS) return;
        rng = now ^ 0x9E3779B9u ^ (uint32_t)SHRUB_HELD_KEYS;
        if (!rng) rng = 1;
        new_song();
        start_gap(now);
        return;
    case DEMO_GAP:
        if ((uint32_t)(now - t_ref) < 1300u * MS) return;
        state = DEMO_PLAY; step = 0; t_next = now;
        return;
    case DEMO_PLAY:
        if ((int32_t)(now - t_next) < 0) return;
        t_next += step_ticks;
        notes_due(0);
        if (step == STEPS) {                      /* section over */
            notes_due(1);
            pads = 0;
            if (++section == SECTIONS) { new_song(); t_ref = now; state = DEMO_GAP;
                                         shrub_event_push(SHRUB_EV_ENCODER, 0, 1); }
            else start_gap(now);
            return;
        }
        play_step();
        ++step; ++gstep;
        return;
    default:
        return;
    }
}
#else
void elite_demo_tick(uint32_t now) { (void)now; }
void elite_demo_stop(void) {}
void elite_demo_splash_done(void) {}
uint32_t elite_demo_pads(void) { return 0; }
#endif
