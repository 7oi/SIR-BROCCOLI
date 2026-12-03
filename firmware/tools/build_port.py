"""Build SHRUB V1.60 for the M-VAVE SMK-37 Elite.

Inputs (verified by SHA-256): SHRUB-V1.60.fwsc, the M-VAVE SMK-37 Elite 016 or
SMK-37 Pro 016 .fwsc (only its boot area, ota.bin and package header are used;
both give the same output), and the linked Elite layer (elite.elf, from
build.sh). Output: SHRUB-Elite-V160.fwsc for M-Flasher (FLASH FIRMWARE), plus
app.bin and flash.bin for inspection.

Every patch states the original bytes it replaces; a mismatch stops the build."""
import os, hashlib, struct, subprocess, sys, json
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from jlfw import Package, app_table, app_dec, app_enc, build_app_area, BOOT_AREA

SHRUB_SHA = 'd14aa5f4f51c0f76ffda4d756f7cc66653ca500bdbc0d3d3c84dae1da475f930'   # SHRUB V1.60
BASE_SHA = {'b2ee38abfef3ae922e4eecdb8a551e14345300ae6f270265feacd33b6ef99cb6': 'SMK-37 Elite 016',
            '2d98ce72530e71d617384963423820536f094501299e2cfec0a8d3c3fb6bcfb0': 'SMK-37 Pro 016'}
XIP = 0x02000120                 # app.bin offset 0
CODE_OFF = 0x8DA1C               # Elite layer inside app.bin (0xFF padding right after SHRUB's .data image)
RES_PHYS = 0x95000               # RES1 wavetables (SHRUB expects 0xEA000)
RES_XIP = 0x02000000 + RES_PHYS - 0x4000
PKG_END = RES_PHYS + 0x12000     # package = firmware + RES1 only: updates keep SHRUB's saves
MARKER_PHYS = 0xA7000            # elite_flash.c format marker, just above the package
BUILD = 12
DEMO = os.environ.get('ELITE_DEMO') == '1'     # self-playing demo variant
FADERS = os.environ.get('ELITE_FADERS') or '0'  # 0 off, 1 raw, 2 filtered (elite_panel.c)
if FADERS not in ('0', '1', '2'): raise SystemExit('BUILD STOPPED: ELITE_FADERS must be 0, 1 or 2')
VARIANT = ('x' if FADERS != '0' else 'd') if DEMO else {'0': 'b', '1': 'r', '2': 'f'}[FADERS]   # the identity has at most 19 characters
SUFFIX = ('-DEMO' if DEMO else '') + {'0': '', '1': '-FADERS-RAW', '2': '-FADERS'}[FADERS]
IDENTITY = f"SMK-37 Elite_160{VARIANT}{BUILD}"

def die(msg):
    raise SystemExit('BUILD STOPPED: ' + msg)

def sha(b): return hashlib.sha256(b).hexdigest()

def symbols(elf, nm):
    out = subprocess.run([nm, '--defined-only', elf], capture_output=True, text=True, check=True).stdout
    return {l.split()[2]: int(l.split()[0], 16) for l in out.splitlines() if len(l.split()) == 3}

def branch(at_off, target, kind):
    """4-byte PI32v2 call/goto from app offset at_off to absolute XIP target."""
    rel = target - (XIP + at_off + 4)
    if rel & 1 or not -(1 << 22) <= rel < (1 << 22): die(f'branch out of range at {at_off:#x}')
    n = (rel >> 1) & 0x3FFFFF
    base = {'call': 0xEA80, 'goto': 0xEAC0}[kind]
    return struct.pack('<HH', base | (n >> 16), n & 0xFFFF)

NOP = b'\x00\x00'

