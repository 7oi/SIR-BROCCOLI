# SHRUB V1.33 → SMK-37 Elite: porting notes

Approach: SHRUB is kept intact (UI, engine, USB, Bluetooth, saves). Only the FM-1 hardware layer is replaced with
the Elite's, and the flash is remapped. Offsets are offsets in `app.bin` (XIP = 0x02000120 + offset).

## Verified in the binary

| Area | FM-1 (SHRUB) | Elite | Action |
|---|---|---|---|
| Audio ALNK 0x12E00, IRQ 11, PC0/1/2/6, clock 0x10014 | 0x17F4 ISR, 0x1910 init | identical (same M-VAVE drivers) | none |
| USB 0x11800 (audio 44100/48000, MIDI) | 0x1A9C–0x2310 | same chip | none |
| UART MIDI IN PH7 0x12100 | 0x2678 init, 0x28F6 poll | no TRS MIDI IN | init disabled |
| Panel scanner (595 bit-bang PA1/3/4, rows PA0, PA5-8, PB7, LEDs PA9/10 PH6/9) | tick 0x11F6, init 0x15EE, event queue 0x1192 / pop 0x10BE | 595 via SPI2 DMA, rows PH6/8/9 PA2/5/6/7/9 | tick + init replaced |
| Key / button LEDs | 0x1524 (masks), 0x175E, 0x1776, 0x1738 | button LEDs + 16 RGB pads on shared SPI1 | replaced |
| ADC ch3 battery / ch4 MASTER | 0x159A, 0x178E, 0x17B0 | no master pot | synthetic values (K8 = master) |
| LCD ST7789 SPI1 CS=PC7 DC=PC8, init 0xEF4 (PA2 output) | 0xC0C–0x10A4 | CS=PC8 DC=PB5, different init, SPI1 shared with RGB | pin patches + init |
| Flash ID whitelist 0x2C84 (B3/85 60 14) | API read 0x2D9C, erase 0x2E04, write 0x2E50; RAM pointers 0x1C08010/14/18 | other chip ID | accept it + address-translation wrapper |
| RES1 via XIP 0x020E6000 | 0xA500/0xA530/0xA56A/0xA58E | moved | constants patched |

### SHRUB panel events (queue 0x1C0B1A0, 64 × 4 bytes: type, id, value)

- **Type 1, key:** id 0..26 = F3..G5 (note 53 + id). Value 2..127 is the Elite velocity, 0 is release.
- **Type 2, button:** 0 FX, 1 SCL, 2 ENV, 3 LFO, 4 EDIT, 5 GLO, 6 HOME, 7 SAVE, 8 ARP, 9 SEQ, 10 PLAY, 11 REC,
  12 OCT−, 13 OCT+.
- **Type 3, encoder:** 0 PRESETS, 1 SELECT, 2 ALGORITHM, 3..6 KNOB 1..4. Value = signed steps.
- **State:** held buttons at [0x1C0B080+44], held keys at [0x1C0B080+40]. Current page at 0x1C1AE6C (7 = ARP page).

## Elite flash map (absolute)

| Physical | Content | SHRUB logical |
|---|---|---|
| 0x00000–0x04000 | boot (m-bootloader), never written | — |
| 0x04000–0x96000 | app directory + SHRUB app.bin + Elite layer | — |
| 0x96000–0xA8000 | RES1 wavetables (in the package) | 0xEA000–0xFC000, XIP 0x02092000 |
| 0xA8000–0xC1000 | storage A | 0x93000–0xAC000 |
| 0xC1000–0xC2000 | USRTRIM factory calibration, **never written** | — |
| 0xC2000–0xFB000 | storage B | 0xAC000–0xE5000 |
| — | read-only window → 0xFF | 0xE5000–0xE9000 |
| 0xFB000–0xFC000 | SHRUB BTIF | 0xE9000–0xEA000 |
| 0xFC000–0xFF000 | format marker "SHRUB-ELITE-FMT1" at 0xFC000 | — |
| 0xFF000–0x100000 | chip key + MAC, **never written** | — |

The package (`flash.bin`) ends at 0xA8000, because M-Flasher does not protect factory sectors that a package covers.
The wrapper (`elite_flash.c`) refuses every access to 0xC1000–0xC2000 and ≥ 0xFF000, and every write below 0xA8000.
On first boot, storage is erased once if the format marker is missing or the journal holds non-SHRUB sectors.
Later updates keep the saves.

## RAM used by the Elite layer

