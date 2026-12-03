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

## SHRUB V1.59

The port was moved from SHRUB V1.33 to V1.59 (`FM-1_901`, SHA-256 `314a12b7…77bad`). V1.59's code is laid out
differently (only about 2 % of app.bin is still at the same offset). Each binding was found again by
disassembly (pi32v2-llvm `23.1.5-5`, the tested commit `60b0340`): unique 10-instruction n-grams anchor the two
images to each other, and every site was then checked by aligning the instructions of the old and new
function. Before any change, release 1.33.8 was rebuilt byte for byte (SHA-256 `fe9697f6…`) from a V1.33 image
recovered from that release (the patches record their original bytes). This confirmed the method, the
toolchain and that the Pro 016 package gives the same output as the Elite 016 one.

### Patch sites and bindings (app.bin offsets)

| What | V1.33 | V1.59 | Notes |
|---|---|---|---|
| panel tick / init | 0x11F6 / 0x15EE | 0x141C / 0x1816 | init unchanged apart from struct offsets |
| ADC, key LED mask, key LED, button LED | 0x159A, 0x1524, 0x175E, 0x1776 | 0x17C2, 0x174C, 0x198C, 0x19A4 | |
| LCD registers / pin block | 0x0ECC / 0x0EF8 | 0x0F9A / 0x0FC6 | pin block identical (38 bytes) |
| LCD CS/DC writes | 0x0CB2…0x0D46 | 0x0D82…0x0E16 | same bytes, +0xD0 |
| UART MIDI IN init cut | 0x269A → 0x271E | 0x371C → 0x37A0 | |
| FM-1 recovery check | 0x8D58 | 0xB55C | |
| key note call / engine note-on call / event pop call | 0xCC48 / 0xB400 / 0xCE00 | 0x10560 / 0xE626 / 0x108E0 | |
| boot animation last row / epilogue | 0x4A68 / 0x4A70 | 0x5AFE / 0x5B06 | |
| Flash ID check | 0x2CB8 | 0x3D3A | |
| RES1 XIP constants / flush bound | 0xA500…0xA58E / 0xA52A | 0xD22C…0xD2BA / 0xD256 | |
| `.data` image (→ 0x1C08000), Flash pointers | 0x8A9AC +0x10/14/18 | 0x8D6FC +0x14/18/1C | V1.59 inserted a word at +4 |
| SRAM Flash erase/read/write | 0x1C01608/1554/163E | 0x1C0160C/1558/1642 | same code, +4 |
| event push / pop | 0x1192 / 0x10BE | 0x13B8 / 0x12B0 | pop now also drains a second queue |
| MIDI receive | 0xB0F0 | 0xE20C | rewritten, same arguments |
| note on/off, engine on/off | 0xB364, 0xAF96/0xAFD4 | 0xE57A, 0xDFDC/0xDEE6 | engine now counts per note and returns a status |
| key note builder | 0x1D1C6 | 0x22198 | |
| LCD finish/busy/command/data, delay, fill | 0x0C76…0x0E3E | 0x0D46…0x0F0C | |

Main loop frame: the panel event is at sp+176 (was sp+160), so the velocity byte is at sp+178. The keyboard
octave is now a stack slot, sp+116 (V1.33 kept it in r6); `elite_pop_hook` reads it there.

### RAM

| What | V1.33 | V1.59 |
|---|---|---|
| panel block | 0x1C0B080 | 0x1C0A5A0, reordered: MASTER filter +8 (was +36), held keys +60 (+40), held buttons +64 (+44); new: second 32-entry queue at +28/+32 and held-button bits at +4 (SHRUB reads `[+64] \| [+4]`) |
| MIDI out pointer | 0x1C0FEB0+56 | 0x1C0F780+124 |
| current page | 0x1C1AE6C | 0x1C1A92C (setter app+0x2102A, ARP still 7) |
| BSS | 0x1C0A100–0x1C70F70 | 0x1C0A160–0x1C713C4 |
| RAM code/data copy | 0x1C73800–0x1C7B800 | 0x1C73800–0x1C7BF80 |
| interrupt stack | 0x1C7C500–0x1C7DD00 | 0x1C7C500–0x1C7E500 |
| second-core stack | 0x1C7DE00–0x1C7F600 | 0x1C7E600–0x1C7F600 |

