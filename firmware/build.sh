#!/bin/sh
# SIR BROCCOLI: build SHRUB V1.60 for the M-VAVE SMK-37 Elite / Pro.
#
#   ./build.sh                       find the inputs and the compiler, build the normal firmware into out/
#   ./build.sh --all                 build all three variants (normal, filtered faders, raw faders)
#   ./build.sh --help                all options
#
# Older form, still supported:  TC=/path/to/pi32v2-llvm/bin ./build.sh SHRUB.fwsc MVAVE.fwsc OUTDIR
# (variants then with ELITE_FADERS=1|2 and ELITE_DEMO=1 in the environment).
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
TC_RELEASE=pi32v2-23.1.5-5                 # pi32v2-llvm release (commit 60b0340), as tested
TC_VERSION=23.1.5-5
TC_URL=https://github.com/jvitkauskas/pi32v2-llvm/releases/download/$TC_RELEASE
TC_HOME=$HERE/.toolchain

say()  { printf '%s\n' "$*"; }
fail() { printf '\nBUILD FAILED: %s\n' "$*" >&2; exit 1; }

usage() {
    cat <<EOF
SIR BROCCOLI build: SHRUB V1.60 for the M-VAVE SMK-37 Elite / Pro.

Usage: ./build.sh [options] [SHRUB.fwsc] [M-VAVE.fwsc] [output folder]

Without file names, the two input packages are found by their contents in
this folder ($HERE) and in the current folder:
  - SHRUB V1.60 for the FM-1 (.fwsc, from https://shrub.audio)
  - "SMK-37 Elite 016" or "SMK-37 Pro 016" (.fwsc, from M-VAVE)

Options:
  --faders off|raw|filtered   faders 1-4: off (default), raw (shows the pad/fader
                              crosstalk), or filtered
  --all                       build all three fader variants
  --out FOLDER                where the firmware goes (default: out)
  --get-toolchain             download the compiler into $TC_HOME and stop
  -h, --help                  this text

The compiler (pi32v2-llvm $TC_VERSION) is looked for in \$TC, in
$TC_HOME and on the PATH; if it is missing, the script offers to download it.
EOF
}

# ------------------------------------------------------------------ options
FADERS=${ELITE_FADERS:-0}
DEMO=${ELITE_DEMO:-0}
ALL=0
OUT=
GET_TC=0
POS=
while [ $# -gt 0 ]; do
    case $1 in
        -h|--help) usage; exit 0 ;;
        --all) ALL=1 ;;
        --get-toolchain) GET_TC=1 ;;
        --out) [ $# -ge 2 ] || fail "--out needs a folder name"; OUT=$2; shift ;;
        --out=*) OUT=${1#--out=} ;;
        --faders|--faders=*)
            if [ "$1" = --faders ]; then [ $# -ge 2 ] || fail "--faders needs off, raw or filtered"; v=$2; shift
            else v=${1#--faders=}; fi
            case $v in off|0) FADERS=0 ;; raw|1) FADERS=1 ;; filtered|2) FADERS=2 ;;
                *) fail "--faders must be off, raw or filtered (not '$v')" ;; esac ;;
        --demo) DEMO=1 ;;
        -*) fail "unknown option '$1' (see ./build.sh --help)" ;;
        *) POS="$POS
$1" ;;
    esac
    shift
done
SHRUB_PKG=$(printf '%s\n' "$POS" | sed -n 2p)
BASE_PKG=$(printf '%s\n' "$POS" | sed -n 3p)
POS_OUT=$(printf '%s\n' "$POS" | sed -n 4p)
[ -n "$(printf '%s\n' "$POS" | sed -n 5p)" ] && fail "too many file names (see ./build.sh --help)"
[ -z "$OUT" ] && OUT=$POS_OUT
OUT=${OUT:-out}
case $FADERS in 0|1|2) ;; *) fail "ELITE_FADERS must be 0, 1 or 2" ;; esac

command -v python3 >/dev/null 2>&1 || fail "Python 3 is needed (python3 was not found)."

# ----------------------------------------------------------------- compiler
have_tc() { for t in clang ld.lld llvm-nm llvm-objcopy llvm-objdump; do [ -x "$1/$t" ] || return 1; done; }

sha256_of() {
    if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1" | cut -d' ' -f1
    elif command -v shasum >/dev/null 2>&1; then shasum -a 256 "$1" | cut -d' ' -f1
    else python3 -c 'import hashlib,sys;print(hashlib.sha256(open(sys.argv[1],"rb").read()).hexdigest())' "$1"; fi
}

