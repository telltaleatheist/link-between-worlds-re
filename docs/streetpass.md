# StreetPass and Shadow Links

Research and a proposal for decision #806 (built-in Shadow Links that arrive in StreetPass Meadow as you play). The game's own object is made
("The object", below); nothing receives yet.
Everything about the original is read from code.bin (USA); addresses are VMAs. Names and layouts only: no game text, no message
data. **"Not checked"** means I did not read it.

## 1. What the game does

### The service

- The game opens the StreetPass service by port name: `0x003D127C` connects to **`cecd:u`** (the string at `0x006B4768`). The name
  `cecd:s` is next to it at `0x006B476F`; no code references it directly (not checked how, or whether, it is used).
- The service wrappers are `0x003CE8AC` to `0x003D2400` (102 functions, shared/platform_replacements.tsv, area `system-other`).
  Two copies of the same ten IPC calls exist, one per session (`0x003D135C` to `0x003D1700` and `0x003D1810` to `0x003D1BB4`), with
  command ids **1, 3, 7, 8, 9, 0xA, 0xB, 0xC, 0x11, 0x12** each (for example `0x003D135C` is id 3, command word `0x00030104`).
  What each id is called: **not checked** (I did not look up the console's documentation).
- The game's own StreetPass class sits on top: `0x004C5D80` to `0x004C65B8` (init `0x004C5D80`, open the message box
  `0x004C63C4`, read one message `0x004C5DA8`, write one `0x004C5F84`, close `0x004C6454` and `0x004C6478`). The box is opened with the
  constants `0x00000EC3` and `0x1B95A30C` (at `0x00152234`, `0x00152238` and the same pair in `0x00152480`, `0x00152628`).
  The error codes it treats as "nothing to read" or "fine" are the list in `0x004C5E28` to `0x004C5F00`; anything else goes to
  the fatal-error path `0x00676AFC` / `0x00676B30`.

### The object (`src/game/app/streetpass.cpp`, ALBW-299)

The first scene's prepare makes it (`0x0029FAB4`, 0x518 bytes, at `0x00709EC0`): the 20 default Shadow Links, then the part
that receives (`0x00152B6C`, 0xDF8 bytes), with two heaps of its own ("CecHeap", "CrossHeap") and a thread, "Cross",
which this does not start.

- Each default is a row of 0x40 bytes of the table at `0x00694940`, then two texts of up to 10 characters found by their
  labels in the message file "DefaultShadowLink" (`0x005826A4`): "dsl_player_00" to "dsl_player_19", and "dsl_user_name" for all of
  them. A label not found leaves the row's own bytes. Its bytes +0x05 and +0x06 are kept over the row.
- The receiver's ring holds **20** records, in the object itself, from +0x930.
- On a PC the two flags that say the console's service is started stay 0 (FIX (A)).
- It is one of three managers that share a base (`0x0019CE50`): this one is the file select's, the others are the one in play
  (`0x004C78E4`, at `0x00709F30`) and the staff roll's (`0x002615BC`, at `0x0070A1A8`). `0x004F042C` gives the one there is
  (docs/stages.md, "The place behind the file select").
- After Save formats the archive (docs/saves.md, state 1), the whole box is deleted and the player's own link forgotten
  (section 7): shadows waiting go with the saves.
- It goes with the scene it was made in (`0x0029FB90`), an open message box closed first (`0x003D0E10`). The title makes another.
- What "Cross" does (`0x00297974`) is not ported.

### How a received Shadow Link reaches the game

The receive step is `0x001525B8`, one of three operations a StreetPass object runs (the others: `0x00152444`, a read of its own
stored message, and `0x00152798`, sending its own). The receiver is 0xDF8 bytes, and the operation is chosen by a byte at +0x90 of its thread (`0x00297974`).

1. Open the box (`0x004C63C4`, ids above). A failure ends the step.
2. For each message in the received box, up to the smaller of the count the box reports (+0x230) and a request count (+0xDE8):
   read it into a buffer of 0x2800 bytes (`0x004C5DA8`), and ask for its size fields (`0x003D213C`).
3. **The body must be exactly 0x3C (60) bytes** (`0x001526B4`). A message with another size is ignored.
4. The 60 bytes are checked by `0x00560A68` (the wrapper at `0x001526C8`); a result of 0 means good. The checks, by field:

| offset | size | what the code reads | evidence |
|---|---|---|---|
| +0x00 | u32 | packed word, see below | `0x00560ABC` to `0x00560B7C` |
| +0x04 | up to 10 UTF-16 characters and a 0 | the player's name, copied into an 11-character buffer and run through the game's text filter | `0x00560B9C` to `0x00560C54` (the filter call is `0x00539210`) |
| +0x32 | u8 | if not 0 the record is refused with result 2 (the same result as a name the filter rejects) | `0x00560B88` to `0x00560B90` |
| +0x34 | u16 | must be 3 (a format version) | `0x00560A70` to `0x00560A80` |
| +0x38 | u32 | a checksum of the first 0x38 bytes (routine `0x003E300C`, start value -1) | `0x00560A8C` to `0x00560A9C` |

   Bytes 0x1A to 0x31 and 0x36 to 0x37 are not read by the check: **what they hold: not checked**. Whether `0x003E300C` is the
   standard CRC-32: **not checked**. The record carries **no Mii and no icon** in these 60 bytes; whether anything else (a Mii
   from the console) is read separately: not checked.

   The packed word at +0x00 (the validator's rules; what each means in play is **not confirmed**):
   - bits 0 to 4: 3 to 20 (the right range for hearts);
   - four 2-bit fields, bits 7 to 8, 9 to 10, 11 to 12 and 13 to 14, each 0 to 2;
   - two 5-bit fields, bits 15 to 19 and bits 20 to 24, each below 29 and, when the matching 2-bit field (bits 11 to 12 for the first,
     bits 13 to 14 for the second) is not 1 and the field is not 0, each an item index below 12 (`0x004F01F4`);
   - bits 26 to 31: 0 to 50 (`0x00560B6C` to `0x00560B78`; 50 is also the number of challenges).
5. A good record is copied (15 words) into a ring of 60-byte entries on the object (`0x001526D8` to `0x00152728`): the entry
   array is at +0x920, its capacity at +0x924, the head at +0x928 and the count at +0x92C. A full ring drops the record. Then the
   message is deleted from the box (`0x003CF8CC`). The ring holds 20 ("The object"). **Who reads it** (the Meadow's
   signs) **is not located.**

What the game sends (`0x00152798`): it builds a 60-byte body (`0x00152904`, a copy of 0x3C bytes at `0x001529C8`) and writes it with
`0x004C5F84`. Offline nothing needs it.

### The records a save keeps

Each save slot keeps 20 records of 0x38 bytes from +0xE00. As the slot is made the current one, the manager takes them in
(`0x0019CDBC`, `StreetPass::takeShadows`): entry by entry of its 20 entries of 0x40 bytes, the old entry is marked empty, then
filled if the record's signed byte +0x34 is 0 or more and the record passes its check (`0x00540270`, `0x00560AB8`, without the name
filter): health 3 to 20, the four 2-bit fields at bits 7 to 14 under 3, the two items under 29 and, by the mode beside each, not
one of those `0x004F01F4` turns down (0, and 12 or more), bits 26 to 31 at most 50, and the byte +0x32 zero.

The entry is made from the record by `0x00370754` over `0x0037081C`: the first word's fields taken apart (+0x02 to +0x0F), the two
names of up to 10 characters (+0x10 and +0x28), +0x32 kept at +0x3E, and four bits of the halfword at +0x36 (15, 13, 12, 14) at +1,
+3, +4 and +5. How a received 60-byte body becomes a slot's record is not located.

### The battle record, the bounty and the Gramps duel

The Meadow's signs and the battle use a separate 0x40-byte record, with 20 slots in a table (`0x0023E144` compares the slot index with
0x14 and addresses a slot as the table base from `0x004F042C` + 4 + index x 0x40). How a received 60-byte body becomes one of these
**is not located.** The record's fields as the bounty rule reads them:

| byte | what the rule does with it |
|---|---|
| 0 | not 0: the bounty is **5** (this is the Gramps duel's 5 rupees; `0x005583F8` to `0x0055840C`) |
| 1, 2, 3, 4 | each not 0 adds **50, 30, 50, 100** |
| 8 (signed) | health in quarter hearts: above 12 adds (value - 12) x 10 / 4, which is 10 per heart over 3 |
| 9 (signed) | 1, 2, 3 add **100, 150, 200** |
| 10, 11 (signed) | 1 adds 50, 2 adds 100, each |
| 0x0C and 0x0E | an item: the level (1 or 2) and the item id, through `0x004F04C4` |
| 0x0D and 0x0F | the second item, the same |

`0x004F04C4` gives each item a value by id (ids 0 to 28): id 0 is 0; ids 1 to 9 are 50, or 100 at level 2; ids 10 and 11 are 10, or 80
at level 2; ids 12, 13, 21 and 26 are 1; ids 19 and 22 are 20; id 25 is 30; ids 14, 18, 27 and 28 are 40; id 20 is 60; ids 23 and 24
are 10; ids 15, 16 and 17 are 80. The total is clamped to **50 at the least and 999 at the most** (`0x00558504` to `0x00558510`). The
tier shown on a sign (0 to 3) comes from the bounty: below 400, 400, 700, 999 (`0x004EFFF8`).

**The built-in opponent.** `0x003B6EFC` fills a 0x40-byte record from fixed defaults: bytes 0 to 4 set to 1 (so its bounty is the Gramps
5), byte 5 to 0, bytes 6 and 7 to 25 and 50, byte 8 to 80 (20 hearts), byte 9 to 3, bytes 10 and 11 to 2, then two **random** items
from a table of 12 ids (**1 to 9, 15, 16, 17**, at `0x00694E87`), drawn without repeating, with the level 1 or 2 from `0x004F01F4`
(`0x003B6F74` to `0x003B70B4`); with its second argument 2 the first item is fixed (id 5, level 2). It is called when a battle's
opponent is set up (`0x004C6CF8`, in `0x004C6C64`). I read this as the game's own default opponent. **The string "DefaultShadowLink"
is not data**: it is a layout group name in two layout initializers (`0x005FA7F4` and `0x005FCDF8`, with the panes `dsl_cross_old_man`,
`dsl_user_name_00`, `dsl_player_`, `dsl_user_name`), so it names how the opponent is shown, not a record (note #805 guessed otherwise).

**Win and loss.** At the start of a battle (`0x004C65B8`, when the scene's mode byte is 7 or 0x25) the bounty is computed
(`0x004C660C`) and handed to a reward object (`0x002E26E8`), so a win pays it. **What a loss does, and the restoring of hearts and items
that note #805 reports: not located.** The 50 challenges' conditions: not located.

### From the dump

No file in the RomFS has a name containing "Shadow", "Street" or "SRC" (a search of the dump's file names; the layouts are
inside the layout archives, docs/touch-screen.md page 12). The tables that define opponents are the ones in the code above: the 12-item
list (`0x00694E87`), the item values (`0x004F04C4`), the bounty weights (`0x005583F8`) and the defaults (`0x003B6EFC`). **No table of
stock Shadow Links was found** (not exhaustive: I searched strings and function tables, not every data file).

## 2. The replacement boundary

shared/platform_replacements.tsv marks all 102 `system-other` rows as stand-ins that report "no data". docs/platform-replacements.md
section 6 says the built-in Shadow Links are made by our own code at the game's data level, not through the cecd layer. The code
above gives two places to put them:

- **A. At the box (recommended).** Serve the message box: when the game opens the box and reads, our layer returns messages whose
  60-byte body passes `0x00560A68` (version 3, the checksum, the bit ranges, a name the filter accepts). The game's own code then
  validates, rings, shows and deletes them, and the Meadow runs unchanged, including its limits. Cost: the receive path's calls
  must answer in the SDK's message layout, which the stand-in must therefore model: the box open and count (`0x003CE91C` family), the
  message id (`0x003CEBD8`), the read into a 0x2800 buffer with its size fields (`0x003CF1AC`, `0x003D213C`, `0x003D2210`,
  `0x003D231C`) and the delete (`0x003CF8CC`). **The message header's byte layout is not read yet** (the 0x2800 buffer's layout and what
  `0x003D213C` reads from it): that is the first thing the module story must read.
- **B. At the ring.** Write 60-byte entries straight into the object's ring (+0x920). Smaller and needs no service model, but it
  skips the validation, depends on an object layout I only partly read (the capacity and the readers are not located), and risks
  the game's checks differing from our entries.

The send side (`0x00152798`, `0x004C5F84`) is a stand-in that accepts and drops. The `cecd` stand-in must also keep
"report no data" for everything the receive path does not need.

## 3. Proposal for the owner's decision

**What the game limits** (so ours stay inside it): hearts 3 to 20; 12 battle items; a bounty of 50 to 999 by the game's own rule; 20
signs at once (the slot table's size at `0x0023E144`; whether 20 more queue as note #805 says: not located); a name of 10 characters.

**Arrival rate** (play time, counted from the game clock as for the coins):

| | rate | notes |
|---|---|---|
| A. Steady trickle | one every 6 minutes (10 an hour) | The meadow fills in about 2 hours of play. Plenty to fight, but signs pile up fast. |
| **B. Story pace (recommended)** | **one every 15 minutes (4 an hour)** | 20 signs after 5 hours, about a third of the game; each sign feels like an arrival, and the 50 challenges stay reachable over a playthrough. |
| C. Passing crowds | 3 at once every 30 minutes | Feels like meeting a group, like the real thing; lumpy, and the meadow can fill all at once. |

The rate, the starting count and the stop at 20 are config keys like the coins' (`[shadow_links]`).

**Matching the player's progress.** The game's own rule scores a record, so we pick records and let the rule give the bounty.
- A. *Progress window (recommended).* Measure the player's progress (maximum hearts and the number of items and upgrades owned, read from
  the game's own save data; where those are read: not located), and draw each field inside a window around it: hearts within 2 of
  the player's, items from the 12 the player owns or one step beyond, upgrade levels at or one above the player's. Early opponents
  are weak and pay 50 to 200; late ones reach the 400 to 999 range. No table to write, always consistent with the game's limits.
- B. *Ladder.* A table of 8 to 10 stock opponents, one per stage of the story, with a little random variety. Simple to tune and
  to explain, but needs a hand-written table and does not follow how the player really plays.
- C. *Fully random inside the limits,* like the default opponent. Easiest, but a first-hour player can meet a 999-rupee opponent.

**Names.** Each Shadow Link carries a name of up to 10 characters.
- A. *Invented handles (recommended):* about 100 short made-up names in a string table (a CSV, as for all our text), translatable,
  never a real person's; each must pass the game's name filter (`0x00539210`, not examined) and fit 10 characters.
- B. *Generic roles* ("Wanderer", "Rancher"): safest and dull; they repeat quickly.
- C. *Numbered shadows* ("Shadow 042"): no naming at all; clear that they are not people, but lifeless.

**Recommendation:** B for the rate, A for the progress window, A for the names. The module story is the next step once the owner picks.

## 5. The service commands, the message layout and the checksum (ALBW-52)

Everything here was read from `code.bin`; "not checked" marks what was not. The mailbox that answers these is
`src/platform/system/streetpass_box` (docs/fixes.md has its FIX (A) row).

### The commands

Each wrapper writes an IPC request: the first word is `id << 16 | normal words << 6 | translate words`, then the parameters, then
buffer descriptors (`size << 4 | 0xA` for a buffer the service reads, `size << 4 | 0xC` for one it writes, each followed by the
pointer). Words listed below are the wrapper's own stores; the session handle is the one at `0x00716784`.

| Wrapper | Request word | Parameters as the wrapper stores them | Reply read back |
|---|---|---|---|
| `0x003D135C` | `0x00030104` (id 3) | word 1 a box value, word 2 a byte, word 3 the info buffer size, word 4 the out buffer size; the info buffer (read-only) and the out buffer (written) | result in word 1, a byte count in word 2 |
| `0x003D13DC` | `0x000E0000` (id 0xE) | none | result, one value in word 2 |
| `0x003D1418` | `0x00120104` (id 0x12) | words 1 and 3 plus two more, a 0x20 word; one read buffer, one pointer | result, value in word 2 |
| `0x003D1488` | `0x00110104` (id 0x11) | four words, a 0x20 word; one read buffer | result |
| `0x003D14E0` | `0x00070106` (id 7) | a box value, a byte, three sizes; three buffers (one fixed at `0x20A`) | result |
| `0x003D1560` | `0x00100000` (id 0x10) | none | result, one value in word 3 |
| `0x003D159C` | `0x000100C2` (id 1) | three words, a 0x20 word | result, value in word 2 |
| `0x003D15EC`, `0x003D1624` | `0x000C0040`, `0x000B0040` (ids 0xC and 0xB) | one word each | result |
| `0x003D165C` | `0x00080102` (id 8) | two words, a byte, a size; one buffer | result |
| `0x003D16B8` | `0x000900C2` (id 9) | three words; one buffer | result |
| `0x003D1700` | `0x000A00C4` (id 0xA) | three words; two buffers | result |

Their callers sit in `0x003D10C4`, `0x003D1168`, `0x003D112C`, `0x003D11D0`, `0x003D12B8`, `0x003D1320`, `0x003D175C`, `0x003D1798`,
`0x003D17D4`, `0x003D1C10`, `0x003D1C5C`, `0x003D1C98` (and the second session's copies). **Which id is the open, the list, the delete
and the send: not checked.** What was settled is the one the receive step depends on:

- **The read is id 3** (`0x003D135C`, through `0x003D10C4`, `0x003CFFB0`, `0x003CF0F4`, `0x003CF1AC`, `0x004C5DA8`). `0x003CF0F4` needs the
  service open, a non-null buffer and a size of at least `0x70`, else it returns `0xE0E10BFD`. The message to read is named by an
  info structure built by `0x003D231C` and `0x003CEBD8` (`id = low | (high & ~0xF00000) << 8`); its first 8 bytes are the message id as
  the mailbox takes it (the rest of the structure: not checked). A non-zero count back means a message was read; the parse
  follows at once (`0x003D1E48`).
- **"No message"** is `0xC8A10BF0`: `0x003D0C84`, `0x003D0D14`, `0x003CFFB0` and `0x00563DE0` treat it as a reason to reopen the
  box (`0x003CE91C`) and retry, up to 3 times (`0x00563DE0`), and `0x004C63C4` returns 1 for it. `0xC8810BEF` returns 2,
  `0xC8810BEA` returns 3, any other failure 4 (`0x004C63C4`).
- **The send side:** `0x003D1C10` and `0x003D1C5C` (ids 8 and 9) are reached from `0x003D0D14` and `0x003D0D98`, which share the
  retry on `0xC8A10BF0` with the read. That these are the game's send calls is a guess from the shape of the code, **not checked**; the
  mailbox accepts any send and drops it.

### The message buffer the game parses (`0x003D1E48`)

The mailbox's reply to the read is a buffer of this layout (all little-endian):

| Offset | Size | What | Checked by the game |
|---|---|---|---|
| 0 | 2 | magic `0x6060` | must equal it, else `0xC8E10BE9` |
| 2 | 2 | not read by the parse | - |
| 4 | 4 | total size | at most the buffer size |
| 8 | 4 | header size, at least `0x70` | header + body + `0x20` must not exceed the total size |
| 0xC | 4 | body size | `0x3C` for a Shadow Link (`0x001526B4`) |
| 0x10 to 0x6F | `0x60` | the rest of the fixed header, copied whole into the message object (`0x00110D44`) | not read by the parse |
| 0x70 on | header size - `0x70` | extra header blocks `{type u32, length u32, data}`, each padded to 4, stored by type (`0x003D2158`, at most the object's slots) | `0xE0E10BFD` when it cannot store one |
| header size | body size | the body | `0x003D213C` returns its pointer and size |
| after the body | `0x20` | a trailer counted in the total size | - |

The parse takes a buffer of `0x70` to `0x19000` bytes. The game's receive step reads into `0x2800`. What the fixed header's
other fields mean (ids, flags, times): **not checked**; the receive path traced here reads none of them, so the mailbox leaves
them zero.

### The checksum

`0x003E300C` is the **standard CRC-32** (reflected polynomial `0xEDB88320`, start `0xFFFFFFFF`, end inverted): it builds the
256-entry table on its stack, runs the byte loop with the start value passed in `r2` (`0x00560A88` passes -1) and returns the
inverted result (`0x003E30CC`). The validator checks it over the **first `0x38` bytes** of the body against the word at **+0x38**.
Tested: 4,302 bodies, random and near the limits, give the same verdict from the original (run in Unicorn) as from our port.

### The validator, tested against the original

`0x00560A68` calls the CRC, the field check `0x00560AB8` and the item check `0x004F01F4`; those three are self-contained and run
in Unicorn (`tests/differential/test_streetpass_box.py`, `streetpass_vs_original`). With its second argument 0 it skips the name
filter. **The name filter (`0x00539210`, reached through the text object at `0x006F599C`/`0x006F6C58`) is not self-contained**: it
needs the game's text system, so it is not run against the original, and the mailbox's own name check (`name_ok`: 1 to 10
letters, digits, space, `-`, `_`, `.`, `!`) is a deliberately narrow stand-in; whether the real filter passes every name it allows is **not checked**. The item check accepts indexes 0 to 11 (tested at 11 and 12).

### Still not settled

- How the 60-byte body becomes the `0x40`-byte battle record, and the ring's capacity (`+0x924` of the receiving object, set by
  code not traced). The mailbox's own limit is 20 pending messages, an arbitrary one.
- Which ids are the open, list and delete (the delete in the receive step is `0x003CF8CC`, called after each message is copied).
- The info structure's fields past the message id.

## 4. What cannot be settled without running the game

- The message header's other fields and the box-count calls (section 5 has the layout the parse checks).
- How a received 60-byte body becomes the 0x40-byte battle record (so which of its bytes the received fields fill); the meaning of
  each packed field and of bytes 0x1A to 0x31.
- The Meadow's real limits (ring capacity and the queue), who reads the ring, and when the Meadow starts (the Gramps setup flag).
- What a loss does, what is restored after a battle, and the 50 challenges' conditions.
- The service's command names, and whether anything else (a Mii, the console's profile) is read through other services.

## 6. Shadow Links that arrive as you play (ALBW-78)

`src/platform/system/shadow_links` makes the challengers; `src/game/streetpass/bounty_rule` is the game's own rule that scores them. The choices (decided 2026-12-16): the 15-minute pace, the progress
window, and invented handles.

**The game's rule, ported.** `0x005583F8` (the bounty of a 0x40-byte record) and `0x004F04C4` (the value of one battle item) run as the original in
Unicorn and as ours on the same records, exactly equal (`shadow_bounty_vs_original`: 1,543 checks; `shadow_item_value_vs_original`: 182, ids 0 to 33 and
beyond at every level). The jump table at `0x004F04D0` is data, so its 29 words are waived from the instruction coverage.

**Arrival.** One challenger for each 15 minutes of game time (`minutes_per_arrival`, the game clock's logic steps, never wall time), while fewer than
`max_signs` (at most the Meadow's 20) are waiting. Time that passes while the Meadow is full is not banked. A paused or closed game counts nothing. The
count of arrivals and the part-way time are kept in `ShadowLinks.bin` in the saves folder, with the low 32 bits of the save's seed (a file from another save
starts over), through the save store, so a damaged file brings back the last good copy. The arrival is counted before it is queued: a crash between the two
loses one arrival and never repeats one.

**Matching.** `Progress` (max hearts, the level of each of the 12 items a Shadow Link may carry, sword and armor level, challenges done) is read from the save
(ALBW-80). A challenger's hearts are within 2 of the player's (3 to 20); each upgrade is the player's level or one above; its items are ones the player owns
or the first not owned yet, at the owned level or one above; its challenge count is at most 3 above the player's. Draws are seeded by the save and the
arrival's number (splitmix64): the same save and play time always give the same challengers.

**Scoring, and what is our reading.** How a received 60-byte body becomes the 0x40-byte record is not located (section 4), so `record_of` is **our reading**:
hearts times 4 at byte 8, the two 0-2 parts at bytes 10 and 11, the items at bytes 0xC to 0xF (the level from the mode field, 2 only when it is 2). The
other bytes the rule reads (1 to 4, 9) are left 0. The bounty is therefore a measure for matching and tests; what a battle pays in the game itself comes
from the game's own conversion, not checked. The body is built so the game's validator `0x00560A68` accepts it: items below 12 get their level in the mode
field; items 15, 16 and 17 use mode 1, which the validator does not check against 12.

**Names.** `shared/strings.csv` holds 100 invented handles (`shadow.name_001` to `_100`, at most 10 letters, none a real person's), loaded until a key is
missing, so a translation or a longer list needs no code. The n-th arrival takes the n-th name of a seeded shuffle of the whole list, one shuffle for each
round of the list's length: no name repeats within a round, and a different save shuffles differently.

**Switch.** `[shadow_links]` in the settings file: `enabled` (default true), `minutes_per_arrival` (1 to 1440, default 15), `max_signs` (1 to 20, default 20).
Off stops new arrivals; the ones already waiting stay.

**Tests** (`tests/system/shadow_links_tests.cpp`, ledger `shadow_*`): arrival timing (exact over 5 hours in uneven frames), the limit, the bounty by hand
(450 for a worked record, the 50 and 999 clamps, the Gramps 5), matching at three progress levels (early at most 220, late at least 510, the means rise),
every one of 900 generated bodies through the port of the original validator, names without repeats over two rounds, the seed, the switch, and the saved
state. Every test was shown to fail on a deliberate break.

**Name filter** `0x00539210`: its first stage, `0x003DA5EC`, counts a run of digits at the start of the text and the filter refuses a run of more than 5; run in Unicorn on all 100 handles it gave 0 for each, so all pass it. Its second stage checks the text against the game's word list, which is data read from the player's game files at run time and was not available to run, so **that stage is not checked** on our names (they are invented compounds of plain letters, checked only against our own narrow `name_ok`). **Not checked:** what the
Meadow shows for a body; whether the game keeps more than 20 queued.

## 7. What a save made anew, and a deleted file, do to the box (ALBW-335)

The box's calls are `0x004C5D80` (start the session, `0x003CE8AC`, once), `0x004C63C4` (open the box `0x00000EC3`, key
`0x1B95A30C`: `0x003CFBC0` with the id `0x000EC300`; 0 opened, 1 no message, 2 not found, 3 another's box, 4 any other
failure; the answer is kept at the receiver's +0xDEC), `0x004C6454` (close, if open) and `0x004C6478` (end the session,
`0x003CEC70`).

**A save made anew.** `0x00152218` runs on into `0x00152220`, after Save's format whether or not it succeeded. When the box
opens, `0x004C6584` deletes it whole (`0x003D0710`: the delete command with path type 0xB and no message; a single message
is deleted with type 6, received, or 7, waiting to be sent): what arrived and what waits to be sent. The receiver's +0x8E0 is
then set to 1 (no link of the player's own) and the 60 bytes of that link at +0x8E4 cleared (they are filled at
`0x001529C4`), whatever the delete answered. When the box does not open, nothing else changes. The ring of links already
read into memory (+0x920) is left as it is, and so are the game's 20 default links, which are not in the box.

**A file deleted in the file select.** `0x001520C4` runs on into `0x001520CC`, and deletes one message only: the first one
**waiting to be sent** whose user data (header +0x6E, written by the send, `0x004C5F84`) is the deleted file's id, the 16-bit
word at slot +0x260 (`0x004C62C4`). Nothing received is touched. Its caller `0x00293AE4` (`SaveFiles::makeSlotNew`) asks for it only when
no other file has the same id, which a copied file keeps.

**Ours** (`src/platform/system/streetpass_service`, FIX (A), docs/fixes.md) answers these calls over the mailbox of section
5. A save made anew empties it (`StreetPassBox::clear`): the save store first keeps `StreetPass.bin` and its backup as
`StreetPass.bin.old<N>`, never overwritten, as it does for the save files (docs/saves.md). If that or the delete cannot be
done, the mailbox stays whole; the game does not look at the answer. The mailbox drops what the game sends, so nothing ever
waits to be sent: a deleted file opens the box, finds no message of its own and closes it. Reading a message that waits to
be sent (`0x004C5DA8`) is not ported and stops the program. A mailbox that was not loaded answers "not found". The arrival
count (`ShadowLinks.bin`, section 6) is not part of the box and is not touched.

The game's code reaches the service through `game/sdk/cec.h`; with none set, a call stops as not ported. The native
program sets it over the mailbox in the player's saves folder (`src/app/player_files`; docs/saves.md, "What the program sets
up").

**Tests:** `startup_save_box` runs both routes against the original, the service's calls answered alike
(tests/objects/save_fs_script.py); `streetpass_sp_clear`, `streetpass_sp_clear_steps` (a full disk and a crash at each step)
and `streetpass_sp_service` run the mailbox.