V1.59 uses both gaps that 1.33.8 used (0x1C70F70 and 0x1C7B800), so the layer's RAM moved:

- `hw_msg` (256 bytes) → 0x1C0B300, SHRUB's TRS MIDI IN DMA buffer. It is only written by the UART init (cut
  at 0x371C) and the DMA, and only read by polls gated on a flag that only that init sets (0x1C0B300+268).
- `rgb_buffer` + scanner `key` state (0x3F4 bytes) → 0x1C7C100–0x1C7C500. SHRUB uses the 0x1C7C000 block only up
  to about 0x1C7C0E4 (every reference was traced).
- `.data` + the rest of `.bss` (about 0x710 bytes) → from 0x1C713C8, just after SHRUB's BSS. This runs about 1.5 KB
  into the bottom of the main stack (0x1C71500–0x1C73800, 8.75 KB, size unchanged since V1.33), which leaves
  about 7.3 KB. SHRUB fills that stack with 0x57AC57AC at boot and only checks the second-core stack.
  `elite_panel.c` checks the 8 words above the layer's RAM on every tick: if they change, the resting pads turn
  red and `elite_canary[3]` counts it.

### Flash

V1.59's preset journal has 20 sectors instead of 17: the descriptor at app+0x4DD00 holds base 0x93000,
20 sectors, 17 in the main area and the rest at 0xFC000. app+0x628E computes the address, and the access
check at app+0x3D58 allows SHRUB-logical 0xFC000–0xFF000. On the Elite those three sectors map 1:1 to
physical 0xFC000–0xFEFFF (M-Flasher reserves only 0xC1000 and 0xFF000+ on the SMK-37). The format marker that
was at 0xFC000 moves to 0xA7000. RES1 moves from 0x96000 to 0x95000 (XIP 0x02091000) to free that sector, so the
package ends at 0xA7000 and the firmware area has to end below 0x95000 (normal build 0x949C0, demo 0x94EA0;
`elite_flash.c` and `elite_demo.c` are built with `-Os` for this).

| Physical | Content | SHRUB logical |
|---|---|---|
| 0x04000–0x95000 | app directory + SHRUB app.bin + Elite layer (at app+0x8D850) | — |
| 0x95000–0xA7000 | RES1 wavetables | 0xEA000–0xFC000 |
| 0xA7000–0xA8000 | format marker "SHRUB-ELITE-FMT2" | — |
| 0xA8000–0xC1000 / 0xC2000–0xFB000 / 0xFB000 | storage A / B / BTIF (unchanged) | 0x93000–0xAC000 / 0xAC000–0xE5000 / 0xE9000 |
| 0xFC000–0xFF000 | preset journal sectors 17–19 | 0xFC000–0xFF000 |

Updating from 1.33.x: if 0xA7000 has no FMT2 marker but 0xFC000 has the old FMT1 marker, the journals hold only
"SHS1" or blank sectors, and 0xFD000–0xFEFFF are blank, the first boot writes FMT2 and then erases 0xFC000.
The saves are kept, and a power cut in between repeats the step. Anything else formats storage A, B, BTIF and
0xFC000–0xFEFFF, as before.

### New in V1.59 and checked against the Elite

- A routine that restarts the audio output (app+0x1A62) drives PC0/1/2/6. These are the ALNK pins, the same on the
  Elite.
- MASTER smoothing now has a MIDI override (flag at 0x1C08004, `.data` +4). It is unused by the layer.
- Held buttons and a second event queue can be driven by something other than the panel (app+0x11C0). The
  layer still writes the panel mask at +64.

### Additions after 1.59.9 was first built