fetch() {   # fetch URL FILE
    if command -v curl >/dev/null 2>&1; then curl -fL --retry 3 --progress-bar -o "$2" "$1"
    elif command -v wget >/dev/null 2>&1; then wget -O "$2" "$1"
    else fail "curl or wget is needed to download the compiler."; fi
}

get_toolchain() {
    case "$(uname -s)-$(uname -m)" in
        Linux-x86_64|Linux-amd64) plat=linux-x64 ;;
        Linux-aarch64|Linux-arm64) plat=linux-arm64 ;;
        Darwin-arm64) plat=macos-arm64 ;;
        Darwin-x86_64) plat=macos-x64 ;;
        *) fail "no prebuilt compiler for $(uname -s) $(uname -m). Get pi32v2-llvm from
  https://github.com/jvitkauskas/pi32v2-llvm and run with TC=/path/to/its/bin" ;;
    esac
    asset=pi32v2-llvm-$TC_VERSION-$plat.tar.xz
    mkdir -p "$TC_HOME"
    say "Downloading the compiler ($asset) ..."
    fetch "$TC_URL/$asset" "$TC_HOME/$asset" || fail "download failed: $TC_URL/$asset"
    fetch "$TC_URL/SHA256SUMS" "$TC_HOME/SHA256SUMS" || fail "download failed: $TC_URL/SHA256SUMS"
    want=$(grep " $asset\$" "$TC_HOME/SHA256SUMS" | cut -d' ' -f1)
    got=$(sha256_of "$TC_HOME/$asset")
    if [ -z "$want" ] || [ "$want" != "$got" ]; then
        rm -f "$TC_HOME/$asset"; fail "the downloaded compiler has the wrong checksum; please try again."
    fi
    say "Checksum OK. Unpacking ..."
    tar -xJf "$TC_HOME/$asset" -C "$TC_HOME" || fail "could not unpack $asset (is xz installed?)"
    rm -f "$TC_HOME/$asset" "$TC_HOME/SHA256SUMS"
    TC=$TC_HOME/pi32v2-llvm-$TC_VERSION-$plat/bin
    have_tc "$TC" || fail "the unpacked compiler is incomplete ($TC)"
    say "Compiler installed in $TC"
}

find_tc() {
    if [ -n "${TC:-}" ]; then
        have_tc "$TC" && return 0
        fail "TC=$TC does not hold the pi32v2-llvm tools (clang, ld.lld, llvm-nm, llvm-objcopy, llvm-objdump)."
    fi
    for d in "$TC_HOME"/pi32v2-llvm-*/bin; do have_tc "$d" && { TC=$d; return 0; }; done
    p=$(command -v pi32v2-clang 2>/dev/null || true)
    if [ -n "$p" ] && have_tc "$(dirname "$p")"; then TC=$(dirname "$p"); return 0; fi
    return 1
}

if [ "$GET_TC" = 1 ]; then
    if find_tc; then say "The compiler is already there: $TC"; else get_toolchain; fi
    exit 0
fi
if ! find_tc; then
    say "The pi32v2-llvm compiler was not found."
    if [ -t 0 ]; then
        printf 'Download the prebuilt one (%s) into %s now? [Y/n] ' "$TC_RELEASE" "$TC_HOME"
        read -r answer || answer=n
        case $answer in
            ""|y|Y|yes|YES) get_toolchain ;;
            *) fail "no compiler. Run ./build.sh --get-toolchain, or set TC=/path/to/pi32v2-llvm/bin" ;;
        esac
    else
        fail "no compiler. Run ./build.sh --get-toolchain, or set TC=/path/to/pi32v2-llvm/bin"
    fi
fi

# ------------------------------------------------------------------- inputs
if [ -z "$SHRUB_PKG" ] || [ -z "$BASE_PKG" ]; then
    MISSING=$(mktemp)
    found=$(python3 -I "$HERE/tools/find_inputs.py" "$HERE" "$PWD" 2>"$MISSING" || true)
    [ -z "$SHRUB_PKG" ] && SHRUB_PKG=$(printf '%s\n' "$found" | sed -n 's/^shrub //p')
    [ -z "$BASE_PKG" ] && BASE_PKG=$(printf '%s\n' "$found" | sed -n 's/^base //p')
    missing=$(cat "$MISSING"); rm -f "$MISSING"
    if [ -z "$SHRUB_PKG" ] || [ -z "$BASE_PKG" ]; then
        fail "an input package is missing. Put these files in $HERE (any file name):
$missing"
    fi
