# Saves

What the game does with its save archive (read from code.bin, USA), how the Save thread's work is ported
(`src/game/app/save_thread.cpp`), and how `src/platform/fs/game_save_fs` answers its file calls over
`src/platform/fs/save_store`, which keeps the same files safe on a PC.

## What the game does (evidence: code.bin)

### The archives it opens

The SDK's file layer opens an archive with one IPC wrapper, `0x003C9764` (`nn_fs_OpenArchive` in albw-native's names; command
word `0x080C00C2`), which has three callers. They pass the archive's id as the third argument:

| caller | archive id | what it is |
|---|---|---|
| `0x003C95F8`, called from `0x003C7BAC` (the save module's open, `0x0025C4CC` and `0x0025C5D8`) | **4** | the game's save data |
| `0x003C9544`, called from `0x003C7E50`, from `0x003CDED0` (a function that names the string `$coin`) | **7** | shared extra data (the console's, with the Play Coin file; docs/platform-replacements.md) |
| `0x003C7EEC` (callers `0x003D2410`, `0x00563F64`) | **3** | the game's own executable archive, read only: it reads the 12-byte path `icon`, 0x36C0 bytes (the size of the console's title icon) |

So the only archive the game writes with its own save logic is the save data. Nothing opens extra data (id 6 or the ids of
the per-title kind) or the SD card (a search for the other callers of the wrapper: none). Whether the Play Coin code writes to
the shared extra data (`003CDED0`, `003CE6EC`): **not checked**; the coin file is served by our own layer anyway (decision #802).

### The mount and the files

- The save archive is mounted under the name **`data:`** (the string at `0x006F8994`, reached through the pointer at
  `0x00711DF0`). Every path is built with the SDK's string formatter (`0x004994B0`) from the formats `%s/Save_%d.bin` (at
  `0x0025C904`, `0x0025CD9C`, `0x0025D314`) and `%s/%s` (at `0x0025C920` and others, with the name `SaveCommon.bin` at
  `0x006F95A2`, reached through the pointer at `0x00712560`).
- The archive holds **four files in one folder** (the root): `data:/SaveCommon.bin` and `data:/Save_0.bin`, `Save_1.bin`,
  `Save_2.bin` (three slots; both loops stop at 3: `0x0025CE74`, `0x0025D2CC`). The format call says the same: `0x003C7C84`
  passes 1 directory and 4 files.
- Sizes (the constants in the save module, `0x0025C280` to `0x0025D2F0`, and the creator `0x006522F4`):
  - `SaveCommon.bin`: **0x200** bytes (512). A CRC-32 of the first 0x1FC bytes is stored at +0x1FC, and the first word must be
    4 (`0x0025CBA8` to `0x0025CBC8`).
  - `Save_N.bin`: **0x1604** bytes (5,636), made once at full size (`0x006522F4`: `0x3C89CC`, a create-file call with that
    size). Three parts, each ending in its own CRC-32: bytes 0 to 0xDFC (CRC at **0xDFC**), 0xE00 to 0x13FC (CRC at **0x13FC**),
    0x1400 to 0x15FC (CRC at **0x15FC**). The last 4 bytes (0x1600 to 0x1603) are in no part; what they hold: **not checked**.
  - The CRC is the usual CRC-32 (polynomial 0xEDB88320, start and end inverted), `0x004A143C`, with its table at `0x0079D790`.
- The format of the archive (`0x003C7C84`, command `0x084C0242`, `nn_fs_FormatSaveData`): block size 0x200, 1 directory, 4
  files, the bucket counts from `0x003E30DC`, **duplicate data on**. (Duplicated data is the console's own way of keeping a
  save safe: a file is written aside and swapped in on commit.)

### How it loads (state 3, `0x0025C9CC`)

1. Reads `SaveCommon.bin` (0x200 bytes) and checks CRC and version. A mismatch sends the module to state 4 (below).
2. For each of the three slots reads `Save_N.bin` whole (0x1604 bytes, `0x003C9C94`) into the game's memory (a slot is 0x1604
   bytes apart: `0x25CCF4`). The first part's CRC is checked: a mismatch sends the module to state 4. The second part's CRC
   failing is repaired in memory (`0x00256810` makes it empty), the third's failing zeroes it (`0x001164F4`): neither is an
   error (`0x0025CDE0` to `0x0025CE48`).
3. Success: the module's state goes back to idle.

### How it writes

