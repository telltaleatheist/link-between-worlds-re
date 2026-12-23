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

## Colors

A color tag (group 0, type 3, one 16-bit parameter) picks a color by number. The numbers are indices into the **CLR1 section of the message project file**,
`World/Message/CTRJack.msbp` in the boot archive of the region (`US/RegionBoot.szs`): a `MsgPrjBn` file of 16-byte-header sections, whose CLR1 is a
u32 count and then that many colors of four bytes, red, green, blue, alpha. Evidence (2026-12-16): the project loader at `0x0011EED0` reads the section names
(`0x0011EFE8`, `0x0011EFF4`), the getter at `0x0011E7CC` copies one color by index (an error for an index past the count), the game's own table of them is
filled by `0x00490724`, and the name's hash equals the archive entry's stored hash. The file's CLR1 has 12 colors. In the English messages the tag has two
parameter bytes everywhere (counts: 3,298 tags; numbers 9, 10 and 11 and the end value 0xFFFF, which 1,646 of them carry), so numbers 9 to 11 are the
ones in use. `msbp_read_colors` (`src/platform/assets/message_project`) reads the list from the player's copy at run time; no color is in the repo.

How the text gets its color: `message_display_text` can leave a mark where a color tag stands (a private-use code point per number, one for the end) and
`layout_raster` draws the glyphs after a mark in that color. **The rule is ours, not traced**: the game's own code that applies a color to glyphs was
searched for (the message library's tag scanners, readers of the group and type, uses of the getter) and not found; so the color replaces the box's red,
green and blue (top and bottom) and keeps the box's alpha. Without the project file the words keep the box's color.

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

Settled in ALBW-85 (docs/touch-screen.md, "The text on the pages"): a layout's messages are in the file `<language folder>/<layout>.msbt`, inside the set archive
`Message.byaml` lists it under; a box in a part is looked up as the parts' names joined by `_` and the label. `message_display_text`
(`src/platform/assets/message_text`) turns a message into the text a box shows: color, size, flow and sound tags are dropped and value tags (names, counts, places)
become a marker such as `{1.3}`.

## The message manager at start-up

The game's own reader, decompiled (src/game/message/msg_mgr and lms), apart from the reader above. The render task's
prepare makes it after the screen buffer holder (docs/render-task.md, "After the shadow shapes (start-up D)"):
`0x004AE0E0` makes it once (0x68 bytes, its singleton at `0x0070D7D0`, disposer vtable `0x006F8020`; the current heap
when none is given, null with no room). Its constructor `0x004AF18C` makes a frame heap of all the current heap's room,
"MsgMgr::Boot" (`0x004A107C`), makes it current, reads three things into it, cuts it to what they took (its slot +0x14)
and makes the earlier heap current again. "MsgMgr" is the heap's name; the binary has no type names, so the others are
ours. Each file is found from a boot record down to record 0 (the load argument's +0x35, docs/native-objects.md).

1. **The project** (`0x004ADEDC`): "CTRJack.msbp" from "World/Message", from record 0 (RegionBoot.szs), into a 0x24-byte
   object (vtable `0x006F5920`) at +0x18, read by `0x00490724`. LibMessageStudio (below) reads the file's header, then
   the object takes the colors (new[] with an 8-byte cookie of 4 and the count; each color made 0x000000FF by
   `0x0049EE00`, then each read as four bytes and stored the other way round), the styles (16 bytes each: the four
   words, the last two -1 when the library gives a negative one), the attributes (8 bytes: a type byte and an offset)
   and the source count (CTI1's first word, 0 when it is negative). The player's file: 12 colors, 293 styles, no
   attributes, 351 sources.
2. **The start-up's message files** (`0x004AE144`): "Byaml/Message.byaml" from "World" (records 4 down: on a US copy the one in
   RegionBoot.szs, record 0, the same bytes as the loose file's) kept at +0x10,
   and its list "Boot" read: for each name, "<name>.msbt" from the folder the engine's language names ("US_English" on
   a US copy) from record 1 down (LanguageBoot.szs) into a 0x10-byte object (`0x004AF390`, `0x004AF2A0`), the library's
   message read by `0x00490988` (closed again when it has no TXT2), and the name and object put in a tree (+0x38). The
   player's list: 97 files.
   **A course's message files** are read the same way later (`0x004AE4E0`, `MsgMgr::readSet`, called by `0x004ADFE4` with a room kind's name): the list of
   that name in Message.byaml, each file from "<language>/" in the archive mounted for the set, into the tree at +0x4C, made with as many nodes as the list
   has names. Test `course_messages`: 13 of the player's sets and made-up ones. `0x004ADFE4` itself is not ported.
3. **The flow chart** (`0x004AE81C`): "Byaml/FlowChart.byaml" from "World" (records 4 down) at +0x14. Its "Table/File"
   list becomes an array at +0x20 (count +0x1C) of a name (a sead::HeapSafeString, 0xC bytes, its buffer zeroed and
   the name copied in) and a state, 2; its "Table/Entry" list (each a name and a number) a tree at +0x24. Then for each
   name of "Load/Boot", "<name>.msbf" is loaded from "World/Flow" (record 0) and kept by the resource root, and the file
   of that name in the array gets state 0. The player's chart: 148 files, 559 entries; how many "Load/Boot" names it
   has is not counted.

The trees are sead's fixed string tree maps (`src/game/sead/str_tree_map.h`; 0x14 bytes: root, free list, nodes,
count, most), left-leaning red-black trees over nodes of 0x54 bytes made in one array (a node's key is a copy of at
most 0x30 characters at its +0x20; the insert is `0x00687F18`, the compare `0x0069190C`, the find `0x0069149C`). A key put twice gives back the old
node and takes its place; a full tree only finds the key and sets its value. Neither happens with the player's files.