fi
[ -f "$SHRUB_PKG" ] || fail "file not found: $SHRUB_PKG"
[ -f "$BASE_PKG" ] || fail "file not found: $BASE_PKG"

# -------------------------------------------------------------------- build
# build_one FADERS DIR: compile the Elite layer and build the package into DIR.
build_one() {
    faders=$1; dir=$2
    mkdir -p "$dir/obj"
    CFLAGS="--target=pi32v2 -mcpu=r3 -std=gnu11 -ffreestanding -ffunction-sections -fdata-sections -fno-jump-tables -Wall -Wno-unused-function -Werror=ignored-attributes -I$HERE/src/shim -I$HERE/src -DELITE_FADERS=$faders -DELITE_DEMO=$DEMO"
    # The layer must end below RES1 (Flash 0x95000) on SHRUB V1.60: the scanner and
    # panel (timing-sensitive) stay at -O2, the Flash wrapper and the demo are built for size.
    # The demo build only fits with the panel built for size too.
    PANEL_OPT=-O2; [ "$DEMO" = 1 ] && PANEL_OPT=-Os
    "$TC/clang" $CFLAGS -O2 -c "$HERE/src/elite_scan.c" -o "$dir/obj/elite_scan.o"
    "$TC/clang" $CFLAGS $PANEL_OPT -c "$HERE/src/elite_panel.c" -o "$dir/obj/elite_panel.o"
    for f in elite_flash elite_demo; do
        "$TC/clang" $CFLAGS -Os -c "$HERE/src/$f.c" -o "$dir/obj/$f.o"
    done
    "$TC/clang" --target=pi32v2 -mcpu=r3 -c "$HERE/src/stubs.S" -o "$dir/obj/stubs.o"
    ROOTS="-u elite_tick -u elite_panel_init -u elite_adc -u elite_led_keys_mask -u elite_led_key -u elite_led_button -u elite_lcd_regs -u elite_lcd_pins -u elite_key_note -u elite_noteon_vel -u elite_pop_hook -u elite_splash_last -u elite_flash_read -u elite_flash_erase -u elite_flash_write"
    "$TC/ld.lld" -T "$HERE/src/shrub_v160.ld" --gc-sections $ROOTS -o "$dir/elite.elf" "$dir"/obj/*.o
    "$TC/llvm-nm" -n "$dir/elite.elf" > "$dir/elite.map"
    ELITE_FADERS=$faders ELITE_DEMO=$DEMO python3 -I "$HERE/tools/build_port.py" \
        "$SHRUB_PKG" "$BASE_PKG" "$dir/elite.elf" "$TC" "$dir" > "$dir/build.log" \
        || { cat "$dir/build.log" >&2; fail "packaging stopped (see the message above)"; }
    # Every patch site is disassembled: a jump that lands nowhere stops the build.
    python3 -I "$HERE/tools/verify_build.py" "$dir" "$TC" > "$dir/verify.log"
    grep -q '^unresolved jumps: 0$' "$dir/verify.log" || fail "patch check failed, see $dir/verify.log"
}

say "SHRUB package:  $SHRUB_PKG"
say "M-VAVE package: $BASE_PKG"
say "Compiler:       $TC"
mkdir -p "$OUT"
if [ "$ALL" = 1 ]; then VARIANTS="0 2 1"; else VARIANTS=$FADERS; fi
BUILT=
for f in $VARIANTS; do
    case $f in
        0) name=normal;     what="faders off" ;;
        1) name=faders-raw; what="faders raw, for testing" ;;
        2) name=faders;     what="faders filtered" ;;
    esac
    [ "$DEMO" = 1 ] && what="$what, self-playing demo"
    if [ "$ALL" = 1 ]; then dir=$OUT/$name; else dir=$OUT; fi
    say ""; say "Building ($what) ..."
    build_one "$f" "$dir"
    pkg=$(ls -t "$dir"/SHRUB-Elite-V160-*.fwsc | head -1)
    [ "$dir" = "$OUT" ] || cp "$pkg" "$OUT/"
    ident=$(sed -n 's/.*"identity": "\(.*\)".*/\1/p' "$dir/build.log" | head -1)
    BUILT="$BUILT
  $OUT/$(basename "$pkg")
      $what; shown as package $ident"
    say "OK: all patches checked."
done
say ""
say "Done. Firmware:$BUILT"
say ""
say "To install: back up your unit first, then M-Flasher > FLASH FIRMWARE > select the file."
say "Check the plan before flashing: it writes 0x04000-0xA6FFF only; bootloader, calibration,"
say "presets and MAC must stay untouched."