- KNOB BANK + `<` / `>` sends one PRESETS encoder click (event type 3, id 0, value -1 / +1).
- X0X steps on the pads: the view is open when page (0x1C1A92C) = 9, view byte 0x1C1A913 = 1 ("X0X STEPS";
  2 = "LIVE PADS"), and UI +100 / +104 (0x1C1A974 / 0x1C1A978) are 0. The key LED mask then comes from
  app+0x23956: step i lights key `step_key[i]` (white keys, table app+0x5727F), XOR the playing step. Steps past
  the pattern length stay dark. Pads send the white keys through `shrub_key` with their own owner bit (4) and
  show `key_leds_forced` for their step.
- The layer now starts right after SHRUB's `.data` image (app+0x8D850) to make room. The demo build ends at
  0x94FE0, 32 bytes below RES1.

### Not yet verified on hardware

Build 1.59.9 passes every static check (patch disassembly, install plan against a backup, factory areas and
boot area untouched, M-Flasher model and name), but it has not run on a unit. Check first: boot, saves (including
an update from 1.33.8 with presets on it), velocity, octave on the outer keys, pads in every mode, DRUM pads (the
engine now counts notes), and that the pads never turn red.

## SHRUB V1.60

V1.60 (`FM-1_901`, SHA-256 `d14aa5f4…5f930`) is a small step from V1.59: most code from about app+0xB000 on
moved by 0x68 to 0x118 bytes, the image grew by 0x1CC bytes, and `res.bin` is unchanged. Every V1.59 site was
mapped with the same n-gram anchoring and compared instruction by instruction. Unchanged: BSS, stacks, the
panel block, the UI and MIDI state, the `.data` image contents (Flash pointers at +0x14/18/1C), the SRAM Flash
primitives (0x1C0160C/1558/1642), the journal descriptor (20 sectors, 3 at 0xFC000), the Flash access check, and
every hardware register used. The Flash layout is therefore the same as 1.59.9 (marker FMT2 at 0xA7000).

| What | V1.59 | V1.60 |
|---|---|---|
| FM-1 recovery check | 0xB55C | 0xB5C4 |
| key note call / engine note-on call / event pop call | 0x10560 / 0xE626 / 0x108E0 | 0x10676 / 0xE716 / 0x109E8 |
| RES1 XIP constants / flush bound | 0xD22C…0xD2BA / 0xD256 | 0xD31C…0xD3AA / 0xD346 |
| `.data` image / SRAM code image | 0x8D6FC / 0x80A20 | 0x8D8C8 / 0x80B80 (layer now at app+0x8DA1C) |
| MIDI receive, note, engine on/off, note builder | 0xE20C, 0xE57A, 0xDFDC/0xDEE6, 0x22198 | 0xE2FC, 0xE66A, 0xE0CC/0xDFD6, 0x222A4 |
| RAM copy end | 0x1C7BF80 | 0x1C7BFEC (still below 0x1C7C000) |

The main loop frame grew by 8 bytes: the panel event is at sp+184 (velocity at sp+186) and the keyboard octave
at sp+120. The drum view's LED mask (app+0x23A62) now also returns a drum-part mask through a pointer. The
X0X view test (app+0x2391A) also requires UI +8 to be 0, which `xox_view()` now checks as well. The X0X step and
part tables are at app+0x573DF / 0x573D4.

New bindings for the X0X pad colours (read-only getters, as used by app+0x23A62): `shrub_seq_playing`
(app+0x86F6), `shrub_drum_play_step` (app+0xAB4E), `shrub_drum_step_page` (app+0x23644). The playing step on the
pads is `play_step - 16 * step_page` while playing.

Size: the normal build ends at 0x94D20, filtered faders at 0x94F20 (224 bytes below RES1). The demo build
only fits with `elite_panel.c` built with `-Os` (ends at 0x94E40). Package identities are now one letter plus the
build number (`SMK-37 Elite_160b10`, `r10`, `f10`, `d10`), because M-Flasher allows at most 19 characters.

### After the first 1.60.10 build (tested on an SMK-37 Pro)

