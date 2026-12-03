# SIR BROCCOLI 1.60.12 — SHRUB V1.60

SHRUB V1.60 by Xfer Records on the M-VAVE SMK-37 Elite.

## Files
| File | What |
|---|---|
| `SIR-BROCCOLI-1.60.12-SMK37-Elite.fwsc` | Firmware. Package `SMK-37 Elite_160b12`, covers 0x04000–0xA6FFF |
| `SIR-BROCCOLI-1.60.12-SMK37-Elite-FADERS.fwsc` | Faders 1–4 on, filtered (`SMK-37 Elite_160f12`) |
| `SIR-BROCCOLI-1.60.12-SMK37-Elite-FADERS-RAW.fwsc` | Faders 1–4 on, unfiltered, shows the pad/fader crosstalk (`SMK-37 Elite_160r12`) |
| `SIR-BROCCOLI-1.60.12-SMK37-Elite-DEMO.fwsc` | Self-playing demo (`SMK-37 Elite_160d12`) |

## Changes
- Base firmware SHRUB V1.60. Flash and RAM layout are unchanged from 1.59.9, so updating keeps the saves.
- X0X view: the playing step has its own pad colour; set and empty steps keep theirs.
- KNOB BANK + `<` / `>` changes presets on every page (as K6); in a drum view KNOB BANK + OCT± changes the drum kit.
- Fixed: the playhead colour could land on the wrong pad for a frame (often pad 1).
- Pad LED frames now give the LEDs a full reset before and after each frame (meant to stop all pads flickering
  while a pattern plays).
- 1.60.10 and 1.60.11 were tested on an SMK-37 Pro.
- 1.60.12: rarely run layer code moved into dead FM-1 code inside SHRUB's image (about 1.15 KB freed below the
  wavetables); KNOB BANK + `<` / `>` selects the drum part in the drum views; KNOB BANK + OCT± changes the drum kit.
- Since 1.59.9: KNOB BANK + `<` / `>` steps presets, X0X steps on the pads, fader test builds.

**Install m-bootloader and make a full backup before flashing.**

---

# SIR BROCCOLI 1.59.9 — SHRUB V1.59 (not yet tested on hardware)

SHRUB V1.59 by Xfer Records on the M-VAVE SMK-37 Elite. Same port layer as 1.33.8, rebound to V1.59.

## Files
| File | What |
|---|---|
| `SIR-BROCCOLI-1.59.9-SMK37-Elite.fwsc` | Firmware. M-Flasher: package `SMK-37 Elite_159b9`, covers 0x04000–0xA6FFF |
| `SIR-BROCCOLI-1.59.9-SMK37-Elite-DEMO.fwsc` | Self-playing demo firmware. Package `SMK-37 Elite_159d9` |

## Changes
- Base firmware SHRUB V1.59 (was V1.33). Every patch site, binding and RAM address was found again in V1.59
  and checked by disassembly; see docs/porting-notes.md.
- RES1 wavetables moved from 0x96000 to 0x95000, so the package now ends at 0xA7000. The format marker moved
  from 0xFC000 to 0xA7000, because SHRUB V1.59 grew its preset journal from 17 to 20 sectors and the 3 new
  sectors go to 0xFC000–0xFEFFF.
- Updating from 1.33.x keeps the saves (the marker is moved on first boot).
- Part of the port's RAM now comes from the bottom of SHRUB's main stack (V1.59 uses the RAM gaps 1.33.8 used).
  A guard turns the resting pads red if the stack ever reaches it.
- Builds from the SMK-37 Pro 016 package as well as the Elite 016 one (identical output).

**Install m-bootloader and make a full backup before flashing.**

---

# SIR BROCCOLI 1.33.8 — first public release

SHRUB V1.33 by Xfer Records on the M-VAVE SMK-37 Elite. **UNLEASH THE ELITE.**

## Files
| File | What |
|---|---|
| `SIR-BROCCOLI-1.33.8-SMK37-Elite.fwsc` | Firmware. M-Flasher: package `SMK-37 Elite_133b8`, 9 sectors, 0x04000–0x91FFF |
| `SIR-BROCCOLI-1.33.8-SMK37-Elite-DEMO.fwsc` | Self-playing demo firmware. Package `SMK-37 Elite_133d8`, 10 sectors |
| `SIR-BROCCOLI-1.33.8-source.zip` | Full source, build scripts, verifier, install-plan checker, docs |
| `SHA256SUMS.txt` | Checksums |

## Highlights
- 37 velocity keys, 16 RGB pads with KEYS / HIGH / BASS / DRUM modes, aftertouch, pad crosstalk filter
- 8 knobs mapped to SHRUB, SHIFT effects layer, one-press ARP
- Saves kept across updates; factory calibration and MAC never written
- Tested on a real SMK-37 Elite (m-bootloader 2.4, M-Flasher 0.12.0)

## Known issues
Faders 1–4 disabled (shared analog multiplexer with the pads), pad LEDs at limited FPS, outer keys and BASS/DRUM pads not
seen by the arp/sequencer, SMK-37 Pro untested. Full list in the README.

**Install m-bootloader and make a full backup before flashing.**
