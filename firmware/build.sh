#!/bin/sh
# SIR BROCCOLI: build SHRUB V1.33 for the M-VAVE SMK-37 Elite.  usage: build.sh SHRUB-V1.33.fwsc SMK-37_Elite_016.fwsc OUTDIR
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
TC=${TC:?set TC to the bin directory of pi32v2-llvm (clang, ld.lld, llvm-nm)}
OUT=$3; mkdir -p "$OUT/obj"
CFLAGS="--target=pi32v2 -mcpu=r3 -std=gnu11 -O2 -ffreestanding -ffunction-sections -fdata-sections -fno-jump-tables -Wall -Wno-unused-function -Werror=ignored-attributes -I$HERE/src/shim -I$HERE/src ${ELITE_DEMO:+-DELITE_DEMO=$ELITE_DEMO}"
for f in elite_scan elite_panel elite_flash elite_demo; do
  "$TC/clang" $CFLAGS -c "$HERE/src/$f.c" -o "$OUT/obj/$f.o"
done
"$TC/clang" --target=pi32v2 -mcpu=r3 -c "$HERE/src/stubs.S" -o "$OUT/obj/stubs.o"
ROOTS="-u elite_tick -u elite_panel_init -u elite_adc -u elite_led_keys_mask -u elite_led_key -u elite_led_button -u elite_lcd_regs -u elite_lcd_pins -u elite_key_note -u elite_noteon_vel -u elite_pop_hook -u elite_splash_last -u elite_flash_read -u elite_flash_erase -u elite_flash_write"
"$TC/ld.lld" -T "$HERE/src/shrub_v133.ld" --gc-sections $ROOTS -o "$OUT/elite.elf" "$OUT"/obj/*.o
"$TC/llvm-nm" -n "$OUT/elite.elf" > "$OUT/elite.map"
python3 -I "$HERE/tools/build_port.py" "$1" "$2" "$OUT/elite.elf" "$TC" "$OUT"
