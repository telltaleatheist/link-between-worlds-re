# The RomFS reader

`src/platform/fs/romfs.*` serves the game's files straight from the player's own decrypted dump. Nothing is extracted: a
read goes to the dump file, which stays open, and no game file is copied to disk. Not called by the game yet (wiring the
`fs` boundary functions to it is the next story). The setup kit has already checked the dump's hashes, so none are
checked per read.

    albw_fs::RomFs fs;
    if (!fs.open(path_utf8)) { /* fs.error() says why */ }
    auto f = fs.open_file("/World/Byaml/xxx.byaml");   // nullptr when it is not a file
    f->size(); f->seek(pos); f->read(buf, n); f->read_at(offset, buf, n);
    fs.list("/World", &entries);  fs.for_each_file(...);  fs.file_count(); fs.total_size();
    fs.read_level3(offset, buf, n);   // the raw bytes the console's SDK parses itself

## What it opens

| input | how it is found |
|---|---|
| a cartridge image (`.3ds`, `.cci`, NCSD) | the first partition, at the offset in the header (partition table at 0x120, in 0x200-byte units) |
| a `.cia` | the main content (index 0) in the title metadata's content list; an encrypted one is refused |
| a bare `.cxi` (NCCH) | the file itself |

Then the NCCH's RomFS (offset at 0x1B0, size at 0x1B4, in units), its IVFC wrapper (magic `IVFC`, version 0x10000), and
level 3 (placed after the master hash, aligned to its block size; the layout is the one `tools/dump_check.py` uses). Level
3 holds the header (0x28 bytes), the directory and file hash tables (not used: the path index replaces them), the directory
and file metadata tables, and the file data. The directory entry is 0x18 bytes plus its UTF-16 name (parent, sibling, first
child directory, first file, next in hash bucket, name length); the file entry is 0x20 bytes plus the name (parent,
sibling, data offset and size as 64-bit numbers, next in hash bucket, name length). `0xFFFFFFFF` means none.

## Every number is hostile

Each is checked with wrap-safe 64-bit arithmetic (`off <= limit && len <= limit - off`, never `off + len`), and a bad dump
gives a message in `error()` and an object that holds nothing:

- the partition, NCCH, RomFS and level-3 sizes must each fit inside their container and the file; the block size is 512
  bytes to 16 MiB; a CIA's section sizes and content sizes must not wrap;
- every table is inside level 3, the file data starts inside it, and each file's offset and size lie inside the data;
- every entry offset is 4-aligned and inside its table; each entry may be reached **once** (a chain that loops, or two
  chains that share an entry, is refused); a child's parent field must name the directory it was found under; nesting is
  limited to 256 folders and a path to 4,096 bytes; a metadata table is limited to 256 MiB;
- a name must be valid UTF-16 (no stray surrogate, even byte length), non-empty (the root's is empty), at most 510 units,
  and hold no NUL, control character or `/`; `.` and `..` are refused; two entries with one name in a folder are refused.

Entries nothing points to are ignored. Reads clamp to the file; a read past the end returns 0.

## Names

UTF-16 in the image, UTF-8 in our API. Lookups are **exact and case-sensitive**, as on the 3DS (the SDK compares names
itself; whether the game ever relies on case is not checked). Components are split on `/`; a leading `/` is optional; empty
components are skipped; `.` and `..` are never found. In the reference dump (counts only, run locally, not committed) no two
file paths differ only by letter case, so case-insensitivity would not change which file a path finds there.

## Checked locally (read-only, counts only)

`fs_tests local_dump` with `ALBW_DUMP` set to the reference dump: 1,342 files, 28 directories, 699,019,199 bytes of files,
the longest path 75 bytes, the deepest file 3 folders down; the first, middle and last file read correctly at both ends.
The dump is only read; no file content is printed or kept. The registered tests build every image from nothing, so they hold
no game bytes.