- Encoders: SHRUB always handles K6 (id 1, app+0x21D16): presets, or DRUM KIT (UI +11, popup "DRUM KIT",
  app+0x21DB0) when, in a drum view (page 9, view byte != 0), HOME is held (UI +140, set and cleared by
  app+0x23968) or step input is on (UI +104). K5 (id 0, app+0x21906) first offers the turn to app+0x215CE,
  which takes it on most pages; in a drum view K5 selects the drum part. KNOB BANK + `<` / `>` sends a K6 click,
  or a K5 click in a drum view (page 9, view byte != 0). KNOB BANK + OCT± in a drum view sets
  UI +140, calls K6's handler directly with -1 / +1 and restores UI +140 (a first version only sent K6 events,
  which changed the preset). 1.60.11 changed presets on KNOB BANK + `<` / `>` on an SMK-37 Pro.
- X0X playhead: read in `elite_led_key` (the main loop's LED pass) instead of in `rgb_service`, which ran a
  little later and sometimes saw the next step (wrong pad lit for a frame, often pad 1 at the wrap).
- Pad LED frames: every pad flickered on each frame update while the pattern played. Probable cause (not
  measured): the 36 zero lead bytes give only about 45 us of reset, so a glitch on the line when SPI1 is taken
  over from the display was read as a data bit and shifted the frame. Each frame now sends the zero bytes,
  holds the line low 300 us, sends the frame and holds low 300 us again before giving SPI1 back (about 0.6 ms
  more per frame, at most one frame per 20 ms).
- Size: normal 0x94DE0, raw faders 0x94E40, filtered faders exactly 0x95000 (no bytes left) before the dead
  code reuse below. The demo is no longer built.

### Dead SHRUB code reused for layer code

Four FM-1 routines are only ever entered at their first instruction, and build_port.py replaces that
instruction with a jump into the layer. The rest of each body never runs, so `shrub_v160.ld` places rarely
run layer functions there (regions `HOLE_*`, output sections `.hole_*`). build_port.py copies each hole
section to its own address, checks it against the linker symbol `__hole_*`, and logs it as a patch, so
`verify_build.py` disassembles it with the others.

| Hole (app.bin) | Size | Was | Now holds (normal build) |
|---|---|---|---|
| 0x1420–0x174C | 812 | FM-1 panel scanner tick, after the jump at 0x141C | `elite_panel_init`, `calibration_read`, `elite_lcd_regs` (744) |
| 0x1750–0x17C2 | 114 | key LED mask, after 0x174C | `foreign_journal` (80) |
| 0x17C8–0x1816 | 78 | ADC read, after the 6 bytes at 0x17C2 | `elite_flash_erase` (58) |
| 0x181A–0x1956 | 316 | panel init, after 0x1816 | `elite_lcd_pins`, `erase_sector` (290) |

How this was checked on V1.60, and must be checked again on any new SHRUB version:

- No branch from outside a hole lands inside it, and no instruction loads an address inside it (whole image
  scanned). 0x1956 (SHRUB's held-button read) and 0x198C onwards are still used, so the init hole stops at 0x1956.
- Five 32-bit values in the data area fall inside these ranges (at 0x5A0E8, 0x67068, 0x503A4, 0x69B4A, 0x643EE).
  They are packed byte tables, none points at a function start, and two are odd addresses.
- The hole code is reached only through the patched entries (0x1816 → `elite_panel_init`, the LCD pin call at
  0x0FC6 → `elite_lcd_pins`), the Flash pointer table (`elite_flash_erase`) and calls from the layer. Calls between
  0x02001xxx and 0x0208xxxx are well inside the ±4 MB branch range.
- Section names must match exactly. The scanner's cold functions are `.text.unlikely.<name>`, which the script
  also lists. A function that is not found just stays in the main layer. A hole that overflows stops the link.

Gain: the firmware area now ends at 0x94960 (normal), 0x949A0 (raw faders) and 0x94B60 (filtered faders), about
1.15 KB earlier than before; filtered faders have about 1.2 KB left below RES1. Still unused: about 68, 34, 20 and
26 bytes in the four holes.
