# The RomFS reader

`src/platform/fs/romfs.*` serves the game's files straight from the player's own decrypted dump. Nothing is extracted: a
read goes to the dump file, which stays open, and no game file is copied to disk. The game reaches it through sead's
"ctr" file device (docs/file-devices.md, `src/platform/fs/rom_host.cpp`).

The dump itself is read by the **setup kit's 3DS reader** (`rekit::ds::Dump`, `extern/re-setup-kit`, a git submodule pinned to one commit of the
kit's main; `rekit/ds_dump.h` there says what it reads). It opens a `.3ds`/`.cci` cartridge image, a `.cia` or a bare `.cxi`, decides by the hashes in
the NCCH header whether it is decrypted (it never decrypts and holds no keys), and lists the ExeFS files and the RomFS files with their sizes. This class
is only the index over that list: paths, directories, handles and the file reads (one at a time, behind a lock, since the kit's reader seeks inside one
stream). The format work (NCSD, CIA, NCCH, IVFC, the level-3 tables and every range check on a hostile number) is the kit's, with the kit's own tests.

    albw_fs::RomFs fs;
    if (!fs.open(path_utf8)) { /* fs.error() says why */ }
    auto f = fs.open_file("/World/Byaml/xxx.byaml");   // nullptr when it is not a file
    f->size(); f->seek(pos); f->read(buf, n); f->read_at(offset, buf, n);
    fs.list("/World", &entries);  fs.for_each_file(...);  fs.file_count(); fs.total_size();
    fs.info();   // the kit's Info: product, region, version, title

What differs from the reader this replaced (checked on the reference dump, 2026-12-17: the same 1,342 files and 28 directories, every file's size and
SHA-1 identical, the whole dump read in the same 3.4 seconds):

- A directory exists when a file lies under it. The kit lists files only, so an empty directory is not seen (the reference dump has none).
- A file with an unsafe name (a `/`, a control character, `.` or `..`, a bad parent or a place outside the RomFS) is left out and the rest opens; the
  old reader refused the whole dump. Entries are read in file-table order, so a folder lists its files in that order.
- A message for a bad image is the kit's.

## Names

UTF-16 in the image, UTF-8 in our API. Lookups are **exact and case-sensitive**, as on the 3DS (the SDK compares names
itself; whether the game ever relies on case is not checked). Components are split on `/`; a leading `/` is optional; empty
components are skipped; `.` and `..` are never found. In the reference dump (counts only, run locally, not committed) no two
file paths differ only by letter case, so case-insensitivity would not change which file a path finds there.

## Checked locally (read-only, counts only)

A comparison program (not in the repo) read every file of the reference dump through the old reader and the kit-backed one: the same 1,342 files and
28 directories, and the same size and SHA-1 for every file. The dump is only read; no file content is printed or kept. The registered tests build every
image from nothing, so they hold no game bytes; their images carry the NCCH hashes the kit's reader checks.