**LibMessageStudio** (`0x0011E674` to `0x0011F2BC`) is the C library the game links for both kinds of file. It
allocates through two words at `0x007166D8`, which each reader sets for its call and clears after (`0x0011F054`): the
project's allocate from the heap at `0x00715318`, the message's from `0x00715330`, each the heap its reader was given (the
current heap for none). A file's header gives the encoding (+0x0C), the section count (+0x0E) and the size (+0x12,
unaligned); the sections start at +0x20, each a 16-byte header (four letters, a size, a half-word) and its data, the
next at the data's end rounded up to 16 bytes. Its object keeps a table of them (16 bytes each: the data, the letters,
the size, the half-word) and each kind's place in it, -1 for none: the project's 0x40-byte object twelve (CLB1, CLR1,
ALB1, ATI2, ALI2, TGG2, TAG2, TGP2, TGL2, SYL3, SLB1, CTI1), the message's 0x20-byte object four (LBL1, TXT2, ATR1, TSY1).

With no room, or no file, the original writes or reads through null where ours stops (FIX (A), docs/fixes.md): the
frame heap's slot (`0x004AF268`), the resource root (`0x001E1F8C`), the engine singleton (`0x004AF328`), the project's file (`0x004ADFB4`) and object (`0x00490754`, `0x0011EEE8`), a section
table (`0x0011F0E4`), Message.byaml (`0x004AE1D8`), a message file's object (`0x004AF364`, `0x0011EE44`) or its file
(`0x004AF358`, as when LanguageBoot.szs is not mounted), FlowChart.byaml (`0x004AE8AC`), a flow file's name
(`0x004AEA84`), the file list (`0x004AEB34`), a flow file left with no name (`0x004AEF48`), and a tree's free node
(`0x00691918`, or `0x00687F64` for an empty tree).

### A message found

`src/game/message/msg_mgr.cpp` and `lms.cpp`; tests `startup_text_search`, `startup_first_scene_slots`.

- **The file** (`0x00582328`): by its name, in the course's tree when there is one, then in the start-up's.
- **The label** (`0x0011EB7C`, falling into the library's `0x0011EBA8`): its bucket's labels in order, compared by length and
  bytes; -1 when it is not there, -2 when the file has no LBL1.
- **The text** (`0x00582858`, `0x0011EB40`) and its length in bytes (`0x00582888`, `0x0057E9F4`, `0x0011EC9C`), tags stepped over
  whole; none, and a length of 0, for a number below 0 or past the file's texts.
- **All of it** (`0x005826A4`): from a file's name and a label, the text, the file, the length and the number. An empty
  name or label, or no place for the answer, writes nothing. A file or a label not found gives one of two Japanese texts
  of the game's own, and answers false: most callers then leave their text as it was.

Who asks: the layouts' text boxes (docs/text.md), the default Shadow Links' names (docs/streetpass.md), and
other callers not ported. In a file whose texts were not kept (no TXT2) the label is read through null
(`0x0011EBB4`), where ours stops.

### A damaged file

LibMessageStudio checks nothing in a file: a section count or size, a bucket count (0 is taken as it is: the label's whole
hash is then its bucket), a label's place or length, a text's place or a color count that is wrong sends it reading on in the
heap. Ours keeps every read inside the bytes the file was loaded with and stops at the original's instruction that would
leave them (FIX (A), docs/fixes.md). The size a file's own header gives is not used, for it may be the damaged number.
Places wrap at 32 bits as on the 3DS, so a wrong one that still leads into the file reads what the original reads.

`damaged_messages_stops` changes or cuts made-up files so that each read in turn would leave them and checks where ours
stops; `damaged_messages_sweep` cuts such files at every byte and sets every byte to six values. Both run under the
address and undefined-behavior sanitizers, each file in a block of its own size. `startup_text_search` compares the
wrong places that stay inside the file with the original.

## A talk

What an event holds to have someone talk: 0x148 bytes, made by `0x003A55A0` over `0x0030CE3C` (`src/game/message/talk`). It goes through one of the flow files, node by node, and shows the messages the
nodes name. The binary has no name for it; ours.

- **It asks two things of the event it is in**, through the delegates at +0x130 and +0x134: which way a branch of the script goes, by its kind and number, and what to do where the script calls for something.
- **It holds two views of the play camera** (+0x28, +0x30), the second one for where the script itself sends the camera, and a cover it can lay over the screens (+0x94).
- **It listens to the events** from the moment it is made (+0xF4), and looks only while its script waits for one (+0xD7).
- **Left** (`0x0030C88C`) or destroyed (`0x0030D010`), it lets both views go, is no longer the message that is open, and gives its flow file back when it is its own (+0xD9) and the message manager's +0x18 doesn't forbid it.

It is made, left and destroyed. Opening a script and running it isn't ported: about 7 KB of slots, the largest `0x0030A5B4` (2,884) that takes a node. Each one ours reaches stops with its address.

## Sources

- The game's own library, in code.bin (USA): reader `0x0011F064`, find by label `0x0011EBA8`, hash `0x0011F198`, text walk
  `0x0011EC9C`, section search `0x0011F2BC`; the magic strings `MsgStdBn` (`0x0011EEA4`), `MsgFlwBn` (`0x0011EE08`), `LBL1`,
  `TXT2`, `ATR1`, `TSY1` at `0x0011EEB0` to `0x0011EEC8`.
- albw-native (GPL-2): its notes `native/refs/lms.md` and the reference functions in `native/refs/lms/` map the same library
  (struct offsets, the signed hash, the tag step sizes); we read them as a second opinion and wrote the reader ourselves.
- A public description of the MSBT format was not fetched: **not checked**.