- **State 5, one slot (`0x0025C5FC`).** Opens `Save_N.bin` as a file stream (`0x003C7D28`, the flag 0 meaning open an
  existing file; if that fails the file is made with `0x006522F4`). It then **seeks and writes pieces of the fixed-size file**,
  by which of three dirty bits are set (the slot's flag word, `r5`): bit 0 writes 0xE00 bytes at offset 0, bit 1 writes 0x600
  at 0xE00, bit 2 writes 0x200 at 0x1400; all three together write the whole 0x1604 bytes in one call, and the first two write
  0x1400 in one call (`0x0025C8A8`, `0x0025C8D0`). After pieces the stream is flushed (`0x003C8BA4`); a write in one call is
  flushed by itself and skips that flush. Then **`SaveCommon.bin` is rewritten whole**
  (0x200 bytes at offset 0, its CRC recomputed, written with flush: `0x0025C82C` to `0x0025C868`). Then the commit.
- **State 6, the common file alone (`0x0025C32C`).** Writes `SaveCommon.bin` whole (0x200 at 0, flushed) and commits.
- **State 4, a new save (`0x0025CF08`).** Makes `SaveCommon.bin` (0x200) and the three slot files with `0x006522F4`, then commits.
  **If a file is already there** (failure code with module 0x11 and description 0xB4 to 0xC7) it **deletes it
  (`0x003C8A48`) and creates it again** (`0x0025D0B8` to `0x0025D1C4`, `0x00652414` to `0x0065253C`). This is also where the
  game goes when a load check fails: a file that fails its CRC is replaced by a fresh save, the other slots with it. **The game
  itself overwrites a bad save without asking.** The store puts the bad one aside before the game reaches that point, and keeps
  the good ones when it does.
- **A close with a write not flushed panics.** Bit 0 of a file's handle marks one: a write without its flush sets it, a
  flushed write clears it (`0x003C9E08`, `0x003C9E0C`), and so does the flush (`0x003C8BA8`). Every close the states make
  tests it and calls `0x0010C1B8`, which ends in a Break and halts the game. **No state gets there:** only a slot's pieces
  are written without the flush, and the flush at `0x0025C7C8` comes before their close; every other write is flushed, and
  the load writes nothing. Ours stops the program at the same places (docs/fixes.md). **Such a stop costs no save.** The load
  has written nothing. The new save's closes and state 5's come before the commit, so what the folder had stays as it was, and
  the next open removes the files staged since. State 6's close comes after its commit (`0x0025C414`, then `0x0025C42C`), so
  the save it made is already in place.
- **Commit: yes, after every save.** `0x0025C92C` calls `0x003C7C28`, which calls `nn_fs_ControlArchive` (`0x003C98E4`, command
  word `0x080D0144`) on the open save archive with **action 0** (the stack argument at `0x003C7C64` to `0x003C7C70`; 0 is the
  console's "commit save data"). It is called from `0x0025C948` only, in the end of a save `0x0025C92C`, which ends states
  4, 5 and 6 (a format is not committed). A failing commit is tolerated when the code is module 0x11 with description 0x64 to
  0xB3, and otherwise goes to the fatal-error function `0x0010AC24` (`0x0025C960` to `0x0025C990`).
- **Opening and formatting (`0x0025C4BC`).** Opens the archive (`0x003C7BAC`); a failure with module 0x11 and description 0x154 to
  0x18F is taken as "not formatted": it formats (`0x003C7C84` with 4, 1, 1) and opens again. Other failures are fatal. This is
  the call the platform notes meant by "retry after formatting" (docs/platform-replacements.md). **On a PC only the player's
  own "delete all save data" formats** (docs/first-scene.md), and it keeps every old file ("The format", below).

### The Save thread's states, as ported (`src/game/app/save_thread.cpp`, ALBW-162)

The thread "Save" (`0x0025D488`, priority 0x12) runs its work `0x0025C280` in a loop that never waits for messages: the work
picks its state from +0xB0, and the thread waits after its work only when +0x8F is set (the game thread's calc, `0x0025D5C8`).
So a state that ends without setting +0x8F runs the next state at once: a load that fails goes straight on to a new save, a
mount that succeeds straight on to the load.

| state | function | what it does | where it goes |
|---|---|---|---|
| 0 | | nothing (so do 7 and up, which nothing sets) | |
| 1 | in `0x0025C280` (`0x0025C2B4`) | formats the archive (4 files, 1 directory, duplicated data) | 2 when the format succeeds, else 1 again; either way the StreetPass box is emptied (`0x00152220`, docs/streetpass.md, section 7) |
| 2 | `0x0025C4BC` | mounts `data:`; descriptions 0x154 to 0x18F: formats and mounts again | 3; 2 again if the second mount fails; fatal for any other failure, or a format that fails |
| 3 | `0x0025C9CC` | the load above | 0 and waits (`+0x9C0` of the save data 6); 4 when a file cannot be opened or read whole, or fails a check |
| 4 | `0x0025CF08` | the new save above (`0x0029386C` in memory first; `+0x9BA` set before, `+0x9B8` after) | through the end of a save; a create failing with 0x186 to 0x18F sets 1 (and `+0x9C0` 5), which a good commit then sets to 0 |
| 5 | `0x0025C5FC` | the slot at `+0x9BC` written by its dirty bits (the word at `+0x4DD8 + 4 * slot`; bits 0 to 2, never cleared here), its data taken from the slot `+0x14` points to; then the common file, with the slot's index at +4 unless `+0x9C4` | through the end of a save; with no bit set, only the end |
| 6 | `0x0025C32C` | the common file written | through the end of a save |

- **The end of a save** (`0x0025C92C`): the commit; success sets the state to 0, a tolerated failure keeps it (so the same
  state runs again once the thread is resumed); then `+0x9C0` of the save data is 6 after a new save and 0xA after states 5
  and 6, the thread leaves the busy array (`0x002DF44C`) and +0x8F is set, so it waits.
- **The requests** (`0x0025D3D8` 1, `0x0025D328` 2, `0x0025D430` 3, `0x0025D380` 5, `0x0025C464` 6): `0x004C4110` calls
  all five, by the save data's status word (docs/first-scene.md): at `0x004C4164`, `0x004C4180`, `0x004C4198`, `0x004C41C0` and
  `0x004C41DC`, in that order. A scan of the binary for branches to them finds no other. When the state is 0, the
  state is set and a thread waiting after its work is resumed (slot +0x44) and put in the busy array (`0x002DF504`); the
  answer is 1, or 0 when the thread was busy.
- **The results the states test**, all of the file system's module 0x11, by description: 0x64 to 0xB3 (not found and the like:
  a create taken as done, a commit tolerated), 0xB4 to 0xC7 (already exists: deleted and made again), 0x154 to 0x167 and 0x168
  to 0x185 (not formatted, bad format: format at the mount), 0x186 to 0x18F (format at the mount; at a create, state 1), 0xE6 to
  0x153 and everything else (fatal at the mount and the commit; ignored elsewhere). The test `startup_save_thread` drives each
  range and the values on each side of it.
- **Quirks kept:** the load asks for 0x1604 bytes into the 0x200-byte common part (docs/fixes.md); it writes each part's
  computed CRC over the stored one before comparing them; a second open of a slot after making it, and every write's result,
  are not looked at, so a slot that cannot be opened is written through a handle of 0; the common file's open in state 5 is
  not looked at either.

### The status (`SaveData::open` and `step`, ALBW-299)

The save data's +0x9C0 says what is to be done with the files, and nothing else tells the scenes.

- **Opened** (`0x004C36DC`), from the first scene's enter. The first time it keeps the Save thread and asks the archive for
  its description: status 3 (open) when it is the game's own, else 2 (format). Any later time it asks for a load
  (status 4) when +0x9BA is set and nothing runs, and sets each slot's byte at +0x1600.
- **Each frame** (`0x004C4110`): 2, 3, 4, 7 and 8 ask the thread (the table is in docs/first-scene.md) and go to 5, or 9 for the two
  writes, once it takes the request; while it is busy they stay. 6 and 10 are the thread's answers, and go to 1.
- FIX (A): with no thread, and at 10 with a current slot past the third, ours stops where the original goes through null or
  past the slots.

`startup_save_open` compares both, with a good save, none, and each file damaged, and sets by hand the statuses no start
reaches.

### How the console's save archive behaves (from the above, and what we assume)

The game writes, flushes and commits after every save; it never reads back a file it has just written without committing first
(not checked beyond the module above). The console's save archive with duplicated data shows a file's old content to readers
until the commit; **that this is exactly what the console does is from the SDK's documented behaviour (the archive's commit, "ControlArchive")
and the game's own habit of committing; not checked on the console itself.** The store gives readers the last committed
state, which is the behaviour the game relies on.

## What a slot holds (evidence: code.bin; reader: `src/platform/system/save_progress`)

A slot is a `Save_N.bin`, 0x1604 bytes, held in memory from `[0x00711DE8] + 0x9CC` with a stride of 0x1604 (`0x00293800` copies a slot to another by its
three parts). The first part (0 to 0xDFB) is the game's player data; its CRC is at 0xDFC. A new game fills it in `0x001DF478`, which is the best map of it:

| offset | size | what | where it comes from |
|---|---|---|---|
| 0x00 | 8 | two words, set to 8 and 0 at a new game: a room's kind and number, which the file select shows behind it (docs/stages.md); what else reads them not checked | `0x001DF4E4`, `0x0029CFE0` |
| 0x0C | up to 0x33 | the place it was saved in, as the name of its message: "file/label" | the file select shows it, `0x0045E150`; `0x00320BF8` writes the one for Link's house |
| 0x40 to 0xBF | 0x80 | the flag-bit array: flag id to bit number by the table at `0x00120B44`, test is `word[bit >> 5] & (1 << (bit & 31))` | cleared by `0x00110490` at `0x001DF56C`; which flag is which not checked |
| 0xC0 to 0x25F | 0x1A0 | **the player block**, below | `0x001DF4A0` clears it, the loader `0x002554A0` reads it into the live state |
| 0x260 | 2 | a random 16-bit value (or the argument) written at a new game | `0x001DF500`; what reads it not checked |
| 0x360 + 0xF0 = 0x450 | 20 | the item screen's order: bytes 0 to 19 at a new game | `0x001DF540`; the Items page has 20 slots |
| 0x560 to 0xD5F | 32 x 0x40 | cleared at a new game | `0x001DF574`; meaning not checked |
| 0xD60 to 0xD7F, 0xD80 to 0xDDF | 0x20, 0x60 | cleared at a new game; the player's name is at 0xD60, 16-bit characters; byte 0xD76 is not 0 for a file in the hard mode | `0x001DF590`, `0x0045E51C`, `0x0045DF2C` (it picks the message `T_FileNumber_Hard_00`) |
| 0xDE0 to 0xDF7 | 6 words | cleared at a new game | `0x001DF484`; meaning not checked |
| 0xDFC | 4 | CRC-32 of 0 to 0xDFB | `0x001DF5A8` to `0x001DF5B4` |

**The player block** (`block = slot + 0xC0`; offsets from the block):

| offset | what | evidence |
|---|---|---|
| +0 | current life, in quarter hearts (12 at a new game) | `0x001DF4B8`; the file select shows it (`0x0047F9CC`) |
| +1 | **maximum life in quarter hearts** (12 at a new game, so 3 hearts); the file select counts `byte >> 2` hearts, up to 20 | `0x001DF4BC`, `0x0047F9CC` |
| +3 to +7 | five bytes, each below 14: the bottles' contents (item ids; `0x00255A18` turns a 0x0B into 0x0D; which is which: not checked) | `0x002554D4` to `0x00255510`, each reset to 0 when 14 or more |
| **+8 to +0x34** | **45 item bytes, one per item id 0 to 44**. 0 is not owned. The loader keeps a value below 6 and resets any other to 0; item 31 must be 2 to 5 (2 at a new game, `0x001DF4C8`) | `0x002554AC` to `0x002554C4` (the copy), `0x002555AC` to `0x002555CC` (the check), `0x002556E8` (item 31) |
| +0x27 | item 31's byte (the new-game value 2) | `0x001DF4C8` |
| +0x88 to +0xA7, +0xA8 to +0xC7 | two 0x20-byte tables, each byte kept only if 16 or less (the bottle and item sub-states: not checked) | `0x00255544`, `0x0025556C`, the check at `0x00255680` |
| +0xC8, +0xC9, +0xCA | the equipped item slots (X, Y and a third), signed, -1 for none, below 0x18 | `0x001DF4CC`, `0x001DBCD8` |
| +0xCB to +0xD1 | five counters at +0xCB, +0xCC, +0xCD, +0xD0, +0xD1 (the first three at most 99, the last two at most 100: the live bytes at 0xF9 to 0xFD that the shop and bomb code add to and spend, `0x00255C00`, `0x00255CD8`) | `0x00255508` to `0x00255528`, `0x00255618` to `0x00255650` |
| **+0xCE** | **rupees, a 16-bit value, at most 9999**; anything above resets to 0 | `0x00255500`, `0x0025560C`; the add `0x00255AC4` clamps at 0x270F and puts the excess in a second counter |
| +0xD2, +0xD4, +0xD8 | a 16-bit value and two 32-bit values (the live +0x102, +0x104, +0x108; the latter two at most 99,999): a running total and the excess of rupees above the wallet | `0x00255530` to `0x00255548`, `0x00255B1C` |

What the reader takes (`progress_from_block`): max hearts = `block[1] >> 2` held to 3 to 20; each of the 12 battle items (ids 1 to 9, 15, 16, 17 of
the table at `0x00694E87`, which we take to be the item bytes' ids) from `block[8 + id]`: 0 and 6 or more none, 1 and 2 level 1, 3 to 5 level 2; **sword** from
item 0 and **armor** from item 31, `value - 2` held to 0 to 2.

Why those: `0x00537B38` returns the sword's level from item 0 (2, 3, 4, 5 give 0 to 3, anything else 4: none), and the debug "everything" fill `0x00255DE8`
sets item 0 to 3 and the rest to 2. Item 31 is the only item whose loader range starts at 2 and is 2 at a new game; that it is the clothes is confirmed by the file select, which
gives its byte (0xE7 of the slot) to the animation of the group `G_Clothes_00`. It gives item 0's (0xC8) to `G_Sword_00` and item 1's
(0xC9) to `G_Shield_00`: item 1 is the shield (docs/file-select.md, "What the top screen shows of a file").

**The flag array (ALBW-81; read from code, not checked against a real save).** Flag ids are small numbers the game's code passes as constants or reads
from its data tables. `0x00120B44` turns an id into a bit number through a table of 16-bit values that begins at `0x0069BC52` (1,017 different values from 0
to 1,016, so 1,017 of the array's 1,024 bits; the id 0 maps to bit 0, which the setter treats as "no flag"). The bit is then `word[bit >> 5] & (1 << (bit & 31))`
in the array at slot + 0x40 (the live copy of the array is at +0x48 of the save object). Three routines work on it:
- `0x00584B94` (object, id): is the flag set (0 or 1). 179 call sites in 95 functions found by scanning for the call.
- `0x004CDF40` (object, id, value): sets or clears it; id 0 does nothing. 29 call sites.
- `0x004CDF88` (object, first id, last id): is any flag between the two bit numbers set (the two ids are put in order first).
The ids passed by constant are few and scattered (examples: 0xFA, 0xFB, 0xD2, 0x174, 0x1A4, 0x2C8 and 0x2CC in the room music chooser `0x005382AC` (docs/sound.md); 0x3B6 and 0x255
in the dialog handler `0x0028E480`; `0x0025E3B0` builds a 128-byte mask in which every bit up to the one for id 0x2DA is set, the bit for 0xFA is cleared, the
bits for 0x381 and 0x3E9 are carried over from the save, and two more come from a table at `0x006A4BA4`, then copies it to another object: purpose not checked);
most are loaded from tables, so the map from an id to what it
means (a heart piece, a rescued Maiamai, a dungeon cleared, Lorule opened) cannot be read off the call sites. **Not traced: which id is which.** What is
established is only what the code names: the game's own table of what a chest or pickup gives (`GetItem.byaml` in the player's copy) lists `HeartPiece`,
`HeartContainer`, `Kinsta` (the Maiamai), `ClothesBlue` and `ClothesRed`, in a numbering that is not shown to be the item bytes' numbering.
- **Heart pieces:** the maximum life byte is in quarter hearts, so pieces towards the next heart are most likely its low two bits (`max_life & 3`); not checked
  (the code that adds one was not found).
- **Armor as item 31:** still our reading. The only names the code gives are the layout parts `G_Clothes_00` and `L_Clothes_00` on the Gear page and the pickups
  `ClothesBlue` and `ClothesRed`; no named getter reads the item byte.

**Not found or not checked:**
- Maiamai rescued, the main quest's stage (Hyrule or Lorule, which dungeons are done), and the challenges done: not traced (see the flag array above for what was
  and was not found; heart pieces are a reading only). Each lives in the flag array or one of the blocks above; the reader leaves `challenges_done` at 0 and does not look at the quest.
- Which battle item id is which item (names), and what an item byte's 1 means (rented in the shop or a lower level): our two-level reading is for matching only.
- That the Shadow Link record's items use the same ids as the item bytes: not checked.
- **Nothing here was checked against a real cartridge save.** It is a raw flash image, not a plain `Save_N.bin`: no slot in it passes the CRC at any offset, so it
  is wrapped (the cartridge's save container). Reading it would need the console's keys, which we never use; a `Save_0.bin` extracted by the player's own tools
  would do. So every field above is read from code, with no check against a real slot.

## What the store does (`src/platform/fs/save_store`)

One store is one archive: a folder (the caller gives it, under `Folders::saves`, e.g. `saves/data`). The game's four files are
four files in it with the game's own names. The module knows nothing of the folder's place: every test and run gives one, so
nothing can write to a real folder by accident.

- **Writes are staged.** `create(name, size)` and `write(name, offset, bytes)` go to a temporary file in the same folder,
  `.<name>.tmp<process>_<number>`, created **exclusively** (it fails if anything is at that name and the store tries the next
  number; it never opens an existing file). A first write to an existing file starts the temporary file as a copy of it.
  Nothing a reader sees changes until `commit()`.
- **Commit, in order** (each step is a numbered hook for the tests):
  1. every temporary file is flushed and synced (`fsync`, `F_FULLFSYNC` on macOS, `FlushFileBuffers` on Windows);
  2. **what the commit deletes or makes anew is kept** (below), and the folder is synced;
  3. a **journal** `.commit-journal` is written to a temporary file (the list of files with each temporary file's size and CRC, and its
     own CRC), synced, and renamed into place. **This rename decides the commit.** Before it, the old state stands; after it, the
     new state will win even if the process dies;
  4. for each file: the old file is copied to `<name>.bak` (a temporary file, synced, renamed over the old backup: **one
     backup is kept**), then the temporary file replaces the old one (**`rename` on POSIX; `MoveFileExW` with replace and
     write-through on Windows, retried briefly when a scanner holds the target**). A removed file is moved to its backup;
  5. the folder is synced and the journal is removed.
- **A new save costs no old one** (FIX (B), docs/fixes.md). The game makes a new save by deleting each file and making it
  again, and the one backup lasts only until the next save of that file. So before a commit that deletes a file, or makes one
  with `create()`, is decided, the file's backup and the file itself are each copied to **`<name>.old<N>`** (the first free
  number, the backup first, so the older has the lower number): a temporary file, synced, renamed into place. They are never
  overwritten, never deleted and never read back, and each is logged. A commit that only writes into files that are there
  keeps nothing more than its backup.
  - A missing file's backup is kept the same way when the file is made: the game is not offered it (a missing file is a fresh
    game), and the saves after would write over it.
  - A file that fails its check is kept like any other: the load stops at the first bad file, so another one can still be
    under its own name, and its backup may be the good one. Nothing is judged.
  - What is already kept is not copied again. "The same" is the same bytes, or, for two sound slots, the same but for the
    random id a new game draws (+0x260), the CRC over it and the last 4 bytes, which are in no part
    (`game_save_files_same`). So a blank slot is kept once, however often the save is made new.
  - A copy that can't be made (a full or read-only folder, a file that can't be read) fails the commit like any step before
    the journal: rolled back, reported, the old files in place. To the game that is a failed commit, which is fatal.
  - A crash after a copy and before the journal leaves the old save with a copy beside it, which the next run finds and does
    not make again. After the journal every copy is on disk, so finishing the commit has nothing to keep.
