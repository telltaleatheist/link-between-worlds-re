#!/usr/bin/env python3
"""Check a decrypted 3DS game dump and take code.bin out of it.

    python tools/dump_check.py GAME.3ds                       # verify and report
    python tools/dump_check.py GAME.cia --extract-code code.bin

Accepts a decrypted cartridge image (.3ds / .cci, "NCSD") or a decrypted .cia.
It reads the file only, checks every hash the format carries (exheader, ExeFS,
RomFS tree, and for a .cia the title metadata's content hashes), reports title,
region and version, and with --extract-code writes the decompressed code.bin.

It never decrypts anything and holds no keys. An encrypted dump is detected by
its content and refused: decrypt it on your own 3DS first (see the message).
Exit status: 0 all checks passed, 1 a check failed, 2 refused or unreadable.
"""
import argparse
import hashlib
import os
import struct
import sys

MU = 0x200  # media unit
REGIONS = {"E": "USA", "P": "Europe", "J": "Japan", "K": "Korea", "C": "China",
           "T": "Taiwan", "A": "Region free", "X": "Multi-region", "Y": "Multi-region",
           "W": "Multi-region", "D": "Germany", "F": "France", "S": "Spain",
           "I": "Italy", "H": "Netherlands", "R": "Russia", "U": "Australia"}
# A Link Between Worlds' releases: product code -> region (last letter as REGIONS), and the title ids known for them. The US id is
# our own dump's; the European one is the folder name another project's run of the European game wrote (docs/regions.md); the
# Japanese id is not known here, so a Japanese copy is recognized by its product code alone.
GAME_PRODUCTS = {"CTR-P-BZLE": "USA", "CTR-P-BZLP": "Europe", "CTR-P-BZLJ": "Japan"}
GAME_TITLES = {0x00040000000EC300: "USA", 0x00040000000EC400: "Europe"}


def identify_game(product, program_id):
    """(region or None, notes): the game's release from the product code and the program id. Either one is enough; when both
    name a release they must agree. A copy that is neither is not refused here (this tool reads any 3DS game)."""
    by_product = GAME_PRODUCTS.get(product)
    by_title = GAME_TITLES.get(program_id)
    notes = []
    if by_product and by_title and by_product != by_title:
        notes.append("the product code says %s but the program id says %s" % (by_product, by_title))
    if product.startswith("CTR-P-BZL") and not by_product:
        notes.append("a Link Between Worlds product code of a release this tool does not know (%s)" % product)
    return by_product or by_title, notes


ENCRYPTED_MSG = (
    "This dump is encrypted. This tool never decrypts and holds no keys: decrypt the "
    "dump on your own 3DS with GodMode9 (Game image options > Build > Decrypt), "
    "then run this again on the decrypted file."
)


class Refused(Exception):
    pass


def align(x, a):
    return (x + a - 1) // a * a


class Dump:
    def __init__(self, path):
        self.f = open(path, "rb")
        self.size = os.path.getsize(path)

    @classmethod
    def from_fileobj(cls, fileobj):
        d = cls.__new__(cls)
        d.f = fileobj
        fileobj.seek(0, 2)
        d.size = fileobj.tell()
        return d

    def read(self, off, n):
        self.f.seek(off)
        d = self.f.read(n)
        if len(d) != n:
            raise Refused("the file ends early (read %d bytes at offset %#x, got %d): "
                          "it is truncated" % (n, off, len(d)))
        return d


def blz_decompress(d):
    """The 3DS .code section's backward LZ ("BLZ"): the last 8 bytes describe it."""
    top, inc = struct.unpack("<II", d[-8:])
    hdr_len, enc_len = top >> 24, top & 0xFFFFFF
    out = bytearray(d) + bytearray(inc)
    src, stop, dst = len(d) - hdr_len, len(d) - enc_len, len(out)
    while src > stop:
        ctl = d[src - 1]
        src -= 1
        for _ in range(8):
            if src <= stop:
                break
            if ctl & 0x80:
                a, b = d[src - 1], d[src - 2]
                src -= 2
                seg = (a << 8) | b
                ln, disp = (seg >> 12) + 3, (seg & 0xFFF) + 3
                for _ in range(ln):
                    dst -= 1
                    out[dst] = out[dst + disp]
            else:
                dst -= 1
                src -= 1
                out[dst] = d[src]
            ctl = (ctl << 1) & 0xFF
    return bytes(out)


