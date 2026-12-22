# Play Coins

What the game does with its Play Coin file (read from code.bin, USA), and what `src/platform/system/play_coins` does in its
place. The owner's decision #802: a new player starts with 10, each 3 minutes the game is running adds 1, up to the game's 300. The
game's four library calls reach it through `src/platform/system/game_coins` (FIX (A) in docs/fixes.md; GameCoin's work in
docs/startup-world.md). Where a function's name is given, it is the address's role from the code, not a symbol.

## What the game does (evidence: code.bin)

### Where the file is

- The coin code is `0x003CDC80` to `0x003CE8A0`. It mounts **shared extra data** (the console's, kept for all games) under the name
  **`$coin`** (the string at `0x006FC327`, reached through the pointer at `0x00716134`) and uses one file in it:
  **`$coin:/gamecoin.dat`** (UTF-16, at `0x006FC3B6`, pointer at `0x00716138`). `0x003CDED0` mounts it through `0x003C7E50` with the
  extra data id `0xF000000B` (the constant at `0x003CDED8`); `0x003CDF08` unmounts it (`0x00102130`). A mount failure goes to the error
  function `0x003D302C`. The archive id (7) is in docs/saves.md.
- The one place that uses coins is the screen object at `0x0034B1DC`. It starts the coin code once (`0x003CDEA4`, called from
  `0x0034B1E4`, guarded by the flag byte at `0x00714A3D`). A spend request is a byte at +0xB1 and an amount (u16) at +0xB4,
  set by `0x0034B268`, whose only caller is `0x001CB460` (inside `0x001CB400`) with the amount **1**: a hint costs one coin. With
  no request pending the object just reads the count (`0x0034B23C`). Either way the result lands in a u16 at +0xB2, and the coin
  code is unmounted afterwards (`0x003CDDA0`).

### The file's layout (20 bytes, 0x14)

The size is the 0x14 passed to the create call (`0x003CE700`) and to every read (`0x003CE498`, `0x003CE4A0` to `0x003CE4AC`) and write
(`0x003CE668`). All fields are little-endian.

| offset | size | what | evidence |
|---|---|---|---|
| +0x00 | u32 | magic **0x4F00** | checked at `0x003CE4F8`; written by `0x003CE7DC` |
| +0x04 | u16 | **the coin count** | read by `0x003CDE38`; `0x003CDD1C` subtracts the spend; cap compares at `0x003CE164`, `0x003CE2E4`, `0x003CE44C` |
| +0x06 | u16 | coins earned today, the daily limit counter | compared with 10 at `0x003CE180`, `0x003CE2C0` |
| +0x08 | u32 | the pedometer's total step count at the last update | stored at `0x003CE1A4`; compared at `0x003CE15C` |
| +0x0C | u32 | steps counted in the last day (the sum of the history entries) | stored at `0x003CE1EC` |
| +0x10 | u16 | year of the last update | `0x003CE444`; read into `0x003D3588` at `0x003CE124` |
| +0x12 | u8 | month | `0x003CE450` |
| +0x13 | u8 | day | `0x003CE458` |

There is **no checksum**. The only check is the magic.

### How it reads (`0x003CE480`, called from `0x003CDDC8` and `0x003CDC80`)

1. Opens the file for reading and writing through `0x003CDF3C` (`0x003C8874`, mode 3). Errors, by module 0x11 and description:
   0xE6 to 0x153 is "busy": it waits 10 ms (`0x00989680` ns) and tries again; 0x64 to 0xB3 is "not there": it makes the file
   (`0x003CE6EC`) and tries again; 0x168 to 0x190 is "unusable": it deletes the file (`0x003C8A48`), makes it again and
   tries again; anything else goes to `0x003D302C`.
2. Reads 0x14 bytes. A failed read is closed and reported.
3. **If the first word is not 0x4F00** (`0x003CE4F8`): closes, deletes the file, makes it again as a new record (below) and reads again.
   So a file with the wrong magic is replaced by a record with 0 coins.
4. Then `0x003CE0B4` updates the record from the pedometer and the date (below), and `0x003CE5EC` writes it back.

The count is returned as the u16 at +0x04 after the update (`0x003CDE38`).

### What a new file holds (`0x003CE6EC`, called at start by `0x003CDEA4`)

`0x003C89CC` creates `$coin:/gamecoin.dat` at 0x14 bytes. If the file already exists (module 0x11, description 0xB4 to 0xC7,
`0x003CE87C`) nothing more is done: **an existing file is never touched at start**. Otherwise the record is written: magic
0x4F00, coins **0**, earned-today 0, the pedometer's total steps now (`0x003CDE88`, a call to `0x003DB6A0`), the sum of the day's
history (`0x003CDD84`, a call to `0x003DB654`), and today's date. A 3DS new game starts with 0 coins; ours starts with 10 (#802).

### How it earns (the update, `0x003CE0B4`)

Everything here is the pedometer, which a PC does not have:

- **100 steps per coin**: the new steps since the last update (`0x003CE1F8`, a difference below 0x64 ends the update) are divided by
  100 (the multiply by `0x51EB851F` at `0x003CE298` to `0x003CE2AC`).
- **At most 10 a day**: the earned-today counter at +0x06 stops at 10 (`0x003CE2C0` to `0x003CE2D8`); it is zeroed when the date
  changes (`0x003CE194`).
- **At most 300**: `0x003CE2E4` to `0x003CE2FC` cut the gain so the count never passes 0x12C, and `0x003CE44C` to `0x003CE460` store
  0x12C when it does. **This is the game's own maximum, and where our cap is held** (`kGameMaxCoins`, 300).
- **Nothing is earned** when the step total has gone down since the last update, when the count is already 300 (the update then only
  refreshes +0x08, +0x0C and the date, `0x003CE188` to `0x003CE1F0`), or when today's limit is used up.
- The step total comes from `0x003CDE88` (`0x003DB6A0`, an IPC command with the word `0x000C0000` on the service whose handle is at
  `0x0071613C`) and the history from `0x003DB654` (command word `0x000B00C2`, 0x18 entries asked for). Those command words match the
  console's pedometer service as I remember its public documentation; not checked here. A failed call ends in `0x0010C1B8` (fatal).

### How it spends (`0x003CDC80`, from the screen object at `0x0034B200`)

Reads and updates the record as above. If the amount asked for is **more than the count** (`0x003CDCEC` to `0x003CDCF0`) it writes the
updated record back unchanged and returns the error `0xC8A11465`. Otherwise it subtracts the amount from the u16 at +0x04
(`0x003CDD1C` to `0x003CDD20`), **writes the whole 0x14-byte record back** (`0x003CE5EC`), and returns the new count. The write is
`0x003CE5EC`: a call through the file object's table at +0x08 (set position or size, with 0, 0, 0 at `0x003CE610`), then through +0x34 with
the 0x14 bytes and a flush flag of 1 (`0x003CE660` to `0x003CE67C`). It writes the whole record from offset 0, every time.

## What the module does (`src/platform/system/play_coins`)

- **State:** the coin count and the part-way time (steps toward the next coin), saved through the save store (docs/saves.md) as
  `PlayCoins.bin` in the saves folder: 16 bytes, `PCN1`, the count, the remainder, and a CRC-32 of those 12 bytes. A missing file is
  a new player (the start, 10). A file the store sets aside as damaged is also a new player, and the bad bytes stay in the `.bad` file
  (or the store offers its backup, which the saves doc explains). The store makes every write safe against a crash.
- **Earning:** `advance_to(steps_run)` takes the game clock's total logic steps (docs/clock.md). Every 3 minutes of steps
  (`minutes * 60 * 60`, 10,800 at 3 minutes) is 1 coin, exact integer arithmetic, the remainder carried over, no wall time. A clock that
  stands still or goes back adds nothing; the clock's own stall cap (250 ms by default) limits what one frame can add, so a stalled game
  earns almost nothing and a faster screen earns the same. At the cap nothing is earned and no time is banked. A coin earned is saved
  at once; the part-way time is saved with it, and by `flush()` when the player quits.
- **Serving the file:** `read_file()` gives the 20 bytes in the layout above: the magic, the count (never more than 300), the daily
  counter 0, the pedometer total (0 by default, `set_pedometer_total`), 0 for the day's steps, and the date 2000-01-01. With these, the game's own
  update (`0x003CE0B4`) finds no new steps and earns nothing of its own; **the system service that replaces the pedometer
  (`0x003DB6A0`) must return the same total that is served at +0x08**, and its history call (`0x003DB654`) must succeed (the
  update calls it when the count is 300). The date is not read by anything that changes the count in that case; not checked beyond the
  branches above.
- **Taking the write-back:** `write_file()` takes only a whole 0x14-byte record at offset 0 with the magic 0x4F00. The count in it is
  compared with the count last served: a **higher** one is refused (`Raised`, nothing changes); the same is `Unchanged`; a lower one
  is spending, and the coins spent (served minus written) come off the current count, so a coin earned between the read and the
  write-back is not lost. The other fields of the record (+0x06 to +0x13) are never taken. The new count is saved at once; if the
  store fails the spending stays in memory, `NotSaved` is returned, and `flush()` tries again.
- **Config** (`[play_coins]` in settings.toml, a commented default section like the other modules): `start` (0 to the cap, 10),
  `minutes_per_coin` (1 to 1440, 3), `cap` (1 to 300, 300). A cap above 300 is refused and reported: the game's own maximum is
  enforced at `0x003CE2E4` and `0x003CE44C`, so a bigger number could not be held. A start above the cap is set to the cap. A saved
  count above a cap lowered later is kept (only earning stops).

## Not checked

- Which console service `0x003DB6A0` and `0x003DB654` call (the command words look like the pedometer's; not looked up here).
- What the 3DS's real step history holds, and whether `0x003CE1F4` to `0x003CE43C` (the catch-up over several days) can change the
  count when the step total has not moved: its inputs are all zero differences with the served bytes, so by the branches above it
  does not; not run.
- The meaning of the call at `0x003CE610` (the +0x08 entry of the file object): it comes before the write and is probably "set the
  write position"; not checked.
- How the hint ghost shows the count when the spend fails (`0xC8A11465`).