0x1C7B800–0x1C7C000 (2 KB, data + bss) and 0x1C70F70–0x1C71500 (RGB buffer, scanner queue, calibration).
Code is in XIP at app + 0x8AB00 (0x0208AC20, up to 0x7000 bytes).

## Build history (all tested on one SMK-37 Elite)

- **Build 1:** first hardware boot. Display, clean audio, saves and the format marker all worked; factory data untouched.
  Bug: app+0x1D1C6 is the key's note builder (r0 note, r1 OCTAVE, r2 out[5]), not a note-on. Velocity went in as
  the octave, so notes were out of range and chords broke.
- **Build 2:** velocity fixed at app+0xB364 / 0xAF96 (SHRUB uses a fixed 100), including the MIDI out velocity byte.
  The octave (r6) is read at 0xCE00. The extra keys go through 0x1D1C6 + 0xB364. Knobs: K5 PRESETS, K6 SELECT,
  K7 ALGORITHM, K8 MASTER. Every button got a fixed function. The package now ends at 0xA8000, so updates keep the
  saves.
- **Build 3:** pads always lit. Pad modes on `<` / `>`: KEYS, HIGH, BASS (via 0x1D1C6 + 0xB364), DRUM (GM 36–51 on
  channel 10 via [0x1C0FEB0+56], plus engine voice 0xAF96/0xAFD4). One-press ARP: if the current page is not 7,
  a press + release is pushed first. KNOB BANK + ARP = SHRUB's native press.
- **Test 3:** full-brightness pads (up to 0xFF per channel) gave ghost pads, flickering LEDs and slight audio
  crackle. The M-VAVE firmware never goes above 0x30 per channel.
- **Build 4:** pad colours within 0x30 per channel; LED refresh every 20 ms at most. Firmware name for M-Flasher:
  "SMK-37 Elite_933", plus "SMK-37 ELITE SHRB x.y.z" for the rule in `tools/m-flasher-shrb.patch`.
- **Test 4:** audio and light glitches remained while playing and changing pages. Three causes:
  1. The pads mirrored SHRUB's key lights (keyboard notes, blinking cursors), so pads lit up without being touched,
     and every change sent a new LED frame.
  2. The RGB service waited for SHRUB's LCD transfer (0x0C76), blocking the main loop.
  3. Pad pressure, faders and pedal filled the 64-event queue during SHRUB's long passes. The overflow triggered a
     panic that released every note.
- **Build 5:** the pads only show rest/touch colours. LEDs are sent only when the LCD is free (app+0x0CBC, never
  waits), and the RGB DMA wait is capped at 4 ms. Pressure, faders and pedal are kept as a latest value per
  control; the queue only carries keys, pads, buttons and encoders.
- **Test 5:** stable, except faders 1–4. Pad pressure moves the fader readings on the shared analog multiplexer,
  which sent bursts of CUTOFF/RES/envelope CCs and flooded the DAW.
- **Build 6:** faders 1–4 disabled (`ELITE_FADERS 0`; rebuild with `-DELITE_FADERS=1`). The mod wheel ignores
  one-step wobble. Boot label: at the end of the boot animation (app+0x4A68, after the last row), a broccoli-green
  label covers the SHRUB title and reads "broccoli" (5×7 glyphs at 4×, filled with app+0x0E3E).
- **Test 6:** pads still disturbed the knobs and the DAW. Each pad sent its own pressure as channel aftertouch, so
  with two pads held the single channel value jumped hundreds of times per second. After release it also stayed
  stuck at the last value.
- **Build 7:** aftertouch is now the highest pressure among the held pads. It is sent only when it changes (by ≥ 2,
  extremes always), at most every 10 ms, and reset to 0 on release, on a mode change and on panic. DEMO variant
  (`ELITE_DEMO=1`): self-playing generated songs after boot, each section on the next preset; any input stops it.
- **Test 7:** hitting pads fast lit (and played) an untouched pad: crosstalk between pad sensors on the same
  multiplexer.
- **Build 8 (release 1.33.8):** pad crosstalk filter. A press within 30 ms of a hit about 1.7× stronger (or with
  velocity < 4) is ignored until released. If the weak press came first, it is cancelled when the strong one
  arrives. Two hits of similar strength are both kept.

## Ideas for next steps

- Fader filter (median / hysteresis, or freeze the faders while pads are held) → faders back on.
- A minimum afterglow time for pad LEDs.
- Route the outer keys and BASS pads through SHRUB key events, so the arp and sequencer see all 37 keys.
- SMK-37 Pro support (needs the hardware).
- Upstream the firmware name rule to M-Flasher.