- **A crash at any step** leaves the old state or the new one, the same for every file of the commit (the journal covers the
  gap between the first file replaced and the last). The next `open()` finishes a decided commit (it checks each
  temporary file against the journal's size and CRC first, and leaves the commit undone, journal set aside as
  `.commit-journal.bad`, if one does not match), removes temporary files nobody decided, and logs both.
- **Reads** see the last committed state (`read()` returns the bytes). **A missing file is a fresh game** (`NotFound`, not
  an error). With a check set (`set_validator`; `game_save_file_ok` has the game's own checks above) a file that fails is
  **moved aside as `<name>.bad<N>`** (never deleted, never overwritten: the number goes up), the event is logged, and the
  backup is offered if it passes (`from_backup`), put back in place as a copy so the next run finds it. If the backup is bad or
  missing the answer is `Corrupt` and the next read is a fresh game; the bad bytes are still in the `.bad` file.
- **Failures are reported, nothing is lost.** A folder that refuses writes is `ReadOnly`, a full disk `NoSpace`, anything else
  `IoError`. A failure before the journal is in place rolls the commit back (the old state stands, the temporary files are
  removed); a failure after it leaves the journal, and the next read or commit finishes the job first.
- Names are plain: no path separators, colons or other characters Windows refuses, nothing starting with a dot, 100 bytes at
  most, and nothing that looks like one of the store's own files (`.bak`, `.bad<N>`, `.old<N>`).
- Paths are UTF-8 on every system (the Windows code converts to UTF-16 for each call; long paths get the `\\?\` prefix).
  Tests use a folder name with accents, CJK, an emoji and spaces.

### What is not covered

- **A power cut on a real drive.** The sync calls are made and are the right ones, but whether a given drive or file system
  honors them is not something a test here can show: **not checked**. The simulated crash stops the store at each step; one test also
  kills a real writer process at random moments (POSIX only).
- **Two processes using one folder at once** are not locked against each other: **not checked** (the game runs once).
- **The Windows code** (`MoveFileExW` with replace and write-through; `ReplaceFileW` was not used) were run on the PC by the same
  tests as the Mac's, minus the kill test and the read-only-folder test.
- **How the save is laid out inside the data** (what the slot's fields mean) is the game's, and is not read here.

## What the program sets up (`src/app/player_files`)

Before the game's code runs, `albw_native` chooses the folder (docs/folders.md: the command line, then the environment,
then the player's own), opens the save folders and gives the game its three services: the save data (`GameSaveFs`), the
Play Coin library (`GameCoins`) and the StreetPass service (`StreetPassService`).

| file | when it is made |
|---|---|
| `saves/data/SaveCommon.bin`, `Save_0.bin` to `Save_2.bin` | by the game's own save module |
| `saves/PlayCoins.bin` | at the first start, with a new player's coins |
| `saves/StreetPass.bin` | when the first Shadow Link arrives |

Beside each the store keeps what is described above (`.bak`, `.bad<N>`, `.old<N>`); while it writes there are also its
temporary files and journal. The coins and the mailbox share one store, over `saves`; the game's files have their own, over
`saves/data`, which the game's mount opens.

- **When the folder can't be used** (it can't be made, it refuses writes, the disk is full) the program says so and which
  folder it is, and ends with 1 before the window opens. It finds out by staging a file in each folder and dropping it. The
  messages are in `shared/strings.csv` (`startup.*`). They go to the terminal only: no dialog is shown. A `--write-dir` with
  no folder after it is refused too, so it never falls through to the player's own folder.
- **What is in memory only:** the time toward the next Play Coin. A coin earned or spent, and every change of the mailbox,
  is written at once. When the player quits (SDL's quit event: Ctrl-C, or a window closed once there is one),
  `PlayerFiles::flush` writes the rest and the program ends with 0; when that fails it says so and ends with 1.
- **At a stop** (a function not ported yet and the other deliberate stops) nothing is flushed: what is lost is the time
  toward the next coin since the last write, less than one coin's worth, and what the game itself had not saved.
- **A damaged file:** `PlayCoins.bin` and `StreetPass.bin` are checked at the start: set aside as `.bad<N>`, and the backup
  used, or a new player's coins and an empty mailbox. The game's four files are not looked at until the game reads them.

`playerfiles_*` (tests/app/player_files_tests.cpp) runs this over an empty folder, good files and damaged ones, and over
folders that can't be used.

## The game's file calls on a PC (`src/platform/fs/game_save_fs`)

The Save thread's file calls and the first scene's (`src/game/sdk/save_fs.h`) are answered over the store (FIX (A), docs/fixes.md, with
every address): the archive is the store's folder and a path is `data:/<name>`; the mount opens the store; the format
empties the archive, below; creates, writes and deletes are staged and made by the store's commit; reads see the last commit through the
game's own checks (a bad file set aside, its backup read when it passes, else not found). A new save over good files (state
4) keeps each of them first, as above; the game's calls and their answers are the same as without it. A failed commit is a media error,
which the game treats as fatal, and the files stay as the last commit had them. The result codes are in `save_fs.h`
(`fs_result`), each in the range the states test for that case.

### The format

The format is the player's hidden "delete all save data" (docs/first-scene.md). It deletes the game's four files in one
commit of its own, so the store keeps each file and its backup as `<name>.old<N>` first, damaged ones too, and nothing else in
the folder is touched. The load after it finds no file and makes a new save, as on the console. What was written and not
committed goes too.

**The StreetPass mailbox goes with it**, as on the console: after the format, succeeded or not, the Save thread empties the
mailbox, and the store keeps `StreetPass.bin` and its backup as `StreetPass.bin.old<N>` in the mailbox's folder
(docs/streetpass.md, section 7). This is a commit of its own, after the format's: a crash between the two leaves an empty
save and the mailbox as it was.

- **A crash** before that commit's journal leaves the old save, which the next run loads; after it, the next run finishes the
  deletion and makes the new save. Every old file is kept either way.
- **A format that fails** (a full or read-only folder) gives a media error and loses nothing: every file stays under its own
  name, or, past the journal, the next try finishes the deletion. The Save thread asks again at once, as on the console, for
  as long as it fails: with room again it goes on.
- **A deleted file is also its new file's backup** until the next save of it. So if the new save's own write fails, or a blank
  file is damaged before then, the next load has the old file back for that one (the store's read, above).

**Nothing else formats.** The game would, asking nobody, in three cases, and no answer of ours is one of them
(`gamefs_no_format`):

| what the game formats for | what ours answers |
|---|---|
| the archive's description (`0x003C7DEC`, asked by `0x004C36DC`) failing, or not 4 files, 1 directory and duplicate data | always those values, whatever the folder's state (`GameSaveFs::describe`) |
| a mount failing with description 0x154 to 0x18F (`0x0025C4BC`) | a media error (240) for every failure, which is fatal |
| a create failing with 0x186 to 0x18F (`0x0025CF08`, `0x006522F4`) | not found, already exists, not enough space or a media error: 120, 190, 205 or 240 |

## Tests

`startup_save_thread` (tests/differential/test_startup.py) runs the Save thread's work on both sides, its file calls
answered by an archive of the tests' own (tests/objects/save_fs_script.py and .h) and compared in order with their
arguments, and every byte of the save data compared after each step. `tests/fs/game_save_fs_tests.cpp`, registered by
`tests/differential/test_game_save_fs.py`, tests the platform's answers: `gamefs_codes` (each answer and the range the states
test for it), `gamefs_save` (a save made and read back as the states do it, a damaged slot set aside and its backup read),
`gamefs_failed_commit` (a save failing at each step of its staging and commit, three ways: the previous save reads back
whole). Six more run the Save thread's own states (`save_thread.cpp`) over it, with made-up saves, and look for every old
file byte for byte after the new save and after two or more saves in every slot: `gamefs_wipe_damaged` (each file damaged with no good
backup, after one save and after two; the calls the game made and their answers), `gamefs_wipe_missing` (each file missing),
`gamefs_delete_all` (the format request over good, played, damaged and missing files, what the game sees of it, and again and
again; a new save over good files: blank files don't pile up), `gamefs_delete_crash` (a crash and a full disk at each step from
the format to the new save, and a disk that stays full), `gamefs_no_format` (every failure of the store at the mount and the
creates, and the description: none makes the game format; the runs of the other tests check it too),
`gamefs_wipe_crash` (a crash and a full disk at each step of the new save, and a real read-only folder on POSIX).

`tests/fs/save_store_tests.cpp`, registered by `tests/differential/test_save_store.py` (the program takes its scratch folder from
`ALBW_WRITE_DIR` and refuses to run without one):

| test | what it shows |
|---|---|
| `store_basic` | write, commit, read back; the folder with a non-ASCII name; a piece written into a fixed-size file; reads see the committed state; the backup is the previous version and only one is kept; growth; rollback; remove; bad names |
| `store_crash` | for every step of a three-file commit, a crash there, then a new store: old or new, the same for every file, nothing stray, the next commit works; the same with "disk full", "read-only" and "I/O error" at each step (reported, nothing lost, the store usable) |
| `store_exclusive` | files already at the temporary names are never opened or changed |
| `store_recovery` | stray temporaries removed; a damaged journal set aside; a journal that does not match its files left undone; a decided commit finished by the next read; two stores in turn |
| `store_corrupt` | the game's checks; a damaged file set aside with its bytes kept, numbered; the backup offered and put back; no good backup: `Corrupt`, then a fresh game; no check set: bytes as they are |
| `store_keep` | a file made anew or deleted, and its backup, kept under numbered names; a name in use not written over; nothing copied twice; ordinary commits keep nothing; no caller reaches a kept file; no copy, no commit; which slots count as the same |
| `store_readonly` | a real read-only folder is reported and nothing is lost (POSIX) |
| `store_kill` | a real writer process killed 60 times at random moments (POSIX): every time both files are one whole version |
