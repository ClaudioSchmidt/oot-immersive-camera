"""File formats used by the head patcher (copy of oot-mod-compat/fmt.py, kept self-contained): zstd (with the game's dictionaries), SARC, MSBT, RESTBL."""
import struct, zlib
# zstd: the "zstandard" package when installed, else Python 3.14+'s own compression.zstd (zstandard has no wheel for
# every new Python; building it needs a C compiler)
try:
    import zstandard
except ImportError:
    zstandard = None
    try:
        from compression import zstd as _zstd
    except ImportError:
        _zstd = None


def zstd_available():
    return zstandard is not None or _zstd is not None


# ---------- zstd ----------
class Zs:
    def __init__(self, zsdic_pack_path):
        raw = open(zsdic_pack_path, 'rb').read()
        raw = zstandard.ZstdDecompressor().decompress(raw, max_output_size=1 << 26) if zstandard else _zstd.decompress(raw)
        self.dicts = {}
        for data in sarc_read(raw)[0].values():
            if zstandard:
                d = zstandard.ZstdCompressionDict(data)
                self.dicts[d.dict_id()] = d
            else:
                d = _zstd.ZstdDict(data)
                self.dicts[d.dict_id] = d

    def dict_id(self, data):
        return zstandard.get_frame_parameters(data).dict_id if zstandard else _zstd.get_frame_info(data).dictionary_id

    def dec(self, data):
        i = self.dict_id(data)
        if zstandard:
            z = zstandard.ZstdDecompressor(dict_data=self.dicts[i]) if i else zstandard.ZstdDecompressor()
            return z.decompress(data, max_output_size=1 << 28)
        return _zstd.decompress(data, zstd_dict=self.dicts[i] if i else None)

    def enc(self, data, dict_id):
        if zstandard:
            z = zstandard.ZstdCompressor(level=19, dict_data=self.dicts[dict_id]) if dict_id else zstandard.ZstdCompressor(level=19)
            return z.compress(data)
        return _zstd.compress(data, level=19, zstd_dict=self.dicts[dict_id] if dict_id else None)


# ---------- SARC ----------
def sarc_read(d):
    """-> (OrderedDict name->bytes, meta) ; meta keeps the hash multiplier and per-file alignment guess."""
    assert d[:4] == b'SARC', d[:4]
    doff = struct.unpack_from('<I', d, 0x0C)[0]
    n = struct.unpack_from('<H', d, 0x1A)[0]
    mult = struct.unpack_from('<I', d, 0x1C)[0]
    sfnt = 0x20 + n * 16
    assert d[sfnt:sfnt + 4] == b'SFNT'
    names = sfnt + 8
    files = {}
    for i in range(n):
        h, attr, s, e = struct.unpack_from('<IIII', d, 0x20 + i * 16)
        name = d[names + (attr & 0xFFFFFF) * 4:].split(b'\0')[0].decode()
        files[name] = d[doff + s:doff + e]
    return files, {'mult': mult, 'version': struct.unpack_from('<H', d, 0x10)[0]}


def _hash(name, mult):
    h = 0
    for c in name.encode():
        h = (h * mult + (c if c < 0x80 else c - 0x100)) & 0xFFFFFFFF
    return h


