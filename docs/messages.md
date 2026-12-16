# The game's message files

How `src/platform/assets/message.{h,cpp}` reads the game's text, what the dump holds, and where each rule comes from. The
text itself is the game's and is read from the player's copy at run time; nothing of it is in the repo, in this doc or in the
tests (the tests make their files from nothing). Labels and counts only.

## What the dump holds

- **Message files** are `MsgStdBn` files (Nintendo's MSBT, "LibMessageStudio" in the game). They sit inside the per-language
  archives, under hash-only names: `/US_English/*.szs`, `/US_French/*.szs`, `/US_Spanish/*.szs` (Yaz0-packed SARC archives).
  The three languages each hold **315 message files**, all with the same names (hashes), 945 in all. The copy has no other
  language (US release).
- `/US/RegionBoot.szs` has no message files of that kind; its `MsgFlwBn` files (flow files, 'event' scripts for the dialogue)
  are not read here: **not checked**, and out of scope for the menus.
- All 945 files are little-endian (byte-order mark `FF FE`), UTF-16 text (encoding byte 1), version byte 3, with three sections
  in this order: `LBL1`, `ATR1`, `TXT2`. No `TSY1` section and no other encoding occurs.
- The local check (never committed) read every one of them: per language **315 files, 15,013 messages, 15,013 labels
  (4,628 distinct), 0 failures, 0 labels not found through the hash table**. French and Spanish have the same labels as
  English (4,628 distinct each). Runs after parsing: English 21,157, French 21,069, Spanish 21,436; messages holding a tag:
  3,346, 3,461 and 3,484.

## The file

Little-endian throughout. Numbers are offsets in bytes.

| where | what |
|---|---|
| +0 | `MsgStdBn` |
| +8 | `FF FE`: byte-order mark (little-endian) |
| +12 | u8 text encoding: 0 UTF-8, 1 UTF-16, 2 UTF-32. Only 1 occurs; this reader takes only 1 |
| +14 | u16 section count |
| +18 | u32 file size (unaligned) |
| 0x20 | the first section |

A section is a 16-byte header (4 magic bytes, u32 body size, 8 bytes unused) then the body. The next section starts at the
next multiple of 16 after the body; the gap is filled with `AB`.

- **`LBL1`** (labels): u32 bucket count; per bucket a u32 label count and a u32 offset from the start of the body; at each
  offset the labels, each a u8 length, the bytes (no NUL) and a u32 message index. All 945 files use 101 buckets; the
  count is read, not assumed.
- **`ATR1`** (attributes): u32 message count, u32 bytes per message, then that many bytes per message. All 945 files have
  the message count and **0 bytes per message** (an 8-byte section, no attributes); this reader keeps the bytes when a file has some.
- **`TXT2`** (text): u32 message count, a u32 offset per message from the start of the body, then the strings: UTF-16 units
  ending in a zero unit.

### The label hash

A label's bucket is `h % buckets` with `h = h * 0x492 + c` over the bytes, each taken as a **signed** byte, in 32-bit
arithmetic. Found at the game's own `0x0011F198` (`ldrsb`; the multiply is built from shifts and adds); it matters only for
labels with a byte over 0x7F. The game then walks the bucket and compares by length and bytes (`0x0011EBA8`). `find()` does
the same. Of the 45,039 (15,013 x 3) labels read, every one is found through its own bucket.

### Control codes

Inside a message's text a unit of `0x000E` starts a tag: u16 group, u16 type, u16 parameter byte count, then that many bytes
of parameters. A unit of `0x000F` closes a tag: u16 group, u16 type, nothing more. The reader keeps each as a run
(`MsgRun`) with `group`, `type`, `closing` and the parameter bytes, in the order they stand; plain text between them is UTF-8
runs. Nothing interprets a tag (that is for a handler: colors, icons, pauses, names), and a tag is never rendered here.

The game steps over a tag by exactly the byte count (`0x0011ED24`: `r1 + size + 8`) and over a closing tag by 6 bytes
(`0x0011ED4C`, in `LMS_GetTextSize`, `0x0011EC9C`). A parameter count that is odd would leave the next unit off its
place; the dump has none and this reader refuses one (`BadText`).

Tags found in the English files (group.type: count, open tags only; **closing tags: none in the dump**):
0.2: 734; 0.3: 3,298; 1.0: 446; 1.1: 1; 1.2: 16; 1.3: 5; 1.4: 83; 1.5: 249; 1.6: 465; 1.7: 101; 1.8: 672; 1.9: 1; 1.10: 5;
1.12: 22; 1.13: 22; 1.14: 57; 1.15: 67; 1.16: 101; 1.17: 123; 2.0: 177; 2.1: 355; 2.2: 628. What each means: **not checked**
(the group 0 and 1 codes are the library's own; group 2 and the rest are the game's); the UI needs only a few of them and
reads a tag's meaning from the game's code when it is reached.

### Text

UTF-16 to UTF-8. A high surrogate followed by a low one makes one character (beyond the BMP); a surrogate alone becomes
U+FFFD. A message is parsed only when asked for.

## Reading hostile input

Everything is checked against its section before it is used: header size and magic, section count (at most 16) and sizes,
the label bucket count (at most 65,536) and every bucket's offset and length, the message count against the section, every
message offset (inside the section, even), the attribute count and size, each label's message index. A message without its
terminating zero, a tag that runs past the section, or an odd parameter count is refused when the message is read. The tests
(`tests/assets/message_tests.cpp`) run every prefix of a good file and every byte of it changed, also under AddressSanitizer
and UBSan.

Departure from the game: the game's analyzer (`0x0011F064`) ignores the magic (its compare result is not used, per albw-native's
notes on it); this reader refuses a file that does not begin `MsgStdBn`.

