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
