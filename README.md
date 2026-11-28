<div align="center">

# 🥦 SIR BROCCOLI

### UNLEASH THE ELITE.

**A tribute to [Xfer SHRUB](https://shrub.audio/) running on the M-VAVE SMK-37 Elite.**

*One synth. One keyboard. One mission: grow the SHRUB.*

</div>

---
## USE AT OWN RISK!
## What is this?

**SHRUB** is the firmware synthesizer that **Xfer Records** created for the M-VAVE FM-1. It's a great piece of
software, and it's a shame it only runs on that one small box.

**SIR BROCCOLI** is a community port of SHRUB V1.33 to the **M-VAVE SMK-37 Elite**: 37 velocity keys,
16 RGB pads, 8 knobs, a color screen and a stack of buttons. All of SHRUB is kept as it is (engine, presets,
screens, sequencer, arpeggiator, saves, USB). This project only replaces the hardware layer underneath it, so
SHRUB can read the Elite's keys, pads, knobs and screen.

It's not a finished product. **It's a starting point**, built to light a fire:

- 🧑‍🔧 **for users and developers**: here is a working, tested base, with every tool used to build it.
  Fork it, fix it, flash it.
- 🎛️ **for the creator of SHRUB**: SHRUB deserves bigger hardware. The SMK-37 can run it, and this is the proof.
  We'd love to see it grow there officially.

> **Hey — it's just a BASE.** It's a message to the creator of the firmware and to every Xfer fan:
> let's power up SHRUB, together.

The name? At the end of the boot animation, a broccoli-green label takes over the SHRUB title and says
`broccoli`. The tree on the SHRUB splash screen always looked like a broccoli to us. 🥦

---

## ✅ Tested on real hardware

Every release is built from this repository and was tested on a real **SMK-37 Elite**. The test setup:
M-VAVE flash chip `0x856014`, **m-bootloader 2.4**, **M-Flasher 0.12.0** on macOS. Each build is
checked before release:

- the M-Flasher install plan is compared against a full backup of the unit;
- the bootloader, the **factory calibration (USRTRIM, 0xC1000)** and the **chip key / MAC (0xFF000)** are never
  written;
- every binary patch is disassembled and its jump target verified (`firmware/tools/verify_build.py`);
- the release files are **byte-identical** to what `build.sh` produces from this source.

What was checked on the hardware: boot, display, clean audio, saving and loading, all 37 keys with velocity,
chords, octave ±, SEQ / SEQ REC / SEQ PLAY, arpeggiator, the 4 pad modes and pad lights, aftertouch, knobs,
pitch bend, USB MIDI to a DAW, and updating from one build to the next without losing saves.

---

## 🔥 Features

| | |
|---|---|
| 🎹 **37 keys with velocity** | The real velocity of each key reaches SHRUB's engine and its MIDI out. SHRUB itself plays its keys at a fixed 100. |
| 🎶 **Full keyboard range** | F3–G5 are SHRUB's own keys (scale, chords, arp, sequencer). The 10 outer keys play through SHRUB's note builder (scale, chord mode, octave). |
| 🟦 **16 RGB pads, 4 modes** | `<` / `>` cycle through **KEYS** (F3–G♯4), **HIGH** (E4–G5), **BASS** (two octaves down) and **DRUM** (General MIDI 36–51 on channel 10 plus SHRUB's voice). Pads are blue at rest and **broccoli green** when hit. |
| 🫳 **Pad aftertouch** | The strongest pad pressure is sent as channel aftertouch, rate-limited so it doesn't flood a DAW. |
| 🛡️ **Pad crosstalk filter** | A ghost trigger from a hard hit on a neighbouring pad is ignored. Hits of similar strength (chords, flams) still both play. |
| 🎛️ **8 knobs mapped to SHRUB** | K1–K4 = KNOB 1–4 · K5 = PRESETS · K6 = SELECT · K7 = ALGORITHM · K8 = MASTER volume. |
| ⚡ **SHIFT layer** | Hold **KNOB BANK**, then K1–K8 = Reverb, Delay, Chorus, Distortion, Phaser, Flanger, Glide, Fat. |
| 🔁 **One-press ARP** | **ARP** always turns the arpeggiator on or off and opens its page. **KNOB BANK + ARP** gives SHRUB's original press. |
| 🎚️ **Wheels and pedal** | Pitch wheel = pitch bend · Mod wheel = CC1 (MOD WHEEL in SHRUB's matrix) · Pedal = sustain. |
| 💾 **Safe updates** | Saves and wavetables are kept when you install a newer build. Factory calibration is never touched. |
| 🎬 **DEMO build** | A separate firmware that plays a random, generated song on its own at power-on, with a new preset for every section. Good for videos and shop displays. Touch anything and it stops. |
| 🧰 **Open toolchain** | Package reader/writer, patch verifier, M-Flasher install-plan checker and full build scripts are all included. |

### Button map

| SMK-37 Elite | SHRUB |
|---|---|
| ARP | ARP (on/off + page) |
| NOTE REPEAT | LFO |
| SCALE | SCL |
| CHORD | ENV |
| GLOBE | GLO |
| BT | SAVE |
| PATCH | HOME |
| PARA | EDIT |
| FX | FX |
| SEQ / SEQ PLAY / SEQ REC | SEQ / PLAY / REC |
| OCTAVE − / + | OCT − / + |
| `<` / `>` | pad mode |
| KNOB BANK | SHIFT (hold) |
| FADER BANK | fader bank (faders are off in this release, see below) |

The rest works exactly as in SHRUB: see the [SHRUB guide](https://shrub.audio/guide/) for pages, shortcuts and sound
design.

---

## 🐛 Known issues (aka "the bug zoo")

We'd rather tell you upfront. Every item here is a good first contribution.

| Issue | Status | Details |
|---|---|---|
| **Faders 1–4 nerfed** | Disabled on purpose | On the Elite the faders and the pads share one analog multiplexer. Hitting the pads moves the fader readings, which used to send bursts of CUTOFF/RES/envelope changes: audio glitches, a busy screen and a CC flood in the DAW. The code is still there: build with `-DELITE_FADERS=1` to work on a proper filter. Bank A = CUTOFF / RES / ENV1 ATTACK / ENV1 RELEASE (CC 74/71/73/72), bank B = MACRO 1–4 (CC 16–19). |
| **Pad lights have low FPS** | Cosmetic | The pad LEDs share the SPI bus with the screen. They refresh at most every 20 ms and wait while the screen is drawing, so very fast hits may only half-flash. Sound is not affected. A fix could be a minimum "afterglow" time per hit. |
| **Crosstalk filter vs. fast flams** | By design | A weak hit that lands within 30 ms of a hit ~1.7× stronger is treated as crosstalk and dropped. |
| **Outer keys and BASS/DRUM pads skip the arp/sequencer** | Limitation | These notes go straight to SHRUB's note engine, so SHRUB's arpeggiator and sequencer recorder don't see them. Only F3–G5 and the KEYS/HIGH pad modes do. |
| **No key lights** | Hardware | The Elite keyboard has no LEDs, so SHRUB's key-light feedback (scale page, sequencer cursor) isn't shown. Mirroring it on the pads caused false lights, so it was removed. |
| **Mod wheel resolution** | Minor | Single-step changes are ignored (except at the ends) to filter pad-induced noise. |
| **Boot label background** | Cosmetic | The `broccoli` label appears on a plain background after the splash, without the tree. |
| **M-Flasher shows "SMK-37 Elite 933"** | Cosmetic | M-Flasher only knows `MODEL_NNN` firmware names. `firmware/tools/m-flasher-shrb.patch` adds a rule for the full name `SMK-37 ELITE SHRB 1.33.8`. The demo shows as `939`. |
| **SMK-37 Pro** | ⚠️ Untested | No Pro unit was available. Its hardware may differ, so **don't flash a Pro** unless you're ready to debug and recover. |
| **Bluetooth MIDI, SHRUB editor over USB** | Untested | They come from SHRUB unchanged but were not checked on the Elite. |
| **No TRS MIDI IN** | Hardware | The Elite has no MIDI input jack, so SHRUB's UART MIDI input is switched off. |

Found something else? Open an issue with the build name shown in M-Flasher, what you did, and (if you can) a full
flash backup taken right after.

---

## 📥 Install

> **Read all of this first.** Flashing custom firmware is at your own risk.

1. **Install [m-bootloader](https://github.com/jvitkauskas/m-bootloader) on your SMK-37 Elite first** (M-Flasher can install it: FLASH BOOTLOADER). This is strongly
   recommended. With it, holding **SEQ REC while powering on** always enters download mode, so you can reflash
   anything, even after a bad flash.
2. Download **[M-Flasher](https://github.com/jvitkauskas/m-flasher)**.
3. Connect the Elite and run **BACKUP FULL FLASH**, then keep that file somewhere safe.
4. From [Releases](../../releases), get `SIR-BROCCOLI-1.33.8-SMK37-Elite.fwsc` (or the `-DEMO` file).
5. In M-Flasher choose **FLASH FIRMWARE**, select the file and check the plan before you flash:
   - normal build: **9 sectors**, 4 runs, `0x04000–0x91FFF` (the demo writes 10, up to `0x92FFF`);
   - bootloader, calibration, presets and MAC must stay **untouched**.
6. Flash. The first boot of SIR BROCCOLI prepares SHRUB's storage once. Later updates keep your saves.

**Never use the shrub.audio installer on the Elite**: it is made for the FM-1.

**Going back:** use **RESTORE FULL FLASH** with your backup, or flash the stock M-VAVE Elite firmware.

---

## 🛠️ Build from source

You need:

- **pi32v2-llvm**: [jvitkauskas/pi32v2-llvm](https://github.com/jvitkauskas/pi32v2-llvm) (tested at commit
  `60b0340`). `TC` must point to its `bin` folder (`clang`, `ld.lld`, `llvm-nm`, `llvm-objdump`).
- **Python 3**.
- The two original firmware packages, which are not in this repository:
  - SHRUB V1.33 for the FM-1 (`.fwsc`, from shrub.audio), SHA-256
    `3f9148e69d52b7bcc07f01de36156b82a012285de3f361aec5a1fd0b598b9838`
  - SMK-37 Elite 016 (`.fwsc`, from M-VAVE), SHA-256
    `b2ee38abfef3ae922e4eecdb8a551e14345300ae6f270265feacd33b6ef99cb6`

```sh
cd firmware
TC=/path/to/pi32v2-llvm/bin ./build.sh SHRUB-V1.33.fwsc SMK-37_Elite_016.fwsc out
TC=/path/to/pi32v2-llvm/bin ELITE_DEMO=1 ./build.sh SHRUB-V1.33.fwsc SMK-37_Elite_016.fwsc out-demo
python3 tools/verify_build.py out "$TC"        # every patch site disassembled and checked
```

`build_port.py` checks the SHA-256 of both inputs and the original bytes under every patch. If anything differs,
it stops.

To check an install plan against a backup **before** flashing (uses M-Flasher's own format code):

```sh
cd tools/mfcheck && cargo build --release
./target/release/mfcheck ../../firmware/out/SHRUB-Elite-V133-b8.fwsc my-backup.bin
```

### How it works (short version)

- **`firmware/src/elite_panel.c`**: keys, pads, buttons, knobs, wheels, pedal, pad RGB, display pins, boot label.
  It turns everything into SHRUB's own panel events.
- **`firmware/src/elite_scan.c`**: M-VAVE's open-source SMK-37 scanner (smk37_open, GPL-3.0), with minimal changes.
- **`firmware/src/elite_flash.c`**: maps SHRUB's FM-1 flash layout onto the Elite's and fences off factory data.
- **`firmware/src/stubs.S`**: small trampolines (velocity, octave, boot label).
- **`firmware/src/elite_demo.c`**: the self-playing demo.
- **`firmware/tools/build_port.py`**: applies the 30 binary patches to SHRUB and builds the `.fwsc`.
- **`docs/porting-notes.md`**: the full engineering log: flash map, RAM, every build and every bug found on the
  hardware.

### Where to start

- A smart fader filter (median / hysteresis, or ignore the faders while pads are held) → bring the faders back.
- Pad LED afterglow → nicer fast playing.
- Route the outer keys and BASS pads through SHRUB's key events → arp and sequencer on all 37 keys.
- SMK-37 Pro support (needs someone with the hardware).

---

## Credits and licenses

- **SHRUB** by **Xfer Records** ([shrub.audio](https://shrub.audio/)). SHRUB is closed-source software and is
  **not** covered by this repository's license. This repository contains no SHRUB code; the release images contain it.
- **SMK-37 scanner** from M-VAVE's [smk37_open](https://github.com/m-vave/smk37_open), GPL-3.0-only with linking
  permission. See `licenses/smk37_open-LICENSE.md` and `licenses/smk37_open-THIRD_PARTY.md`.
- **Package formats and install-plan logic** from [M-Flasher](https://github.com/jvitkauskas/m-flasher), MIT. See
  `licenses/m-flasher-MIT.txt`.
- **Toolchain**: [pi32v2-llvm](https://github.com/jvitkauskas/pi32v2-llvm).
- Port layer, tools and docs in this repository: **GPL-3.0-only** with the same linking permission as smk37_open
  (see `LICENSE` and each file's SPDX header).

SIR BROCCOLI is a free, non-commercial fan project, made for fun and as a thank-you to the creator of SHRUB.
It is not an official Xfer Records or M-VAVE product. SHRUB, FM-1 and SMK-37 belong to their respective owners.
No warranty: flash at your own risk and always keep a backup.

<div align="center">

**UNLEASH THE ELITE. 🥦**

</div>