def sha256(d):
    return hashlib.sha256(d).digest()


def check_ncch(dump, base, label, results, info):
    """Verify one NCCH at file offset base. Returns the decompressed code.bin or None.

    Encrypted or not is decided by content, never by the NoCrypto flag: the NCCH header is
    never encrypted, so the hashes in it are trustworthy, and a section is plaintext when its
    own hash matches. Every present section failing means encrypted (or damaged): refused.
    Some matching and some not is damage: reported BAD, and the checks go on."""
    n = dump.read(base, 0x200)
    if n[0x100:0x104] != b"NCCH":
        raise Refused("%s: no NCCH header where one should be (NCCH headers are never "
                      "encrypted), so this is not a 3DS game image or the file is damaged" % label)
    product = n[0x150:0x160].rstrip(b"\0").decode(errors="replace")
    program_id = struct.unpack("<Q", n[0x118:0x120])[0]
    flags = n[0x188:0x190]
    print("%s: NCCH %s, program id %016X (NoCrypto flag %s: information only)"
          % (label, product, program_id, "set" if flags[7] & 4 else "clear"))
    info.setdefault("product", product)
    info.setdefault("program_id", program_id)

    mine = []  # this NCCH's section results
    exh = None
    if struct.unpack("<I", n[0x180:0x184])[0]:
        exh = dump.read(base + 0x200, 0x400)
        ok = sha256(exh) == n[0x160:0x180]
        mine.append((label + " exheader", ok))
        if ok:
            info.setdefault("name", exh[:8].rstrip(b"\0").decode(errors="replace"))
            # system control info, offset 0x0E: remaster version, a cartridge's title version
            info.setdefault("remaster", struct.unpack("<H", exh[0x0E:0x10])[0])
            # code set info: text, rodata and data (address, pages, size) at 0x10, 0x20, 0x30; bss size at 0x3C
            info.setdefault("layout", [(nm,) + struct.unpack("<III", exh[o:o + 12])
                                       for nm, o in (("text", 0x10), ("rodata", 0x20), ("data", 0x30))]
                            + [("bss", 0, 0, struct.unpack("<I", exh[0x3C:0x40])[0])])
        else:
            exh = None

    code = None
    eo, es, eh_len = [struct.unpack("<I", n[o:o + 4])[0] * MU for o in (0x1A0, 0x1A4, 0x1A8)]
    if es:
        ok = sha256(dump.read(base + eo, eh_len)) == n[0x1C0:0x1E0]
        mine.append((label + " ExeFS superblock", ok))
        if ok:  # the file table is only trusted when its hash matches
            eh = dump.read(base + eo, 0x200)
            for k in range(10):
                name, off, size = struct.unpack("<8sII", eh[k * 16:(k + 1) * 16])
                if not size:
                    continue
                data = dump.read(base + eo + 0x200 + off, size)
                name = name.rstrip(b"\0").decode(errors="replace")
                want = eh[0xC0 + (9 - k) * 0x20:0xC0 + (10 - k) * 0x20]
                mine.append(("%s ExeFS %s" % (label, name), sha256(data) == want))
                if name == ".code":
                    code = data
                elif name == "icon" and data[:4] == b"SMDH":
                    # English entry: short title 0x80 bytes, long title 0x100 bytes (UTF-16)
                    info.setdefault("title", data[8 + 0x200 + 0x80:8 + 0x200 + 0x180]
                                    .decode("utf-16le", errors="replace").rstrip("\0")
                                    .replace("\n", " - "))
    ro, rs, rh = [struct.unpack("<I", n[o:o + 4])[0] * MU for o in (0x1B0, 0x1B4, 0x1B8)]
    if rs:
        check_romfs(dump, base + ro, rs, rh, n[0x1E0:0x200], label, mine)

    if mine and not any(ok for _, ok in mine):
        raise Refused("%s (%s): none of its sections match their hashes, so the dump is "
                      "encrypted, or damaged. %s" % (label, product, ENCRYPTED_MSG))
    results.extend(mine)
    if code is not None and exh is not None:
        if exh[0xD] & 1:
            code = blz_decompress(code)
        return code
    return None


