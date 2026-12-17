"""Rename and localize the symbols of a COFF object file, in place, with no tool beyond Python.

The upstream tests make each compiled source's own function and its calls into `albw_up_<address>` and every other symbol it
defines local (tests/upstream/upstream_run.py). On Linux and macOS llvm-objcopy does that (`--keep-global-symbol`,
`--redefine-sym`); for COFF it refuses both ("option is not supported for COFF"), and Windows has no other object tool the
tests may rely on. So for a COFF object this does the same two things by editing the symbol table:

  * `redefine` {old name: new name}: a symbol, defined or only referred to, gets its new name (the name goes in the string
    table; relocations point at symbol numbers, which do not change);
  * `keep` {names}: every other external symbol that this object defines becomes a static one (storage class 3), so the
    sources' own `f`, helpers and constants cannot collide when the objects are linked into one library.

Names in `keep` are the ones the object has before the renaming, as with objcopy.
"""
import struct

IMAGE_SYM_CLASS_EXTERNAL = 2
IMAGE_SYM_CLASS_STATIC = 3
SYMBOL_SIZE = 18


def _parse(data):
    machine, nsec, _stamp, symptr, nsym = struct.unpack_from('<HHIII', data, 0)
    if machine not in (0x8664, 0x14c, 0xaa64):
        raise ValueError('not a COFF object (machine 0x%x)' % machine)
    return symptr, nsym


def _name(data, off, strtab):
    raw = bytes(data[off:off + 8])
    if raw[:4] == b'\0\0\0\0':
        at = struct.unpack_from('<I', raw, 4)[0]
        end = strtab.index(b'\0', at)
        return strtab[at:end].decode()
    return raw.split(b'\0', 1)[0].decode()


def symbols(path):
    """[(name, storage class, section number)] of the object's symbols (auxiliary records skipped)."""
    data = bytearray(open(path, 'rb').read())
    symptr, nsym = _parse(data)
    stroff = symptr + nsym * SYMBOL_SIZE
    strtab = bytes(data[stroff:])
    out = []
    i = 0
    while i < nsym:
        off = symptr + i * SYMBOL_SIZE
        out.append((_name(data, off, strtab), data[off + 16], struct.unpack_from('<h', data, off + 12)[0]))
        i += 1 + data[off + 17]
    return out


def rewrite(path, keep, redefine):
    data = bytearray(open(path, 'rb').read())
    symptr, nsym = _parse(data)
    stroff = symptr + nsym * SYMBOL_SIZE
    strtab = bytearray(data[stroff:]) if stroff < len(data) else bytearray(struct.pack('<I', 4))
    i = 0
    while i < nsym:
        off = symptr + i * SYMBOL_SIZE
        name = _name(data, off, bytes(strtab))
        section, cls, aux = struct.unpack_from('<h', data, off + 12)[0], data[off + 16], data[off + 17]
        if cls == IMAGE_SYM_CLASS_EXTERNAL and section > 0 and name not in keep:
            data[off + 16] = IMAGE_SYM_CLASS_STATIC
        new = redefine.get(name)
        if new is not None:
            raw = new.encode()
            if len(raw) <= 8:
                data[off:off + 8] = raw.ljust(8, b'\0')
            else:
                data[off:off + 8] = struct.pack('<II', 0, len(strtab))
                strtab += raw + b'\0'
        i += 1 + aux
    struct.pack_into('<I', strtab, 0, len(strtab))
    open(path, 'wb').write(bytes(data[:stroff]) + bytes(strtab))
