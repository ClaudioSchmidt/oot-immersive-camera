"""Typed BYML v7 (little endian) read / write, as far as the game's small .bgyml files need it.

Values: dict -> Dict (python dict, key order kept), list -> list, str -> str, and tagged scalars as tuples
('bool', b) / ('int', i) / ('uint', u) / ('float', raw u32 bits) / ('null', 0), so a write reproduces the bytes.
write(read(x)) == x is checked by head_split.py before any edit (layout: header, keys, strings, then containers
depth first, identical containers stored once, as the game's files are).
"""
import struct

SCALAR = {0xD0: 'bool', 0xD1: 'int', 0xD2: 'float', 0xD3: 'uint', 0xFF: 'null'}
TAG = {v: k for k, v in SCALAR.items()}


class BymlError(Exception):
    pass


def read(d):
    if d[:2] != b'YB':
        raise BymlError('not little-endian BYML')
    ver = struct.unpack_from('<H', d, 2)[0]
    u32 = lambda o: struct.unpack_from('<I', d, o)[0]

    def strtab(o):
        if not o:
            return []
        if d[o] != 0xC2:
            raise BymlError('string table')
        n = u32(o) >> 8
        return [d[o + u32(o + 4 + 4 * i):d.index(b'\0', o + u32(o + 4 + 4 * i))].decode() for i in range(n)]
    keys, strs = strtab(u32(4)), strtab(u32(8))

    def val(t, v):
        if t == 0xA0:
            return strs[v]
        if t in (0xC0, 0xC1):
            return node(v)
        if t in SCALAR:
            return (SCALAR[t], v)
        raise BymlError(f'value type {t:#x} not supported')

    def node(o):
        t, n = d[o], u32(o) >> 8
        if t == 0xC0:
            ts = d[o + 4:o + 4 + n]
            vo = o + 4 + ((n + 3) & ~3)
            return [val(ts[i], u32(vo + 4 * i)) for i in range(n)]
        if t == 0xC1:
            r = {}
            for i in range(n):
                e = o + 4 + 8 * i
                r[keys[u32(e) & 0xffffff]] = val(d[e + 3], u32(e + 4))
            return r
        raise BymlError(f'node type {t:#x} not supported')
    return ver, node(u32(12)) if u32(12) else None


def _collect(v, keys, strs):
    if isinstance(v, dict):
        for k, x in v.items():
            keys.add(k)
            _collect(x, keys, strs)
    elif isinstance(v, list):
        for x in v:
            _collect(x, keys, strs)
    elif isinstance(v, str):
        strs.add(v)


def _strtab(items):
    items = sorted(items, key=lambda s: s.encode())
    n = len(items)
    out = bytearray(struct.pack('<I', 0xC2 | n << 8))
    offs, body = [], bytearray()
    base = 4 + 4 * (n + 1)
    for s in items:
        offs.append(base + len(body))
        body += s.encode() + b'\0'
    offs.append(base + len(body))
    out += b''.join(struct.pack('<I', x) for x in offs) + body
    out += b'\0' * (-len(out) % 4)
    return out, {s: i for i, s in enumerate(items)}


def _key(v):
    if isinstance(v, dict):
        return ('d', tuple((k, _key(x)) for k, x in v.items()))
    if isinstance(v, list):
        return ('a', tuple(_key(x) for x in v))
    return ('s', v) if isinstance(v, str) else v


def write(ver, root):
    keys, strs = set(), set()
    _collect(root, keys, strs)
    kt, ki = _strtab(keys) if keys else (b'', {})
    st, si = _strtab(strs) if strs else (b'', {})
    out = bytearray(16)
    ko = len(out) if keys else 0
    out += kt
    so = len(out) if strs else 0
    out += st
    memo = {}

    def tv(v):
        if isinstance(v, dict):
            return 0xC1
        if isinstance(v, list):
            return 0xC0
        if isinstance(v, str):
            return 0xA0
        return TAG[v[0]]

    def node(v):
        k = _key(v)
        if k in memo:
            return memo[k]
        o = len(out)
        memo[k] = o
        items = list(v.items()) if isinstance(v, dict) else list(enumerate(v))
        n = len(items)
        out.extend(struct.pack('<I', tv(v) | n << 8))
        if isinstance(v, dict):
            slots = []
            for name, x in items:
                out.extend(struct.pack('<I', ki[name] | tv(x) << 24))
                slots.append(len(out))
                out.extend(b'\0' * 4)
        else:
            out.extend(bytes(tv(x) for _, x in items))
            out.extend(b'\0' * (-len(out) % 4))
            slots = []
            for _ in items:
                slots.append(len(out))
                out.extend(b'\0' * 4)
        for s, (_, x) in zip(slots, items):
            if isinstance(x, (dict, list)):
                p = node(x)
            elif isinstance(x, str):
                p = si[x]
            else:
                p = x[1]
            struct.pack_into('<I', out, s, p)
        return o
    root_o = node(root)
    struct.pack_into('<2sHIII', out, 0, b'YB', ver, ko, so, root_o)
    return bytes(out)