def sarc_write(files, meta, align=0x10):
    mult = meta['mult']
    items = sorted(files.items(), key=lambda kv: _hash(kv[0], mult))
    nametab = b''
    name_off = []
    for name, _ in items:
        name_off.append(len(nametab) // 4)
        b = name.encode() + b'\0'
        b += b'\0' * (-len(b) % 4)
        nametab += b
    n = len(items)
    sfat = struct.pack('<4sHHI', b'SFAT', 0xC, n, mult)
    data = b''
    for (name, blob), no in zip(items, name_off):
        data += b'\0' * (-len(data) % align)
        s = len(data)
        data += blob
        sfat += struct.pack('<IIII', _hash(name, mult), 0x01000000 | no, s, len(data))
    sfnt = struct.pack('<4sHH', b'SFNT', 8, 0) + nametab
    head_len = 0x14 + len(sfat) + len(sfnt)
    doff = head_len + (-head_len % 8)  # as the game's own archives
    out = bytearray()
    out += struct.pack('<4sHHIIHH', b'SARC', 0x14, 0xFEFF, 0, doff, meta['version'], 0)
    out += sfat + sfnt
    out += b'\0' * (doff - len(out))
    out += data
    struct.pack_into('<I', out, 8, len(out))
    return bytes(out)


# ---------- MSBT (LBL1 / ATR1 / TXT2, UTF-16LE) ----------
def msbt_read(d):
    assert d[:8] == b'MsgStdBn', d[:8]
    nsec = struct.unpack_from('<H', d, 0x0E)[0]
    pos = 0x20
    secs = []
    for _ in range(nsec):
        magic = d[pos:pos + 4]
        size = struct.unpack_from('<I', d, pos + 4)[0]
        secs.append((magic, d[pos + 0x10:pos + 0x10 + size]))
        pos += 0x10 + size
        pos += -pos % 0x10
    m = {'header': d[:0x20], 'sections': secs}
    sd = dict(secs)
    # labels
    lb = sd[b'LBL1']
    nb = struct.unpack_from('<I', lb, 0)[0]
    labels = {}
    for i in range(nb):
        cnt, off = struct.unpack_from('<II', lb, 4 + i * 8)
        p = off
        for _ in range(cnt):
            ln = lb[p]
            name = lb[p + 1:p + 1 + ln].decode()
            idx = struct.unpack_from('<I', lb, p + 1 + ln)[0]
            labels[name] = idx
            p += 1 + ln + 4
    m['nbuckets'] = nb
    tx = sd[b'TXT2']
    nt = struct.unpack_from('<I', tx, 0)[0]
    offs = [struct.unpack_from('<I', tx, 4 + i * 4)[0] for i in range(nt)] + [len(tx)]
    m['texts'] = [tx[offs[i]:offs[i + 1]] for i in range(nt)]
    if b'ATR1' in sd:
        a = sd[b'ATR1']
        na, asz = struct.unpack_from('<II', a, 0)
        m['atr_size'] = asz
        m['atr'] = [a[8 + i * asz:8 + (i + 1) * asz] for i in range(na)]
        m['atr_tail'] = a[8 + na * asz:]
    m['labels'] = labels
    return m


def _lbl_hash(name, nb):
    h = 0
    for c in name.encode():
        h = (h * 0x492 + c) & 0xFFFFFFFF
    return h % nb


def msbt_write(m):
    nb = m['nbuckets']
    buckets = [[] for _ in range(nb)]
    for name, idx in m['labels'].items():
        buckets[_lbl_hash(name, nb)].append((name, idx))
    head = struct.pack('<I', nb)
    body = b''
    base = 4 + nb * 8
    for b in buckets:
        head += struct.pack('<II', len(b), base + len(body))
        for name, idx in b:
            body += bytes([len(name)]) + name.encode() + struct.pack('<I', idx)
    lbl = head + body
    nt = len(m['texts'])
    txt = struct.pack('<I', nt)
    off = 4 + nt * 4
    for t in m['texts']:
        txt += struct.pack('<I', off)
        off += len(t)
    txt += b''.join(m['texts'])
    new = {b'LBL1': lbl, b'TXT2': txt}
    if 'atr' in m:
        new[b'ATR1'] = struct.pack('<II', len(m['atr']), m['atr_size']) + b''.join(m['atr']) + m['atr_tail']
    out = bytearray(m['header'])
    for magic, data in m['sections']:
        data = new.get(magic, data)
        out += magic + struct.pack('<I', len(data)) + b'\0' * 8 + data
        out += b'\xAB' * (-len(out) % 0x10)
    struct.pack_into('<I', out, 0x12, len(out))
    return bytes(out)


def msbt_entries(m):
    """label -> (text bytes, attribute bytes or None)"""
    return {k: (m['texts'][i], m['atr'][i] if 'atr' in m else None) for k, i in m['labels'].items()}


# ---------- RESTBL ----------
def rstb_read(d):
    assert d[:6] == b'RESTBL'
    ver, strsz, ncrc, nname = struct.unpack_from('<IIII', d, 6)
    pos = 0x16
    crc = {}
    for _ in range(ncrc):
        h, s = struct.unpack_from('<II', d, pos); crc[h] = s; pos += 8
    names = {}
    for _ in range(nname):
        n = d[pos:pos + strsz].split(b'\0')[0].decode(); s = struct.unpack_from('<I', d, pos + strsz)[0]
        names[n] = s; pos += strsz + 4
    return {'ver': ver, 'strsz': strsz, 'crc': crc, 'names': names}


def rstb_write(t):
    out = bytearray(b'RESTBL' + struct.pack('<IIII', t['ver'], t['strsz'], len(t['crc']), len(t['names'])))
    for h in sorted(t['crc']):
        out += struct.pack('<II', h, t['crc'][h])
    for n in sorted(t['names']):
        out += n.encode().ljust(t['strsz'], b'\0') + struct.pack('<I', t['names'][n])
    return bytes(out)


def rstb_get(t, path):
    return t['names'][path] if path in t['names'] else t['crc'].get(zlib.crc32(path.encode()))


def rstb_set(t, path, size):
    if path in t['names']:
        t['names'][path] = size
    else:
        t['crc'][zlib.crc32(path.encode())] = size
