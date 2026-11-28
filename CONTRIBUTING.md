# Contributing to SIR BROCCOLI

Thanks for helping grow the SHRUB! 🥦

1. **Back up first.** Always run BACKUP FULL FLASH in M-Flasher and keep m-bootloader installed.
2. **Build reproducibly.** `firmware/build.sh` must still produce a package that `firmware/tools/verify_build.py`
   accepts (`unresolved jumps: 0`).
3. **Check the install plan** with `tools/mfcheck` against your backup: bootloader, calibration (0xC1000) and
   chip key / MAC (0xFF000) must stay untouched.
4. **Never write factory data.** `elite_flash.c` refuses it; keep it that way.
5. **Test on hardware** and say what you tested (unit, bootloader version, build name shown in M-Flasher).
6. Never commit SHRUB or M-VAVE firmware packages, flash backups or built `.fwsc` files.

Good first issues are listed in the README under "Known issues".
