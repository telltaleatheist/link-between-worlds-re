# The file devices: how the game reads its files

The game reads a file through sead's file devices (src/game/sead/file_device.h). A load names a path (`World/...`,
relative) and either a device or none. With none, the file-device manager picks one by the path's drive
(docs/native-objects.md, "The factory loader"). The resource root gives its loads the **'any' device**, which asks
the devices it holds in turn. The game gives it one: the **"ctr" device**, which reads the cartridge's RomFS through
nn::fs.

## The 'any' device (vtable `0x006F5160`)

- **Its device search** (`0x0057DE78`) goes through its list of devices (+0x50 count, +0x58 pointers). For each, it
  asks whether the device is available (`0x0057D224`: its access byte +0x4C, then its slot +0x24) and whether it has
  the file (`0x00489CE0`, the device's slot +0x4C). It keeps the first device that has the file at +0x5C and gives it
  back, or null when none has it.
- **Its check** (`0x0048C590`, slot +0x4C) answers "there" when the search finds a device.
- **Its read** (`0x0048C5C0`, slot +0x28) gives the file to the device the search found, through that device's
  slot +0x28. It gives null when none has the file.
- **An open file's slots.** Its open (`0x0048C5EC`, slot +0x2C) hands the handle to the device the search found, and
  keeps that device in the handle's own bytes. Its close (`0x0048A07C`, +0x30), read (`0x0048C630`, +0x34) and size
  (`0x00489CA0`, +0x48) go to it. A handle with no device there faults; ours stops (FIX (A)). Only the read in pieces
  uses them (docs/world-frame.md, "The next stage"), and the game never asks for that.
- It is available (`0x0057DDE0`, +0x24) when one of its devices is, and a handle is its own (`0x0057DE24`, +0x20) when
  it is one of theirs. The main device's slots are ported ("The boot archives" below): each asks its "ctr" device.

## A device's read (`0x00489D04`, the base's slot +0x28)

The base, main and "ctr" devices share this read. It works on a file handle on its stack (vtable `0x006F4EA8`:
+0x10 the device, +0x14 the device that opened it, +0x18 0x20 bytes of the device's own, +0x38 the piece size):

1. A buffer given with a size of 0 gives null.
2. With no access (+0x4C), null. Otherwise the file is opened read-only (slot +0x2C). Then its size is taken
   (slot +0x48). A size of 0 gives null.
3. With no buffer, a block is taken from the argument's heap. Its size is the file's, rounded up to 32. Its
   alignment is the argument's, at least 32 either way: a negative alignment stays negative, so the block comes from
   the heap's end. A buffer smaller than the file gives null.
4. The read (`0x00489F74`) goes in pieces of the handle's +0x38 (the argument's +0x28), or all at once when that is
   0. A piece that comes back short ends it. A piece that fails gives null, and a block the read made goes back to
   its heap (`0x0058FA08`).
5. The file is closed (slot +0x30). The size read, the rounded size and whether the block is the read's own go into
   the argument.

The handle's destructor (`0x0048A218`) closes a file still open through the device that opened it, when that device
allows access and the handle is still its own (slot +0x20).

## The "ctr" device (vtables `0x006F7140`, `0x006F53F0`)

Its archive is `rom` (slot +0x70, `0x0057E1C0`). Every path it gives nn::fs is `rom:/<path>` in UTF-16 (at most 255
units). The C library's wide formatting builds it (`0x004994FC`, `L"%s:/%s"`).

- **Available** (`0x0057FA9C`): the archive's root folder opens.
- **Has the file** (`0x00499974`): the path is first opened as a folder. When that works, or fails as "not found"
  (module 0x11, descriptions 100 to 179), the answer is no and the check succeeds. On any other failure (a file is
  not a folder), the path is opened as a file for reading and closed again. If it opened, the answer is yes.
  Otherwise the answer is no and the check itself fails.
- **Open** (`0x00499C60`): the check first; a check that fails gives null. sead's modes 1 and 3 are nn::fs's write
  and create (6), 2 is read and write (3), and 0 and 4 and up are read (1). Mode 3 gives null when the file is
  already there. The device keeps sead's
  mode in the handle (+0x34), after the nn::fs file (+0x20, its position at +0x24 and size at +0x2C).
- **Size** (`0x0049991C` over `0x0056137C`): nn::fs's size, kept in the stream (0 when it fails).
- **Read** (`0x00499D80`): refused for modes 1 and 3. Otherwise nn::fs's read at the stream's position. The result
  is kept at +0x50. The count is given back only when the read did not fail.
- **Close** (`0x00499DF8`): modes 1 and 2 flush first, and a flush that fails makes the close fail. Then the file
  is closed.

## The boot archives (ALBW-186)

The start-up's boot records (`ResourceRoot::makeBootRecord`, `0x001E06D0`, docs/native-objects.md) are SARC archives
packed with Yaz0: the region's `RegionBoot.szs` (record 0) holds the default shader, `Shader/nwh3d_DefaultShader.bch`,
that the render manager loads first (docs/render-task.md). The chain, all in `src/game/sead/archive_res.*`,
`src/game/sead/szs_decompressor.cpp` and `src/game/app/resource_root.*`:

1. **The record's factory** (`0x006894D0`, slot +0x1C of the archive factory) makes the record: 0x138 bytes from
   the given heap (the current heap when none), built by `0x0025C060`. The record is a disposer, then sead's
   `SharcArchiveRes` (+0x10), its name (`FixedSafeString<128>` at +0x60), its slot byte (+0xE0, 7) and number
   (+0xE1, -1), and an **"arc" device** over the archive (+0xE4, its pointer at +0x134). Its destructor
   (`0x0025C204`) clears the root's table entry for its number when that entry is still this record.
2. **The loader** (`0x0049A690`, the factory's slot +0x14) is the plain loader (`0x0049A778`) with the file read
   and unpacked by the decompressor instead of the device's read. A resource that has its bytes already (+0x14) is
   left alone.
3. **The SZS decompressor** (`0x00492D98`) opens the file read-only through the argument's device (the
   file-device manager's when none, `0x0048E59C`) and reads its first work buffer (0x50000 bytes, the root's). A
   file that fits is unpacked at once (`0x00115E38`, the Yaz0 leaf); a larger one piece by piece through the
   stream decoder (`0x004929F0`) as the work buffer is read again. The output is the argument's buffer or a block
   of the unpacked size rounded up to 32 from the argument's second heap (the current heap when none), aligned as
   the argument says, else as the header's third word, else as the resource's kind (0x80 for an archive), at least
   32. The file is closed through the device that opened it. A read that gives nothing before the end counts as the
   end (`0x004931B0`): the archive is taken with the header's size, its rest as the heap's memory was.
4. **The stream decoder** (`0x004929F0`) keeps every half-read item in its context between pieces: the 16-byte
   header ("Yaz0", the size big-endian), then groups of eight items under a flag byte. A copy longer than what is
   left fails (-2), or with a forced size is cut to the low 16 bits of what is left; a copy always copies at least
   one byte. Done with more than 0x20 bytes left over is an error (-1).
5. **The archive** (`0x00489A6C`, `prepareArchive_` `0x00493408`): "SARC", header size 0x14, byte-order mark
   0xFEFF, "SFAT" of size 0x0C with at most 0x3FFF entries (hash key at +0x08), "SFNT" of size 8. A name is found
   (`0x004935EC`) by a binary search of the entries' hashes (each character signed, plus the hash times the key);
   names that share a hash are numbered in the attribute's top byte, and the run of them is searched by comparing
   the name at the attribute's low 24 bits (in words). `getFileFastImpl` (`0x00493584`) and `getFileImpl`
   (`0x004933C4`) give an entry's bytes and length.
6. **The "arc" device** (vtable slots `0x00494374` load, `0x004943FC` open, `0x0049448C` read, `0x004942DC` size,
   `0x00494310` has the file; close always succeeds) reads straight out of the archive's bytes. The base helpers it
   reaches are ported with it: `FileDevice::tryOpen` (`0x00489F28`), `tryClose` (`0x0048A08C`), `tryGetFileSize`
   (`0x00489CB0`), the handle's read (`0x0048A1AC`), the device's destructor (`0x0048A134`, which unmounts through
   `0x0048E620`), and the main device's slots, which forward to its "ctr" device.

What stops the start-up now is the default shader's set-up (`0x003FC8DC`, not ported), after the shader's bytes
are found in the region's archive, read, placed and prepared (docs/bch.md). Two original faults are kept as guarded stops (`albw::originalFaults`): an
archive with no SFAT or no entries asked for a name, and a name offset or run that leaves the archive
(docs/fixes.md).

### Tests

`startup_archive` (tests/differential/test_boot_archive.py, ops in tests/objects/startup_archive.py and
tests/objects/archive_ops.cpp) makes boot records from real archives of the player's dump (`Demo10.szs`,
`CaveDark4.szs`, `IndoorDark15.szs`, which streams in two reads) and compares the record, its archive and its
device's answers byte for byte; it builds SARC archives and Yaz0 streams by hand for the header checks, the hash
runs and the stream decoder's every state, cut into pieces at every point. `startup_boot` makes records 2 and 4
through the whole load, and `startup_render_setup` makes record 0 and runs the render task's prepare up to
`0x003FC8DC`. What no case reaches is listed in each test's waivers with its reason.

