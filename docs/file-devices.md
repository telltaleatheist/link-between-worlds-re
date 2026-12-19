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
- Its other slots (open, close, read, size, +0x2C to +0x48) are not ported. Nothing reached so far calls them.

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

## The RomFS on a PC

nn::fs is not ported. Its seven calls go to `src/game/sdk/rom_fs.h` (`albw::RomFileSystem`). The platform answers
them from the player's dump (`src/platform/fs/rom_host.cpp` over the RomFS reader, docs/romfs.md). docs/fixes.md
lists the codes it gives back. A write mode is refused, since the RomFS is read-only, so no file ever has unflushed
writes. The console's own codes for these cases are not checked. Each is chosen on the side of the device's tests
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