## Language

The sets are the folders `US_English`, `US_French`, `US_Spanish` (`language_of_folder` gives the name after the underscore).
`choose_language(available, setting, system)` picks, in order: the `[text]` language setting (`English`, `en`, `fr-CA`,
`es_MX.UTF-8` and the like all name a language; `auto` or empty means the system's), then the system's language, then English,
then the first available by name. A copy with another set still works: an unknown name is kept as given. How the game itself
picks (its strings `English`, `French` and `Spanish` are at `0x00297C23`, `0x00297C2F` and `0x00297C3B`, the folder names are
built from a system setting): **not checked**; we use our setting instead (docs/platform-replacements.md, the console's settings).

## Which labels the layouts use

A text box in a bottom-screen layout (ALBW-47, docs/touch-screen.md) has an id name. Of the 48 distinct id names in the 56
bottom-sized layouts, **45 are message labels** in the English files (and the same 45 in French and Spanish); the other 3
(`T_FileStartBtn_00`, `T_FileMenuBtn_00`, `T_FileHardModeBtn_00`) are boxes inside button parts of the file select and do not
occur as labels by themselves. 41 of the 45 are in `LanguageBoot.szs`, 3 in `FieldLight.szs`, 1 in `FieldDark.szs`. Some are
in more than one file (up to 7), with different text per scene, so a label alone does not pick a file. Which file a page
reads, and how a part's text box finds its label (the game's labels such as `L_DoButton_00_T_KeyA_00` suggest the part's name
and the box's name joined by `_`), is **not checked**.

## Sources

- The game's own library, in code.bin (USA): reader `0x0011F064`, find by label `0x0011EBA8`, hash `0x0011F198`, text walk
  `0x0011EC9C`, section search `0x0011F2BC`; the magic strings `MsgStdBn` (`0x0011EEA4`), `MsgFlwBn` (`0x0011EE08`), `LBL1`,
  `TXT2`, `ATR1`, `TSY1` at `0x0011EEB0` to `0x0011EEC8`.
- albw-native (GPL-2): its notes `native/refs/lms.md` and the reference functions in `native/refs/lms/` map the same library
  (struct offsets, the signed hash, the tag step sizes); we read them as a second opinion and wrote the reader ourselves.
- A public description of the MSBT format was not fetched: **not checked**.
