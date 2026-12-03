"""Find the two input packages for build.sh by content (SHA-256), whatever their file names.
usage: find_inputs.py DIR...   prints "shrub PATH" and "base PATH" lines; explains on stderr what is missing."""
import hashlib, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from build_port import SHRUB_SHA, BASE_SHA

shrub = base = None
odd = []
seen = set()
for d in sys.argv[1:]:
    p = Path(d)
    if not p.is_dir():
        continue
    for f in sorted(p.glob('*.fwsc')):
        r = f.resolve()
        if r in seen:
            continue
        seen.add(r)
        h = hashlib.sha256(r.read_bytes()).hexdigest()
        if h == SHRUB_SHA:
            shrub = shrub or r
        elif h in BASE_SHA:
            base = base or r
        elif 'shrub' in f.name.lower():
            odd.append(f.name)
if shrub:
    print('shrub', shrub)
if base:
    print('base', base)
if not shrub:
    print('  - SHRUB V1.60 for the FM-1 (.fwsc, from https://shrub.audio)', file=sys.stderr)
    for name in odd:
        print(f'    ({name} was found, but it is not SHRUB V1.60: this source builds V1.60 only)', file=sys.stderr)
if not base:
    print('  - the M-VAVE firmware package "SMK-37 Elite 016" or "SMK-37 Pro 016" (.fwsc, from M-VAVE)',
          file=sys.stderr)
