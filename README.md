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

**SIR BROCCOLI** is a community port of SHRUB V1.60 (first released on V1.33) to the **M-VAVE SMK-37 Elite**: 37 velocity keys,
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

> ⚠️ **1.60.12 (SHRUB V1.60) has not been tested on hardware yet.** Every check above passes. 1.59.9, 1.60.10 and 1.60.11
> have been played on an SMK-37 Pro. See [docs/porting-notes.md](docs/porting-notes.md#shrub-v160) for what
> changed, and the stack guard below.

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
| 🥁 **X0X steps on the pads** | In SHRUB's drum page, X0X STEPS view (SEQ + PATCH/HOME), the 16 pads are the 16 steps, numbered as in KEYS mode, in any pad mode. A pad toggles its step. Set steps are amber, empty steps dim blue, and the playing step has its own colour (bright yellow-white when set, dim white when empty). The black keys still select the drum part. |
| 🫳 **Pad aftertouch** | The strongest pad pressure is sent as channel aftertouch, rate-limited so it doesn't flood a DAW. |
| 🛡️ **Pad crosstalk filter** | A ghost trigger from a hard hit on a neighbouring pad is ignored. Hits of similar strength (chords, flams) still both play. |
| 🎛️ **8 knobs mapped to SHRUB** | K1–K4 = KNOB 1–4 · K5 = PRESETS · K6 = SELECT · K7 = ALGORITHM · K8 = MASTER volume. |
| ⚡ **SHIFT layer** | Hold **KNOB BANK**, then K1–K8 = Reverb, Delay, Chorus, Distortion, Phaser, Flanger, Glide, Fat, and `<` / `>` = previous / next preset (one click of K6); in a drum view they select the drum part instead (one click of K5). In a drum view, KNOB BANK + OCT− / OCT+ = previous / next DRUM KIT (as SHRUB's HOME held + K6). |
| 🔁 **One-press ARP** | **ARP** always turns the arpeggiator on or off and opens its page. **KNOB BANK + ARP** gives SHRUB's original press. |
| 🎚️ **Wheels and pedal** | Pitch wheel = pitch bend · Mod wheel = CC1 (MOD WHEEL in SHRUB's matrix) · Pedal = sustain. |
| 💾 **Safe updates** | Saves and wavetables are kept when you install a newer build. Factory calibration is never touched. |
|stops. |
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
| `<` / `>` | pad mode (with KNOB BANK held: previous / next preset; drum part in a drum view) |
| KNOB BANK + OCTAVE − / + | in a drum view: previous / next drum kit (otherwise octave as usual) |
| KNOB BANK | SHIFT (hold) |
| FADER BANK | fader bank (faders are off in this release, see below) |

The rest works exactly as in SHRUB: see the [SHRUB guide](https://shrub.audio/guide/) for pages, shortcuts and sound
design.

---

## 🐛 Known issues (aka "the bug zoo")

We'd rather tell you upfront. Every item here is a good first contribution.

| Issue | Status | Details |
|---|---|---|
| **Faders 1–4 nerfed** | Off by default, two test builds | On the Elite the faders and the pads share one analog multiplexer. Hitting the pads moves the fader readings, which used to send bursts of CUTOFF/RES/envelope changes: audio glitches, a busy screen and a CC flood in the DAW. Test builds: `-FADERS-RAW` (`ELITE_FADERS=1`) sends every reading, so you can see the problem. `-FADERS` (`ELITE_FADERS=2`) filters: nothing is sent while a pad is held or within 80 ms of pad activity, a new position must hold for 20 ms, single steps are ignored. A fader moved while you play pads takes effect once the pads are quiet. Bank A = CUTOFF / RES / ENV1 ATTACK / ENV1 RELEASE (CC 74/71/73/72), bank B = MACRO 1–4 (CC 16–19). |
| **Pad lights have low FPS** | Cosmetic | The pad LEDs share the SPI bus with the screen. They refresh at most every 20 ms and wait while the screen is drawing, so very fast hits may only half-flash. Sound is not affected. A fix could be a minimum "afterglow" time per hit. |
| **Crosstalk filter vs. fast flams** | By design | A weak hit that lands within 30 ms of a hit ~1.7× stronger is treated as crosstalk and dropped. |
| **Outer keys and BASS/DRUM pads skip the arp/sequencer** | Limitation | These notes go straight to SHRUB's note engine, so SHRUB's arpeggiator and sequencer recorder don't see them. Only F3–G5 and the KEYS/HIGH pad modes do. |
| **No key lights** | Hardware | The Elite keyboard has no LEDs, so SHRUB's key-light feedback (scale page, sequencer cursor) isn't shown. Mirroring it on the pads caused false lights, so it was removed. |
| **Mod wheel resolution** | Minor | Single-step changes are ignored (except at the ends) to filter pad-induced noise. |
| **Boot label background** | Cosmetic | The `broccoli` label appears on a plain background after the splash, without the tree. |
| **M-Flasher shows "SMK-37 Elite 933"** | Cosmetic | M-Flasher only knows `MODEL_NNN` firmware names. `firmware/tools/m-flasher-shrb.patch` adds a rule for the full name `SMK-37 ELITE SHRB 1.60.12`. The demo shows as `939`. |
| **SMK-37 Pro** | ⚠️ Little tested | 1.33.8 has been reported working on a Pro. The Pro's own M-VAVE package (`SMK-37 Pro_016`) gives byte-identical builds. Keep a backup and m-bootloader ready. |
| **Red pads at rest (1.59.9+)** | Watch for it | SHRUB V1.59 and later need more RAM than V1.33, so part of the port's RAM is taken from the bottom of SHRUB's main stack. If the stack ever grows into it, the resting pads turn red and stay red until power-off. Please report it, with what you were doing. |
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
4. From [Releases](../../releases), get `SIR-BROCCOLI-1.60.12-SMK37-Elite.fwsc` (or the `-DEMO` file).
5. In M-Flasher choose **FLASH FIRMWARE**, select the file and check the plan before you flash:
   - the package covers `0x04000–0xA6FFF` (firmware + wavetables). Nothing at or above `0xA7000` is written;
   - bootloader, calibration, presets and MAC must stay **untouched**.
6. Flash. The first boot of SIR BROCCOLI prepares SHRUB's storage once. Later updates keep your saves.
   Updating from 1.33.x also keeps your saves: the first boot moves the storage marker and frees the three sectors
   SHRUB V1.59 adds to its preset journal. Updating from 1.59.x keeps the saves without any change (same layout).
   Going back from 1.59.x or later to 1.33.x formats the storage.

**Never use the shrub.audio installer on the Elite**: it is made for the FM-1.

**Going back:** use **RESTORE FULL FLASH** with your backup, or flash the stock M-VAVE Elite firmware.

---

## 🛠️ Build it yourself

You don't need to be a programmer for this: it's a handful of steps in a terminal window. The build script finds
your files, downloads the compiler the first time (after asking), checks everything and tells you which file to
flash.

**You need:**

- **Linux or macOS.** On Windows, use [WSL](https://learn.microsoft.com/windows/wsl/install) (Ubuntu) and follow
  the Linux steps inside it.
- **Python 3**, **curl** and **xz**. Most Linux systems have them; on Ubuntu/Debian:
  `sudo apt install python3 curl xz-utils`. On macOS, run `xcode-select --install` once if `python3` is missing.
- **Two firmware files that this repository can't include:**
  - **SHRUB V1.60** for the FM-1 (a `.fwsc` file), from [shrub.audio](https://shrub.audio/);
  - the **M-VAVE firmware** for your keyboard: **SMK-37 Elite 016** or **SMK-37 Pro 016** (a `.fwsc` file, from
    M-VAVE). Either works, and both give the same result. Only its startup area and file header are used.

**Steps:**

1. Download this repository (green **Code** button > **Download ZIP**, then unzip it), or `git clone` it.
2. Put the two `.fwsc` files in the `firmware` folder. Their file names don't matter: the script recognises them
   by their contents.
3. Open a terminal in the `firmware` folder and run:

   ```sh
   ./build.sh
   ```

4. The first time, it asks to download the compiler (about 60 MB, into `firmware/.toolchain`). Press **Enter**.
5. When it says **Done**, your firmware is in `firmware/out/`, for example `SHRUB-Elite-V160-b12.fwsc`. Flash it as
   described in [Install](#-install).

If something is missing or wrong (a file, the wrong SHRUB version, the compiler), the script stops and says what
to do. It never touches your keyboard: flashing is always done by you, in M-Flasher.

**Other builds:**

| Command | What you get |
|---|---|
| `./build.sh` | the normal firmware (faders off) |
| `./build.sh --faders filtered` | faders 1–4 on, with the pad crosstalk filter |
| `./build.sh --faders raw` | faders 1–4 on, unfiltered (to see the problem described in the bug zoo) |
| `./build.sh --all` | all three, each in its own folder under `out/`, with copies of the files in `out/` |
| `./build.sh --out myfolder` | put the result somewhere else |
| `./build.sh --get-toolchain` | only download the compiler |
| `./build.sh --help` | all options |

### For developers

- **Compiler:** [pi32v2-llvm](https://github.com/jvitkauskas/pi32v2-llvm), tested at commit `60b0340` (prebuilt
  release `pi32v2-23.1.5-5`, which `build.sh` downloads and checks against the release's `SHA256SUMS`). To use
  your own, set `TC` to its `bin` folder (`clang`, `ld.lld`, `llvm-nm`, `llvm-objcopy`, `llvm-objdump`). `build.sh`
  also finds `pi32v2-clang` on the `PATH`.
- **Inputs** (checked by SHA-256 in `firmware/tools/build_port.py`, found by `firmware/tools/find_inputs.py`):
  - SHRUB V1.60 (`FM-1_901`): `d14aa5f4f51c0f76ffda4d756f7cc66653ca500bdbc0d3d3c84dae1da475f930`
  - SMK-37 Elite 016: `b2ee38abfef3ae922e4eecdb8a551e14345300ae6f270265feacd33b6ef99cb6`
  - SMK-37 Pro 016: `2d98ce72530e71d617384963423820536f094501299e2cfec0a8d3c3fb6bcfb0`
- **Older command form**, still supported:
  `TC=/path/to/pi32v2-llvm/bin ELITE_FADERS=2 ./build.sh SHRUB.fwsc MVAVE.fwsc OUTDIR`
  (`ELITE_FADERS` 0/1/2; `ELITE_DEMO=1` or `--demo` for the self-playing demo, which may not fit in the flash).
- **Checks:** `build_port.py` stops if an input or the original bytes under any patch differ. `build.sh` then
  runs `tools/verify_build.py`, which disassembles every patch site and checks each jump target. Its full report
  is in `out/verify.log`, and the build details are in `out/build.json`.
- **Install-plan check against a backup** of your unit, before flashing (uses M-Flasher's own format code):

  ```sh
  cd tools/mfcheck && cargo build --release
  ./target/release/mfcheck ../../firmware/out/SHRUB-Elite-V160-b12.fwsc my-backup.bin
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

- Tune the fader filter (`ELITE_FADERS=2`) on hardware, then make it the default.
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