## The RomFS on a PC

nn::fs is not ported. Its seven calls go to `src/game/sdk/rom_fs.h` (`albw::RomFileSystem`). The platform answers
them from the player's dump (`src/platform/fs/rom_host.cpp` over the RomFS reader, docs/romfs.md). docs/fixes.md
lists the codes it gives back. A write mode is refused, since the RomFS is read-only, so no file ever has unflushed
writes. The original panics when it closes one that has (`0x003C7ACC`, `0x00499E40`: `0x0010C1B8` ends in a Break), and
ours stops there by name. The console's own codes for these cases are not checked. Each is chosen on the side of the device's tests
that the case needs: failed or not, and "not found" or not.

## Tests

`startup_file_devices` (tests/differential/test_resource_load.py) calls each device function on both sides after
main and the run, over real files of the player's dump (`ALBW_DUMP`). It covers files, folders, missing paths,
paths past 255 units, every sead mode, reads in pieces, short reads, and reads into a buffer given or into a block
made. nn::fs is answered from the same dump on both sides: by `tests/objects/startup_romfs.py` (an independent RomFS
reader, `romfs_reader.py`) for the original, and by `RomHost` for ours. Every call, path and answer is compared.
Queued answers cover what a real file cannot give: a size of 0, failures, a write mode that opens. The original's
locale conversion (`0x00301084`) needs the C library's start-up, which the tests do not run. It is answered as the
"C" locale answers an ASCII byte. `startup_resource_load` and `startup_render_setup` now read through these devices
too.