def check_romfs(dump, rfs, size, hash_region, want, label, results):
    iv = dump.read(rfs, 0x60)
    sb_ok = sha256(dump.read(rfs, hash_region)) == want
    results.append((label + " RomFS superblock", sb_ok and iv[:4] == b"IVFC"))
    if iv[:4] != b"IVFC" or not sb_ok:
        return
    master_size = struct.unpack("<I", iv[8:12])[0]
    lv = [struct.unpack("<QQI", iv[0x0C + k * 0x18:0x0C + k * 0x18 + 20]) for k in range(3)]
    bs = [1 << x[2] for x in lv]
    l3 = align(0x60 + master_size, bs[2])
    l1 = align(l3 + lv[2][1], bs[0])
    l2 = align(l1 + lv[0][1], bs[1])

    def level(hashes, off, sz, blk):
        ok = True
        dump.f.seek(rfs + off)
        for k in range((sz + blk - 1) // blk):
            b = dump.f.read(min(blk, sz - k * blk))
            b += bytes(blk - len(b))
            ok &= sha256(b) == hashes[k * 32:(k + 1) * 32]
        return ok

    results.append((label + " RomFS level 1", level(dump.read(rfs + 0x60, master_size), l1, lv[0][1], bs[0])))
    results.append((label + " RomFS level 2", level(dump.read(rfs + l1, lv[0][1]), l2, lv[1][1], bs[1])))
    results.append((label + " RomFS level 3 (all files)", level(dump.read(rfs + l2, lv[1][1]), l3, lv[2][1], bs[2])))


def check_ncsd(dump, results, info):
    h = dump.read(0, 0x200)
    media_id = struct.unpack("<Q", h[0x108:0x110])[0]
    print("Cartridge image (NCSD), media id %016X, %s bytes" % (media_id, format(dump.size, ",")))
    parts = [struct.unpack("<II", h[0x120 + i * 8:0x128 + i * 8]) for i in range(8)]
    end = max(o + s for o, s in parts) * MU
    complete = end <= dump.size
    print("Partitions end at %s: %s" % (format(end, ","), "complete" if complete else "TRUNCATED"))
    results.append(("image complete", complete))
    if not complete:
        raise Refused("the image is cut short; it cannot be checked")
    code = None
    for i, (o, s) in enumerate(parts):
        if s:
            c = check_ncch(dump, o * MU, "partition %d" % i, results, info)
            if i == 0:
                code = c
    if "remaster" in info:
        info["version"] = "remaster version %d (from the exheader)" % info["remaster"]
    else:
        info["version"] = "not determined (no verified exheader)"
    return code


def check_cia(dump, results, info):
    hsz, _typ, _ver, cert_sz, tik_sz, tmd_sz, meta_sz, content_sz = struct.unpack(
        "<IHHIIIIQ", dump.read(0, 0x20))
    print("CIA, %s bytes" % format(dump.size, ","))
    cert_off = align(hsz, 0x40)
    tik_off = align(cert_off + cert_sz, 0x40)
    tmd_off = align(tik_off + tik_sz, 0x40)
    con_off = align(tmd_off + tmd_sz, 0x40)
    results.append(("CIA complete", align(con_off + content_sz, 0x40) <= dump.size))
    tmd = dump.read(tmd_off, tmd_sz)
    sig = {0x10003: 0x200 + 0x3C, 0x10004: 0x100 + 0x3C, 0x10005: 0x3C + 0x40}.get(
        struct.unpack(">I", tmd[:4])[0])
    if sig is None:
        raise Refused("unknown TMD signature type")
    h = 4 + sig
    title_id = struct.unpack(">Q", tmd[h + 0x4C:h + 0x54])[0]
    tv = struct.unpack(">H", tmd[h + 0x9C:h + 0x9E])[0]
    count = struct.unpack(">H", tmd[h + 0x9E:h + 0xA0])[0]
    info["title_id"] = title_id
    info["version"] = "%d.%d.%d (raw %d)" % (tv >> 10, (tv >> 4) & 0x3F, tv & 0xF, tv)
    print("TMD: title id %016X, version %s, %d content(s)" % (title_id, info["version"], count))
    recs = h + 0xC4 + 64 * 0x24
    off = con_off
    main_off = None
    for k in range(count):
        r = tmd[recs + k * 0x30:recs + (k + 1) * 0x30]
        cid, idx, ctype, csz = struct.unpack(">IHHQ", r[:16])
        if idx == 0:
            main_ctype = ctype
        hh = hashlib.sha256()
        dump.f.seek(off)
        left = csz
        while left:
            b = dump.f.read(min(left, 1 << 24))
            if not b:
                raise Refused("the file ends early inside content %d" % idx)
            hh.update(b)
            left -= len(b)
        results.append(("content %d vs TMD" % idx, hh.digest() == r[16:48]))
        if idx == 0:
            main_off = off
        off = align(off + csz, 0x40)
    if main_off is None:
        raise Refused("the CIA has no main content (index 0)")
    if dump.read(main_off + 0x100, 4) != b"NCCH":
        # a CIA encrypts its content as a whole, so an encrypted one has no readable NCCH
        raise Refused("content 0 has no NCCH header" +
                      (": it is marked encrypted. " + ENCRYPTED_MSG if main_ctype & 1 else
                       ", so this is not a 3DS game or the file is damaged"))
    return check_ncch(dump, main_off, "content 0", results, info)


def main():
    ap = argparse.ArgumentParser(description="Check a decrypted 3DS dump and extract its code.bin.")
    ap.add_argument("dump", help="decrypted .3ds / .cci / .cia")
    ap.add_argument("--extract-code", metavar="PATH", help="write the decompressed code.bin here")
    ap.add_argument("--force", action="store_true", help="overwrite PATH if it exists")
    a = ap.parse_args()
    try:
        dump = Dump(a.dump)
        magic = dump.read(0x100, 4) if dump.size >= 0x104 else b""
        results, info = [], {}
        if magic == b"NCSD":
            code = check_ncsd(dump, results, info)
        elif dump.size >= 4 and struct.unpack("<I", dump.read(0, 4))[0] == 0x2020:
            code = check_cia(dump, results, info)
        else:
            raise Refused("this is not a decrypted .3ds/.cci/.cia that this tool can read. "
                          "If it is an encrypted dump: " + ENCRYPTED_MSG)
    except Refused as e:
        print("REFUSED: %s" % e, file=sys.stderr)
        return 2
    except OSError as e:
        print("cannot read %s: %s" % (a.dump, e), file=sys.stderr)
        return 2

    print()
    for name, ok in results:
        print("  %-34s %s" % (name, "OK" if ok else "BAD"))
    product = info.get("product", "?")
    region = REGIONS.get(product[-1:], "unknown")
    print()
    print("Title:   %s (%s)" % (info.get("title") or info.get("name", "?"), product))
    print("Region:  %s" % region)
    release, notes = identify_game(product, info.get("program_id"))
    if release:
        print("Game:    A Link Between Worlds, %s release" % release)
    for note in notes:
        print("Note:    %s" % note)
    print("Version: %s" % info.get("version", "?"))
    for nm, addr, pages, size in info.get("layout", []):
        print("Segment: %-6s %s%d bytes%s" % (nm, "address 0x%X, " % addr if addr else "",
                                              size, ", %d pages" % pages if pages else ""))
    ok = all(r for _, r in results)
    if code is not None:
        print("code.bin: %s bytes, SHA-1 %s" % (format(len(code), ","), hashlib.sha1(code).hexdigest()))
        if a.extract_code:
            if os.path.exists(a.extract_code) and not a.force:
                print("REFUSED: %s exists; use --force to overwrite" % a.extract_code, file=sys.stderr)
                return 2
            with open(a.extract_code, "wb") as o:
                o.write(code)
            print("wrote %s" % a.extract_code)
    else:
        print("code.bin: not found in this dump")
        ok = False
    print("ALL CHECKS PASSED" if ok else "SOME CHECKS FAILED")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
