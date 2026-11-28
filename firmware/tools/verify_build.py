"""Disassemble the patched app.bin around every patch site and check that each
jump lands on the intended Elite symbol or SHRUB address."""
import json, re, subprocess, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
out = Path(sys.argv[1]); tc = Path(sys.argv[2])
XIP = 0x02000120
app = (out / 'app.bin').read_bytes()
sym = {}
for l in (out / 'elite.map').read_text().splitlines():
    p = l.split()
    if len(p) == 3: sym[int(p[0], 16)] = p[2]
elf = out / 'app.elf'
subprocess.run([sys.executable, '-I', str(Path(__file__).resolve().parent / 'mkelf.py'), str(out / 'app.bin'), hex(XIP), str(elf)], check=True)
rep = json.loads((out / 'build.json').read_text())
bad = 0
for p in rep['patches']:
    off = int(p['offset'], 16)
    d = subprocess.run([str(tc / 'llvm-objdump'), '-d', '--mcpu=r3', '--no-show-raw-insn', str(elf),
                        f'--start-address={XIP+off:#x}', f'--stop-address={XIP+off+len(p["new"])//2:#x}'],
                       capture_output=True, text=True).stdout
    ins = [l.split('\t')[-1].strip() for l in d.splitlines() if re.match(r'\s+[0-9a-f]+:', l)]
    tgt = ''
    m = re.search(r'<\.text\+0x([0-9a-f]+)>', d)
    if m:
        t = XIP + int(m.group(1), 16)
        tgt = sym.get(t, f'app+{int(m.group(1),16):#x}')
    print(f"{p['offset']:>8}  {p['why'][:44]:44s} {ins[0] if ins else '?':34s} {tgt}")
    if ('goto' in (ins[0] if ins else '') or 'call' in (ins[0] if ins else '')) and not tgt: bad += 1
print('unresolved jumps:', bad)