def main(shrub_path, elite_path, elf, tools, out):
    out = Path(out); out.mkdir(parents=True, exist_ok=True)
    sraw, eraw = Path(shrub_path).read_bytes(), Path(elite_path).read_bytes()
    if sha(sraw) != SHRUB_SHA: die('SHRUB package is not V1.60 (FM-1_901)')
    if sha(eraw) not in BASE_SHA: die('M-VAVE package is not SMK-37 Elite 016 or SMK-37 Pro 016')
    sp, ep = Package(sraw), Package(eraw)
    sflash = sp.file('flash.bin')['data']
    stab = app_table(sflash)
    area = app_dec(sflash[BOOT_AREA:], 0, (stab[0].len + 31) & ~31)
    ent = {e.name: e for e in stab}
    app = bytearray(area[ent['app.bin'].addr: ent['app.bin'].addr + ent['app.bin'].len])
    cfg = area[ent['cfg_tool.bin'].addr: ent['cfg_tool.bin'].addr + ent['cfg_tool.bin'].len]
    res = sp.file('res.bin')['data']
    if res[:4] != b'RES1' or len(res) != 0x12000: die('unexpected res.bin')

    sym = symbols(elf, str(Path(tools) / 'llvm-nm'))
    blob_path = out / 'layer.bin'
    subprocess.run([str(Path(tools) / 'llvm-objcopy'), '-O', 'binary', '--only-section=.text',
                    '--only-section=.rodata', '--only-section=.data', elf, str(blob_path)], check=True)
    blob = blob_path.read_bytes()
    if not blob: die('empty Elite layer')
    if sym.get('__elite_text_start', XIP + CODE_OFF) != XIP + CODE_OFF: die(f'layer not linked at app+{CODE_OFF:#x}')
    end = CODE_OFF + len(blob)
    if end > len(app):
        if any(b != 0xFF for b in app[CODE_OFF:]): die('padding region is not blank')
        app += b'\xff' * (end - len(app))
    if any(b != 0xFF for b in app[CODE_OFF:end]): die('layer would overwrite SHRUB bytes')
    app[CODE_OFF:end] = blob

    log = []
    def patch(off, old_hex, new, why):
        old = bytes.fromhex(old_hex.replace(' ', ''))
        if bytes(app[off:off+len(old)]) != old:
            die(f'{why}: expected {old.hex()} at {off:#x}, found {bytes(app[off:off+len(old)]).hex()}')
        if len(new) > len(old): die(f'{why}: replacement longer than original')
        app[off:off+len(new)] = new
        log.append(dict(offset=hex(off), old=old.hex(), new=bytes(new).hex(), why=why))

    def s(name):
        if name not in sym: die('missing symbol ' + name)
        return sym[name]
    # Offsets are SHRUB V1.60 app.bin offsets; where they moved, V1.59 offsets follow in braces
    # and V1.33 offsets in brackets (docs/porting-notes.md).
    # --- panel, LEDs, analog inputs: FM-1 routines become jumps into the Elite layer
    patch(0x141C, '7f04e29a', branch(0x141C, s('elite_tick'), 'goto'), 'panel tick -> Elite scanner')               # [0x11F6]
    patch(0x1816, '7a0441e0', branch(0x1816, s('elite_panel_init'), 'goto'), 'panel init -> Elite scanner init')   # [0x15EE]
    patch(0x17C2, 'c1ff00310100', branch(0x17C2, s('elite_adc'), 'goto'), 'ADC (MASTER/battery) -> K8 / USB power') # [0x159A]
    patch(0x174C, '7a04e29d', branch(0x174C, s('elite_led_keys_mask'), 'goto'), 'key LED mask -> pad RGB')        # [0x1524]
    patch(0x198C, '1004b0ec', branch(0x198C, s('elite_led_key'), 'goto'), 'key LED -> pad RGB')                   # [0x175E]
    patch(0x19A4, '1004b0ec', branch(0x19A4, s('elite_led_button'), 'goto'), 'button LED -> Elite LED map')       # [0x1776]
    # --- display: Elite pins (CS PC8, DC PB5, RGB route) and ST7789 registers
    patch(0x0F9A, '1004483a', branch(0x0F9A, s('elite_lcd_regs'), 'goto'), 'LCD registers -> Elite setup')       # [0x0ECC]
    old_pins = bytes(app[0xFC6:0xFEC])                                                                           # [0x0EF8]
    if old_pins[:4] != bytes.fromhex('60e0a00a'): die('LCD pin block not found at 0xFC6')
    patch(0xFC6, old_pins.hex(), branch(0xFC6, s('elite_lcd_pins'), 'call') + NOP * 17, 'LCD pins -> Elite pins')
    patch(0x0D82, '00ef 8000', bytes.fromhex('00ef800f'), 'LCD CS high: PC7 -> PC8')   # [0x0CB2]
    patch(0x0DD2, '00ef 8050', bytes.fromhex('00ef805f'), 'LCD CS high: PC7 -> PC8')   # [0x0D02]
    patch(0x0DD6, 'c0ef 805f', bytes.fromhex('f0ef2050'), 'LCD DC low: PC8 -> PB5')    # [0x0D06]
    patch(0x0DDA, 'c0ef 8050', bytes.fromhex('c0ef805f'), 'LCD CS low: PC7 -> PC8')    # [0x0D0A]
    patch(0x0DFC, '00ef 8050', bytes.fromhex('00ef805f'), 'LCD CS high: PC7 -> PC8')   # [0x0D2C]
    patch(0x0E12, '00ef 800f', bytes.fromhex('30ef2000'), 'LCD DC high: PC8 -> PB5')   # [0x0D42]
    patch(0x0E16, 'c0ef 8000', bytes.fromhex('c0ef800f'), 'LCD CS low: PC7 -> PC8')    # [0x0D46]
    # --- no TRS MIDI IN on the Elite: keep the parser buffers, skip UART/PH7 setup. The
    # UART's 256-byte receive buffer (0x1C0B300) is then free: shrub_v160.ld uses it.
    patch(0x371C, 'c1ffb0010002', branch(0x371C, XIP + 0x37A0, 'goto') + NOP, 'UART MIDI IN off (PH7)')   # [0x269A]
    # --- SHRUB's own USB recovery (OCT- + OCT+ at power-on) leads to the FM-1 web
    # installer: disabled on the Elite. m-bootloader's recovery (SEQ REC) remains.
    patch(0xB5C4, 'bfead4ff', bytes.fromhex('4020') + NOP, 'SHRUB FM-1 recovery check off')   # {0xB55C} [0x8D58]
    # --- played key velocity
    patch(0x10676, 'bfeaf8ef', branch(0x10676, s('elite_key_note'), 'call'), 'key velocity: event value -> note on')   # {0x10560} [0xCC48]
    patch(0xE716, 'bfead9fc', branch(0xE716, s('elite_noteon_vel'), 'call'), 'key velocity: engine + MIDI out')       # {0xE626} [0xB400]
    patch(0x109E8, 'bfea6284', branch(0x109E8, s('elite_pop_hook'), 'call'), 'keyboard octave for extra keys')       # {0x108E0} [0xCE00]
    patch(0x5AFE, '80d473614220c300', branch(0x5AFE, s('elite_splash_last'), 'goto') + NOP * 2, 'boot animation end -> broccoli label')   # [0x4A68]
    # --- Flash: accept the Elite chip IDs, relocate RES1, translate every access
    patch(0x3D3A, '10f80266', bytes.fromhex('10f802d6'), 'Flash ID: 0xB3 -> 0xEB (0x85 kept)')   # [0x2CB8]
    for off, old in ((0xD31C, 0x020E6000), (0xD34C, 0x020E6000), (0xD386, 0x020E6020), (0xD3AA, 0x020E6020)):   # {0xD22C..} [0xA500..]
        patch(off + 2, struct.pack('<I', old).hex(), struct.pack('<I', old - 0x020E6000 + RES_XIP), 'RES1 XIP address')
    # Cache flush of the RES1 window, in 32 KB units of the end address: 1045 (0x020A8000) covers 0x020A3000.
    if not (1045 << 15) >= RES_XIP + 0x12000 > (1044 << 15): die('RES1 cache flush bound')
    patch(0xD346, '03ff1f24', bytes.fromhex('03ff1524'), 'RES1 cache flush end')   # {0xD256} [0xA52A]
    tbl = 0x8D8C8      # .data image copied to 0x1C08000 {0x8D6FC} [0x8A9AC]; V1.59 added a word at +4
    for off, old, name in ((0x14, 0x01C0160C, 'elite_flash_erase'), (0x18, 0x01C01558, 'elite_flash_read'),
                           (0x1C, 0x01C01642, 'elite_flash_write')):
        patch(tbl + off, struct.pack('<I', old).hex(), struct.pack('<I', s(name)), 'Flash pointer -> ' + name)
    # --- dead SHRUB code reused for rarely run layer functions (see shrub_v160.ld). Each hole
    # starts right after the jump patched over the routine's first instruction above.
    holes_used = {}
    for sec, start, end, what in (('.hole_tick', 0x1420, 0x174C, 'panel tick body'),
                                  ('.hole_mask', 0x1750, 0x17C2, 'key LED mask body'),
                                  ('.hole_adc',  0x17C8, 0x1816, 'ADC body'),
                                  ('.hole_init', 0x181A, 0x1956, 'panel init body')):
        path = out / (sec[1:] + '.bin')
        subprocess.run([str(Path(tools) / 'llvm-objcopy'), '-O', 'binary', '--only-section=' + sec, elf, str(path)],
                       check=True)
        code = path.read_bytes()
        holes_used[sec] = f'{len(code)}/{end - start}'
        if not code: continue
        if s('__' + sec[1:]) != XIP + start: die(f'{sec} not linked at app+{start:#x}')
        if len(code) > end - start: die(f'{sec} overflows its hole')
        patch(start, bytes(app[start:start + len(code)]).hex(), code, f'dead SHRUB code ({what}) -> layer code')

    # --- package: app area + RES1 (storage is formatted once by the firmware)
    def region(name, addr, length, attr=0x92, index=0x81):
        return dict(name=name, addr=addr, len=length, attr=attr, index=index, pad=b'\0\0')
    app_addr = 0x120
    cfg_addr = app_addr + len(app)
    spec = [dict(name='app.bin', addr=app_addr, len=len(app), attr=0x82, index=255, pad=b'\0\0',
                 tail=ent['app.bin'].raw[16:]),
            dict(name='cfg_tool.bin', addr=cfg_addr, len=len(cfg), attr=0x82, index=255, pad=b'\0\0',
                 tail=ent['cfg_tool.bin'].raw[16:]),
            region('VM', 0xA8000, 0x19000, 0x12, 0x80),
            region('PRCT', 0x0, RES_PHYS, 0x92, 0x82),
            region('USR', RES_PHYS, 0x12000),
            region('USRTRIM', 0xC1000, 0x1000),
            region('USRFLASH', 0xC2000, 0x39000),
            region('BTIF', 0xFB000, 0x1000, 0x92, 0x80)]
    plain = build_app_area(spec, {'app.bin': bytes(app), 'cfg_tool.bin': cfg}, stab[0].raw[16:])
    # Also keeps the encrypted firmware below the plaintext XIP window, which starts at RES1.
    if BOOT_AREA + len(plain) > RES_PHYS: die(f'firmware area ends at {BOOT_AREA + len(plain):#x}, overlaps RES1 at {RES_PHYS:#x}')
    if PKG_END > MARKER_PHYS: die('package would cover the format marker')
    eflash = ep.file('flash.bin')['data']
    flash = bytearray(b'\xff' * PKG_END)
    flash[:BOOT_AREA] = eflash[:BOOT_AREA]           # never written by M-Flasher
    flash[BOOT_AREA:BOOT_AREA + len(plain)] = app_enc(plain)
    flash[RES_PHYS:RES_PHYS + len(res)] = res
    tab = app_table(bytes(flash))
    if [e.name for e in tab][:3] != ['app_area_head', 'app.bin', 'cfg_tool.bin']: die('table check')

    files = []
    off = 0x400
    rec = ep.file('flash.bin')['rec']
    files.append((rec, bytes(flash), off)); off += len(flash)
    ota = ep.file('ota.bin')
    off = (off + 0xFF) & ~0xFF
    files.append((ota['rec'], ota['data'], off))
    pkg = Package.build(IDENTITY, files, ep.head)
    check = Package(pkg)
    if check.identity != IDENTITY or check.file('flash.bin')['data'] != bytes(flash): die('package check')

    (out / f"SHRUB-Elite-V160-b{BUILD}{SUFFIX}.fwsc").write_bytes(pkg)
    (out / 'app.bin').write_bytes(app)
    (out / 'flash.bin').write_bytes(flash)
    report = dict(identity=IDENTITY, build=BUILD, faders=FADERS, package_sha256=sha(pkg), app_sha256=sha(bytes(app)),
                  app_bytes=len(app), layer_bytes=len(blob), layer_xip=hex(XIP + CODE_OFF),
                  firmware_end=hex(BOOT_AREA + len(plain)), res1_phys=hex(RES_PHYS), holes_used=holes_used,
                  flash_image_end=hex(PKG_END), base_package=BASE_SHA[sha(eraw)], patches=log,
                  table=[repr(e) for e in tab])
    (out / 'build.json').write_text(json.dumps(report, indent=1) + '\n')
    print(json.dumps({k: v for k, v in report.items() if k not in ('patches', 'table')}, indent=1))
    print(len(log), 'patches applied')

if __name__ == '__main__':
    main(*sys.argv[1:6])
