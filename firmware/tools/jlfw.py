"""JieLi AC79 / M-VAVE .fwsc reader and writer (CRC16/XMODEM, ENC cipher).
Format per m-flasher src/formats.rs (MIT). Writer verified by byte-exact round trip."""
import struct
CHIP_KEY = 0x980F
BOOT_AREA = 0x4000
BLOCK, KEEP = 0x30, 0x2F

def crc16(d, crc=0):
    for b in d:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc

def enc(d, key):
    out = bytearray(len(d))
    for i, b in enumerate(d):
        out[i] = b ^ (key & 0xFF)
        key = ((key << 1) ^ (0x1021 if key & 0x8000 else 0)) & 0xFFFF
    return bytes(out)

def cstr(b): return b.split(b'\0', 1)[0].decode('latin1')

class Entry:
    FMT = '<HHIIBB2s16s'
    def __init__(self, raw):
        self.raw = bytes(raw)
        hc, self.dcrc, self.addr, self.len, self.attr, self.index, self.pad, name = struct.unpack(self.FMT, raw)
        self.name = cstr(name); self.valid = crc16(raw[2:]) == hc
    @staticmethod
    def build(name, addr, length, attr, index, dcrc=0, pad=b'\0\0', tail=None):
        n = (name.encode() + b'\0').ljust(16, b'\xff') if tail is None else tail
        body = struct.pack('<HIIBB2s16s', dcrc, addr, length, attr, index, pad, n)
        return Entry(struct.pack('<H', crc16(body)) + body)
    def __repr__(self): return f'{self.name:14s} addr={self.addr:#08x} len={self.len:#08x} attr={self.attr:#04x} idx={self.index} crc={self.dcrc:#06x}'

def app_dec(area, off, n, key=CHIP_KEY):
    a0 = off - off % 32; out = bytearray()
    a = a0
    while a < off + n:
        out += enc(area[a:a+32], key ^ ((a >> 2) & 0xFFFF)); a += 32
    return bytes(out[off-a0:off-a0+n])

def app_enc(plain, key=CHIP_KEY):
    assert len(plain) % 32 == 0
    return b''.join(enc(plain[a:a+32], key ^ ((a >> 2) & 0xFFFF)) for a in range(0, len(plain), 32))

class Package:
    def __init__(self, raw):
        n = 0
        while n < 20 or raw[n*BLOCK+KEEP] == 0x7D:
            n += 1
        ident = ''
        for i in range(n):
            m = raw[i*BLOCK+KEEP]
            if m == 0x7D: break
            ident += chr((m - i - 1) & 0xFF)
        self.identity, self.nblocks = ident, n
        self.markers = bytes(raw[i*BLOCK+KEEP] for i in range(n))
        image = b''.join(raw[i*BLOCK:i*BLOCK+KEEP] for i in range(n)) + raw[n*BLOCK:]
        self.image = image
        self.head = enc(image[:0x40], 0xFFFF)
        assert crc16(self.head[2:]) == struct.unpack_from('<H', self.head)[0]
        count = struct.unpack_from('<H', self.head, 8)[0]
        lst = image[0x40:0x40+0x50*count]
        assert crc16(lst) == struct.unpack_from('<H', self.head, 2)[0]
        self.files = []
        for i in range(count):
            e = enc(lst[i*0x50:(i+1)*0x50], 0xFFFF)
            off, size = struct.unpack_from('<II', e, 8)
            self.files.append(dict(rec=e, name=cstr(e[0x40:]), off=off, size=size, data=image[off:off+size]))
    def file(self, name): return next(f for f in self.files if f['name'] == name)

    @staticmethod
    def build(identity, files, head_tail):
        """files: list of (rec80_template, data, offset); CRCs/sizes recomputed, gaps filled with 0xFF."""
        count = len(files)
        recs = []
        total = max(off + len(data) for _, data, off in files)
        image = bytearray(b'\xff' * total)
        for rec, data, off in files:
            r = bytearray(rec)
            struct.pack_into('<H', r, 4, crc16(data))
            struct.pack_into('<II', r, 8, off, len(data))
            recs.append(bytes(r)); image[off:off+len(data)] = data
        lst = b''.join(enc(r, 0xFFFF) for r in recs)
        assert 0x40 + len(lst) <= min(off for _, _, off in files)
        head = bytearray(head_tail)
        struct.pack_into('<HIH', head, 2, crc16(lst), total, count)
        struct.pack_into('<H', head, 0, crc16(bytes(head[2:])))
        image[:0x40] = enc(bytes(head), 0xFFFF); image[0x40:0x40+len(lst)] = lst
        ident = identity.encode('latin1')
        assert len(ident) < 20
        n = 20
        out = bytearray()
        for i in range(n):
            m = ((ident[i] + i + 1) & 0xFF) if i < len(ident) else 0x7D
            out += image[i*KEEP:(i+1)*KEEP] + bytes([m])
        out += image[n*KEEP:]
        return bytes(out)

def app_table(flash):
    area = flash[BOOT_AREA:]
    out = []
    for i in range(16):
        e = Entry(app_dec(area, 32*i, 32))
        if not e.valid: break
        out.append(e)
    return out

def build_app_area(entries_spec, files, head_tail=None, trailer=b''):
    """entries_spec: list of dicts (name, addr, len, attr, index, pad, dcrc) in table order after app_area_head.
    files: {name: bytes} placed at their entry addr (area-relative). Returns plaintext area (32-aligned)."""
    end = max(e['addr'] + e['len'] for e in entries_spec if e['attr'] == 0x82)
    size = (end + 31) & ~31
    plain = bytearray(b'\xff' * size)
    rows = []
    for e in entries_spec:
        d = e.get('dcrc', 0xFFFF)
        if e['attr'] == 0x82:
            data = files[e['name']]; assert len(data) == e['len']
            plain[e['addr']:e['addr']+e['len']] = data; d = crc16(data)
        rows.append(Entry.build(e['name'], e['addr'], e['len'], e['attr'], e['index'], d, e.get('pad', b'\0\0'), e.get('tail')).raw)
    tab = b''.join(rows)
    plain[end:end+len(trailer)] = trailer[:size-end]
    plain[32:32+len(tab)] = tab
    head_crc = crc16(bytes(plain[32:end]))
    head = Entry.build('app_area_head', 0x2000120, end, 0x83, 255, head_crc, b'\0\0', head_tail).raw
    plain[0:32] = head
    return bytes(plain)
