# Saves

What the game does with its save archive (read from code.bin, USA), and how `src/platform/fs/save_store` keeps the same
files safe on a PC. The store is not called by the game yet; wiring the game's file calls to it is a later story (the
system services, docs/platform-replacements.md, "Files").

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
  0x1400 in one call (`0x0025C8A8`, `0x0025C8D0`). The stream is flushed (`0x003C8BA4`). Then **`SaveCommon.bin` is rewritten whole**
  (0x200 bytes at offset 0, its CRC recomputed, written with flush: `0x0025C82C` to `0x0025C868`). Then the commit.
- **State 6, the common file alone (`0x0025C32C`).** Writes `SaveCommon.bin` whole (0x200 at 0, flushed) and commits.
- **State 4, a new save (`0x0025CF08`).** Makes `SaveCommon.bin` (0x200) and the three slot files with `0x006522F4`, then commits.
  **If a file is already there** (failure code with module 0x11 and description 0xB4 to 0xC7) it **deletes it
  (`0x003C8A48`) and creates it again** (`0x0025D0B8` to `0x0025D1C4`, `0x00652414` to `0x0065253C`). This is also where the
  game goes when a load check fails: a file that fails its CRC is replaced by a fresh save, the other slots with it. **The game
  itself overwrites a bad save without asking.** The store has to put it aside before the game reaches that point.
- **Commit: yes, after every save.** `0x0025C92C` calls `0x003C7C28`, which calls `nn_fs_ControlArchive` (`0x003C98E4`, command
  word `0x080D0144`) on the open save archive with **action 0** (the stack argument at `0x003C7C64` to `0x003C7C70`; 0 is the
  console's "commit save data"). It is called from `0x0025C948` only, at the end of states 4, 5 and 6 and after a format. A
  failing commit is tolerated when the code is module 0x11 with description 0x64 to 0xB3, and otherwise goes to the fatal-error
  function `0x0010AC24` (`0x0025C960` to `0x0025C990`).
- **Opening and formatting (`0x0025C4BC`).** Opens the archive (`0x003C7BAC`); a failure with module 0x11 and description 0x154 to
  0x18F is taken as "not formatted": it formats (`0x003C7C84` with 4, 1, 1) and opens again. Other failures are fatal. This is
  the call the platform notes meant by "retry after formatting" (docs/platform-replacements.md). **A PC folder is never
  formatted by us over saves that exist** (decision in the playbook, section 2; the store only ever creates what is missing).

### How the console's save archive behaves (from the above, and what we assume)

The game writes, flushes and commits after every save; it never reads back a file it has just written without committing first
(not checked beyond the module above). The console's save archive with duplicated data shows a file's old content to readers
until the commit; **that this is exactly what the console does is from the SDK's documented behaviour (the archive's commit, "ControlArchive")
and the game's own habit of committing; not checked on the console itself.** The store gives readers the last committed
state, which is the behaviour the game relies on.

## What the store does (`src/platform/fs/save_store`)

One store is one archive: a folder (the caller gives it, under `Folders::saves`, e.g. `saves/data`). The game's four files are
four files in it with the game's own names. The module knows nothing of the folder's place: every test and run gives one, so
nothing can write to a real folder by accident.

- **Writes are staged.** `create(name, size)` and `write(name, offset, bytes)` go to a temporary file in the same folder,
  `.<name>.tmp<process>_<number>`, created **exclusively** (it fails if anything is at that name and the store tries the next
  number; it never opens an existing file). A first write to an existing file starts the temporary file as a copy of it.
  Nothing a reader sees changes until `commit()`.
- **Commit, in order** (each step is a numbered hook for the tests):
  1. every temporary file is flushed and synced (`fsync`, `F_FULLFSYNC` on macOS, `FlushFileBuffers` on Windows) and the folder is
     synced;
  2. a **journal** `.commit-journal` is written to a temporary file (the list of files with each temporary file's size and CRC, and its
     own CRC), synced, and renamed into place. **This rename decides the commit.** Before it, the old state stands; after it, the
     new state will win even if the process dies;
  3. for each file: the old file is copied to `<name>.bak` (a temporary file, synced, renamed over the old backup: **one
     backup is kept**), then the temporary file replaces the old one (**`rename` on POSIX; `MoveFileExW` with replace and
     write-through on Windows, retried briefly when a scanner holds the target**). A removed file is moved to its backup;
  4. the folder is synced and the journal is removed.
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
  most, and nothing that looks like one of the store's own files (`.bak`, `.bad<N>`).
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

## Tests

`tests/fs/save_store_tests.cpp`, registered by `tests/differential/test_save_store.py` (the program takes its scratch folder from
`ALBW_WRITE_DIR` and refuses to run without one):

| test | what it shows |
|---|---|
| `store_basic` | write, commit, read back; the folder with a non-ASCII name; a piece written into a fixed-size file; reads see the committed state; the backup is the previous version and only one is kept; growth; rollback; remove; bad names |
| `store_crash` | for every step of a three-file commit, a crash there, then a new store: old or new, the same for every file, nothing stray, the next commit works; the same with "disk full", "read-only" and "I/O error" at each step (reported, nothing lost, the store usable) |
| `store_exclusive` | files already at the temporary names are never opened or changed |
| `store_recovery` | stray temporaries removed; a damaged journal set aside; a journal that does not match its files left undone; a decided commit finished by the next read; two stores in turn |
| `store_corrupt` | the game's checks; a damaged file set aside with its bytes kept, numbered; the backup offered and put back; no good backup: `Corrupt`, then a fresh game; no check set: bytes as they are |
| `store_readonly` | a real read-only folder is reported and nothing is lost (POSIX) |
| `store_kill` | a real writer process killed 60 times at random moments (POSIX): every time both files are one whole version |
