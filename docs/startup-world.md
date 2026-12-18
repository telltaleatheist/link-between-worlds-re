# What the game builds before its first frame (ALBW-134)

A survey, with nothing ported: the root task's prepare (`0x004ECA48`, TaskRoot slot +0x28, vtable `0x006ED7DC`,
924 bytes) traced to everything it reaches, classed, and cut into porting stories. Written 2026-12-17.

## How it was traced

From `0x004ECA48` the walk follows direct calls, data references that are function starts (delegates, handler
tables), the vtable slots of every vtable the code stores (as ALBW-119 did for the sound handlers), and functions
that run into the next one without a return (nine tiny entries do, e.g. `0x00108630` into `0x00108634`; the call
graph misses those). That gives **322 functions, of which 244 are not ported yet: 47,744 bytes (46.6 KB)**. The 78
others are already native or partly native (rows marked "partial" in docs/ported.tsv count as ported, and
`0x0057EA74` is native inside method_tree.cpp). The lead's figure of 232 functions and 46.8 KB is the same walk before the fall-through
entries and what they lead to were added (12 more functions).

Each function was read in an annotated disassembly (callees with sizes, strings, ported flags). Five Haiku helpers
wrote the first description and class of 231 of them. I read the disassembly of every class (c) row and every
tiny row, 14 random others, and checked every address and constant the descriptions quote against the
disassembly (20 of 231 did not match textually; each looked at). Corrected: the name lookup `0x00562DFC`, six
fall-through entries, and the "does nothing" stubs, which were not stubs. The 16 rows I added myself say so in the
table. Not checked: running the original past the prepare (waits for ALBW-127's scheduler).

Classes: **a** game behavior to port; **b** replaced by the platform layer (3DS service calls, locks, GPU command
lists, C runtime copies); **c** unclear (none left after the review). Flags: F reads the player's files, G reaches
graphics, S reaches sound.

## What the prepare does

In order (disassembly read): stores two delegates (`0x004A07BC`, `0x0014B1B0`) on its stack; makes a task-like object
(`0x0049D4A8`) and runs it; calls `0x00588054` and `0x0049F920`; **registers five named records** through
`0x001E06D0` (twice; the strings at `0x004ECD70` are "RegionBoot.szs" and "LanguageBoot.szs", the game's boot
archives, so this is where the player's RomFS is first asked for, through the loading thread of ALBW-127); builds the
engine singleton and the World objects (`0x0014A834`, `0x0014A6A4`), the sound objects (`0x004EC564`) and the
renderer objects (`0x00494F60`, `0x004950E8`); runs `0x0049F838`; and ends by setting the byte at +0x10C of the root.

Only one function in the set reads files itself: `0x003C7EEC` (reads the title's icon block over the file service,
3DS system data, class b, not needed on the PC). Everything else reaches files through the loader the root starts.

## Totals

| class | functions | bytes |
|---|---|---|
| a | 165 | 35300 (34.5 KB) |
| b | 77 | 12152 (11.9 KB) |
| c | 2 | 292 (0.3 KB) |

## Proposed stories, in the order the prepare needs them

Class (a) only; KB of original code. Class (b) is not ported (next section).

| story | KB | functions | what | entry points |
|---|---|---|---|---|
| 135 (134-A) | 5.7 | 39 | The task and registration objects the root builds first, the named-object helpers, and the delegate glue | 0x0049D4A8, 0x00588054, 0x0049F920, 0x0049F838, 0x004A07BC, 0x0014B1B0, 0x006887E0, 0x0068821C, 0x00494F60 |
| 136 (134-B) | 5.5 | 26 | The five named records the prepare registers (the boot archives) and the singleton behind them | 0x001E06D0, 0x0014A834 |
| 137 (134-C) | 4.1 | 42 | The engine singleton, the World objects (types 0x12, 0x13) and the shared 0x4DEC-byte object | 0x0014A6A4 (engine part), 0x0019AB64, 0x003AE8B8, 0x004C3914 |
| 138 (134-D) | 4.2 | 17 | Sound parameter objects, first half | 0x004EC564 (first half) |
| 139 (134-E) | 3.4 | 12 | Sound parameter objects, second half (0x003DBB54 to 0x0040D2DC) | 0x004EC564 (second half) |
| 140 (134-F) | 3.4 | 6 | Float sine, cosine and tangent with their large-argument reduction, and powf | 0x005909A0, 0x0059163C, 0x00591804, 0x005919C4, 0x00590EC8 (with its tail 0x00591550) |
| 141 (134-G) | 4.5 | 16 | Renderer objects: the engine object, the data block loader and its tables | 0x004950E8, 0x00497E80, 0x003CC530, 0x004970E8 |
| 142 (134-H) | 3.4 | 9 | Renderer mesh and float tables built once at start | 0x004988D4 to 0x00498E5C, 0x00496C18 to 0x00496FEC |
| 134-0 | 0.9 | 1 | The root prepare itself, last | 0x004ECA48 |

Sizes run 3.0 to 6.0 KB. D and E split one subsystem at its natural seam. F (sine and cosine) depends on nothing
and can go first. The prepare calls each of the others with simple arguments, so each can be tested in Unicorn alone
as 123 was. The renderer pair (G, H) feeds the GPU command code of class b, so its tests compare the objects built,
not the command words.

## Replaced by the platform layer (class b)

77 functions, 11.9 KB: the 3DS service calls and IPC wrappers (console configuration, the icon read, GSP cache flush), kernel locks and counters (ldrex/strex, svc wrappers), the error reporter, the PICA200 command-list writers (`0x003CC61C` 2.5 KB, `0x003CD0F0`, `0x003CD000`, `0x00562B24`, `0x00562D5C`), the GPU memory record helpers, and C runtime copies (the memcpy realigners `0x0010E524` to `0x0010EA08`, divide, strcmp, memset). None is ported by hand: the host table and the renderer replace them. The input to the command writers (the object fields) is what stories G and H build.

## Table

| address | bytes | class | story | flags | what |
|---|---|---|---|---|---|
| 00102550 | 56 | b | platform | - | Writes an error record (code, a value and the caller's address) into the global block at 0x0079CCA8 with tag 0xCACA, then calls the report routine 0x00104560. |
| 00104338 | 48 | b | platform | - | If the 64-bit argument is below 0x3477 it converts it with a fixed-point multiply by 0x44A2FA85 and calls 0x00106348; otherwise it tail-calls the supervisor call 0x0A wrapper. |
| 00104560 | 284 | b | platform | - | Under a lock, gets or re-gets the OS handle kept in global 0x00714960, closing the old one, waiting and retrying on error code 0xD0401834, and logging other failures through 0x00104164 and… |
| 00106358 | 24 | b | platform | - | Thin wrapper: makes supervisor call 0x2D and stores the returned word through the pointer it was given. |
| 00106370 | 24 | b | platform | - | Thin wrapper: makes supervisor call 0x35 and stores the returned word through the pointer it was given. |
| 00106394 | 8 | b | platform | - | Thin wrapper: makes supervisor call 0x0A and returns. |
| 0010818C | 24 | b | platform | - | Atomically stores 1 into the word at r0 with an ldrex/strex loop, ignoring the old value. |
| 00108630 | 4 | b | platform | - | Entry that falls into the next function (no return of its own): callers run 0x00108634 too. With 0x00108634: one IPC request (header 0x00010082, svc 0x32) on the service handle at 0x0071679… |
| 00108634 | 76 | b | platform | - | One IPC request on the service handle at 0x00716798 (header 0x00010082, svc 0x32), returns the reply word. |
| 00108784 | 56 | b | platform | - | Sends a fixed IPC request on the handle given (header word 0x00010800 in the thread buffer, 0x80 bytes copied from the second argument) and returns the reply word when the call succeeds. |
| 0010961C | 20 | b | platform | - | Returns the lock address (the pointer at +0x3c plus 0x10) when that pointer is set; otherwise does nothing. |
| 00109698 | 20 | b | platform | - | If the pointer at +0x3c is set, releases it through 0x0010EEE0. |
| 0010A7BC | 200 | b | platform | - | Waits until a shared state word is free and claims it with an ldrex/strex compare-and-swap when it reads 0, calling the wait helper 0x0010BE9C while it is busy. |
| 0010A938 | 84 | b | platform | - | Atomically negates the word at r0 with ldrex/strex; if the result is above 1, calls the wait wrapper 0x0010BE9C with the lock address. |
| 0010A98C | 112 | b | platform | - | Error reporter: when the flag read at fixed address 0x1FF80014 or the global at 0x00716118 is set, or the error bit is set in its argument, it records the failure through 0x00102550; otherw… |
| 0010AC24 | 48 | b | platform | - | Records a failed result: writes the failure value and the caller's address into a fixed global block tagged 0xCACA, then tail-calls the report routine at 0x00104560. |
| 0010AF18 | 12 | b | platform | - | Returns a literal word (a global address passed on to the IPC call of 0x003E35E0). |
| 0010BE9C | 24 | b | platform | - | Thin wrapper: loads two stack arguments into r4 and r5 and issues svc #0x22. |
| 0010BFD4 | 40 | b | platform | - | Takes a counter atomically with an ldrex/strex loop: a positive value is negated (taken), and a non-positive value only clears the exclusive monitor. |
| 0010C0B8 | 8 | b | platform | - | Entry that falls into the next function (no return of its own): callers run 0x0010C0C0 too. Adds 0x10 to its argument (the lock inside a structure) and then takes the recursive lock there. |
| 0010C0C0 | 56 | b | platform | - | Takes a recursive lock: when the current thread (read from the TLS register) is not the recorded owner, it acquires the lock and records the owner, then increments the depth count. |
| 0010C160 | 32 | b | platform | - | Lock release: decrements the count at +8; when it reaches zero, clears the owner at +4 and calls 0x0010A938 to wake waiters. |
| 0010C180 | 56 | b | platform | - | Acquires the kernel handle at [r0] once: when the byte at +4 is zero, it waits on the handle with svc #0x24, reports a failure through 0x0010A98C, and sets the byte at +4 to 1. |
| 0010C1B8 | 8 | b | platform | - | Entry that falls into the next function (no return of its own): callers run 0x0010C1C0 too. Sets r0 to 0 and then runs 0x0010C1C0 (calls the callback at 0x0071495C once, then svc 0x3C). |
| 0010C1C0 | 80 | b | platform | - | Calls the callback stored at 0x0071495C once (clearing it first), then svc 0x3C. |
| 0010D0EC | 8 | b | platform | - | svc 0x3C wrapper. |
| 0010DA24 | 24 | b | platform | - | Reads the 64-bit system tick (svc #0x28) into the object it is given and returns that object. |
| 0010DEB0 | 28 | b | platform | - | Initializes a lock object: atomically sets its first word to 1 via 0x0010818C, then zeroes the words at +4 and +8. |
| 0010E294 | 16 | b | platform | - | Reads the per-thread pointer from the CP15 thread-ID register and returns the word at that thread's slot index [r0]. |
| 0010E3C4 | 352 | b | platform | - | Copies n bytes forward from source to destination (C runtime memcpy), with word-aligned block copies and byte/halfword tails. |
| 0010E524 | 172 | b | platform | - | Forward copy helper for a destination one byte off a word boundary: keeps the first byte and shifts source words by 8 bits to realign them. |
| 0010E5D0 | 156 | b | platform | - | Forward copy helper for a destination two bytes off a word boundary: keeps two bytes and shifts by 16 bits to realign. |
| 0010E66C | 224 | b | platform | - | Forward copy helper for a destination three bytes off a word boundary: keeps three bytes and shifts by 8 and 24 bits to realign. |
| 0010E74C | 372 | b | platform | - | Copies n bytes from one buffer to another, backwards when the ranges overlap (C runtime memmove); the non-overlapping case branches to the forward copy FUN_0010E3C4. |
| 0010E8C0 | 172 | b | platform | - | Backward copy helper for a destination one byte off a word boundary: shifts words by 8 bits, walking from the end. |
| 0010E96C | 156 | b | platform | - | Backward copy helper for a destination two bytes off a word boundary: shifts by 16 bits, walking from the end. |
| 0010EA08 | 224 | b | platform | - | Backward copy helper for a destination three bytes off a word boundary: shifts by 8 and 24 bits, walking from the end. |
| 0010EEE0 | 8 | b | platform | - | Adds 0x10 to its argument and tail-calls the lock release 0x0010C160. |
| 0010FB48 | 100 | a | 134-C | - | Pops the first entry off a free list (head at +0x24) under the lock at +0x30, counts it at +0x2C, passes it to 0x0010F8B8 when the flag at +0x14 bit 0 is set, and returns it (zero when the… |
| 001103B0 | 192 | b | platform | - | Initializes an object: stores its first argument at [r0], zeroes the fields at +0x20 to +0x2C with ldrex/strex loops, sets two halfwords to 0x7FFF, and calls 0x0010DEB0 on the member at +0x… |
| 001104E4 | 556 | b | platform | - | Signed 32-bit divide returning the quotient in r0 and the remainder in r1 (restoring shift-and-subtract loop with sign handling); C runtime. |
| 00111A20 | 68 | b | platform | - | Formatting wrapper: calls the formatter at 0x0010013C into the buffer of its first argument, then clears the last byte when the output was too long or failed. |
| 00112D70 | 304 | b | platform | - | Appends a GPU memory record (block id, size, type and status words) to the object's 12-slot record table at +0x160, after releasing any record already in that slot through 0x1138EC. |
| 001138EC | 268 | b | platform | - | Releases the GPU memory record for block id r1: clears its flag byte, clears the matching slot in the 12-slot table at +0x160, and resets the table words when no slot is left in use. |
| 0011629C | 240 | b | platform | - | C runtime string compare (strcmp/strncmp-style) with a word-at-a-time fast path; returns the difference of the first unequal bytes, or 0. |
| 001164C4 | 16 | b | platform | - | Byte-fill helper: replicates the low byte of r2 across a word and jumps to the common fill loop at 0x001164F8, a memset-style routine. |
| 001164F4 | 64 | b | platform | - | Zero-fills a buffer of n bytes (memset to 0), aligning the start first. |
| 0014A6A4 | 104 | a | 134-C | - | Stores its arguments into the object at +0x14 and +0x18, calls the shared singleton helpers and the setup at 0x0014A728, then tail-calls 0x004C3914; what the object is is not clear. |
| 0014A728 | 236 | a | 134-C | - | Creates three sub-objects in the object at +0x1000 (at +0x1128, +0x112C and +0x1130) from block sizes 0x110, 0xB4 and 0xB8, runs their constructors (0x003AE8B8, 0x0025D488, 0x0034B2BC), and… |
| 0014A834 | 100 | a | 134-B | - | Lazy getter for a singleton: on first use it allocates 0x1144 bytes, builds an object at that memory, initializes it with FUN_0014AE80, and stores the pointer in global 0x00712468. |
| 0014A898 | 232 | a | 134-B | - | Tears down the singleton at global 0x00712468: clears it when it points at this object, releases two sub-objects at offsets 0x1000+0xEC and 0x1000+0xB0, frees them, and then frees this obje… |
| 0014A9B4 | 20 | a | 134-B | - | Stores its second argument at this+0x28 and forwards to FUN_0049F76C with the object held in global 0x00712F70. |
| 0014AE80 | 352 | a | 134-B | - | Initializes a large object at its argument: clears fields, creates sub-objects with vtables 0x006F54FC, 0x006F54DC, 0x006F7AC4, 0x006F7AB8, and calls FUN_0010BA78(60) with 0x10000; the mean… |
| 0014B1B0 | 36 | a | 134-A | - | Makes r0 the global object at 0x00712F70 if that global is empty, and sets its flag byte at +0x1AC to 1. |
| 0014CEE4 | 140 | a | 134-A | - | Constructor for a 0x228-byte object: runs 0x0049FE74, sets vtable 0x006C7CA8, zeroes fields from +0x1AC to +0x224, sets a list head at +0x10, and calls 0x0010BE38 through the address at 0x0… |
| 0014CF70 | 48 | a | 134-A | - | Destructor for the 0x228-byte object: sets vtable 0x006C7CA8, clears global 0x00712F70 when its byte at +0x1AC is set, then tail-calls 0x0049FF98. |
| 0019AB64 | 100 | a | 134-C | - | Creates the engine singleton on first use: allocates an 0xA80-byte block, initializes it through 0x0019AF4C, and creates an 0xA8-byte object with vtable 0x006EF62C, storing both pointers in… |
| 0019ABC8 | 92 | a | 134-C | - | Destructor for the engine singleton: sets vtable 0x006EF62C, clears the singleton pointer at 0x007124F0+4 when it is this object, frees the block through 0x00100950 with the no-op callback… |
| 0019ACC8 | 136 | c | 134-C | - | Once, when the pointer at +0xA78 is empty, sets up the sub-object at +0x600 with defaults and allocates a 0x1000-aligned buffer (size from 0x003E41D0) into +0xA74 and +0xA78; what the buffe… |
| 0019AF4C | 256 | a | 134-C | - | Initializes the 0xA80-byte singleton: builds an array with constructor 0x0038F438 (arguments 0x190 and 4), zeroes flags and counters, sets up four entries (0x004981A4 and 0x0048F4A4), and s… |
| 001E06D0 | 1060 | a | 134-B | - | Builds one of up to five named records (the index in r1 picks the case), formats a 108-byte name for it, creates the record through FUN_001E1228 and stores it in a table at this+0x1C00+0x3D… |
| 001E1228 | 720 | a | 134-B | - | Creates a record object: copies its input fields, allocates a buffer of at least 0x50000 bytes (sized from the slot +0x3C query when a second object is given) and builds sub-objects around… |
| 001E26CC | 84 | a | 134-C | - | Looks up the node at the object plus its offset stored at +0x1C, within the list at +0x10, and if found removes it and decrements the count at +0x18, all under the lock at +0x30. |
| 0025B1B4 | 368 | a | 134-D | - | Fills two parameter blocks (at +0x6c and +0x74) with fixed integers and floats, builds two objects through FUN_00493800 in modes 5 and 6, and checks each object's size against 0x34800 befor… |
| 0025B324 | 116 | a | 134-D | - | One-time setup (guarded by the byte at +0xd8) that makes a 0x34800 (214,016-byte) object through FUN_0010B954(268,ported), stores it at +0x64 and runs FUN_0025B1B4 on it; what the object is… |
| 0025D488 | 108 | a | 134-C | - | Creates an engine object of type 0x12 through the base constructor 0x0025D640 (size argument 0x2800), sets its vtable to 0x006D6928, and clears its word at +0xB0. |
| 0025D640 | 160 | a | 134-C | - | Base object constructor: runs the base init through 0x0049BEAC, sets vtable 0x006D6988 and its second table at +0x18, zeroes the fields from +0x8C to +0xAC, and clears two 52-byte blocks th… |
| 0025D6E0 | 4 | a | 134-C | - | Entry that falls into the next function (no return of its own): callers run 0x0025D6E4 too. It is the destructor 0x0025D6E4 entered one instruction early. |
| 0025D6E4 | 128 | a | 134-C | - | Destructor for the object with vtable 0x006D6988: when its flag byte at +0x8C is set, it removes the object from the list at global 0x007125B0, runs its shutdown (virtual slot +0x24, or 0x0… |
| 00293C24 | 76 | a | 134-C | - | Allocates and constructs two blocks: one with constructor 0x004E9534 (arguments 0x1604 and 3), and a smaller one through 0x0010BE38, then returns the main block after a call to 0x0058FB00. |
| 00297AD8 | 364 | b | platform | - | Reads the console's system settings (language and other config bytes and words) into the object's fields and two string fields, with the string defaulting to "US_English". |
| 00297C44 | 484 | a | 134-B | - | Constructs a named object: stores its name and two 32-byte name buffers, sets up a list sentinel and FUN_00110490(84) on the object, and zeroes six words far into it. |
| 00320EBC | 8 | a | 134-D | - | The volume ramps' delegate target: hands the object's first word (a sound player) and the ramp's new value, left in s0, to the volume setter 0x00407F88 (ported). Corrected by ALBW-138: there is no fixed argument; the value is the float in s0. |
| 00320F90 | 968 | a | 134-D | - | Builds three arrays at this+0x16c, +0x180 and +0x194 with a slot for each sound player (the count at +0x1c): a volume ramp, the player (0x00588A64), and a sead delegate (vtable 0x006F7BCC) that the ramp calls. Corrected by ALBW-138: the two words at 0x006A36C8 are the delegate's pointer to member {0x00320EBC, 0}, not floats; the arrays are made once (its one caller is 0x004EC564). |
| 0034B2BC | 128 | a | 134-C | - | Creates an engine object of type 0x13 through the base constructor 0x0025D640, sets its vtable to 0x006E30F8, clears the flag bytes at +0xB0 and +0xB1 and the halfword at +0xB2, and sets th… |
| 0034B33C | 4 | a | 134-C | - | Forwards straight to the destructor at 0x0025D6E4. |
| 0038F438 | 24 | a | 134-C | - | Creates an object through 0x0049481C and sets its vtable to 0x006E6E20. |
| 003AE8B8 | 244 | a | 134-C | - | Constructs a "World" object: builds its base through 0x0025D640 with argument 0x2800, sets its vtables (0x006E8FB0 and 0x006F5988), stores the name "World" and default fields, then calls 0x… |
| 003AEAD8 | 40 | a | 134-C | - | Destructor for the "World" object (vtable 0x006E8FB0): sets its vtables, runs the base free 0x0049116C, then tail-calls the generic destructor 0x0025D6E4 on the enclosing object. |
| 003C7EEC | 640 | b | platform | F | Sends IPC requests that open a file-like object tagged "icon" and read a 0x36C0-byte block (the size of a 3DS SMDH, not checked), returning the object or zero. |
| 003C90F8 | 64 | b | platform | - | Packs its arguments into a four-word block and sends it as one IPC request through 0x003C9A84, after getting an object from 0x00561354. |
| 003C9278 | 192 | b | platform | - | Opens a service object: refuses arguments above 0x200 bytes with code 0xE0E046BF, otherwise sends the open request through 0x003C99A8, takes an entry from the pool at 0x0079CE10, and closes… |
| 003C9764 | 96 | b | platform | - | Sends an IPC request with header 0x080C00C2 carrying the given words, and copies the 8-byte reply to the output pointer when the result is non-negative. |
| 003C97C4 | 48 | b | platform | - | Sends an IPC request with header 0x080E0080 and three data words, and returns the reply word when the result is non-negative. |
| 003C99A8 | 116 | b | platform | - | Sends an IPC request with header 0x080201C2 and six argument words, and copies the returned handle to the output pointer when the call succeeds. |
| 003C9A84 | 88 | b | platform | - | Sends an IPC request with header 0x080200C2 carrying three words and a size, and copies the returned handle to the output pointer when the result is non-negative. |
| 003CC530 | 236 | a | 134-G | - | Loads one data block (its header gives entry counts and offsets) into the object's tables at +0x8c, +0x90, +0x94 and +0x294, then runs the GPU command builders 0x3CD0F0 and 0x3CC61C and sto… |
| 003CC61C | 2520 | b | platform | G | Builds the large PICA200-style GPU command list from the object's per-entry records: marks unused slots with 0x1F1F1F1F, packs 4-bit attribute indices using the 0x76543210 and 0xFEDCBA98 pe… |
| 003CD000 | 240 | b | platform | G | Writes a 0xF0-byte block of PICA200-style command words (headers 0x0002025E, 0x00900251, 0x01D00200, 0x00010229, 0x00010244 with 0xEAD0FEAD filler); its second argument picks the first word… |
| 003CD0F0 | 420 | b | platform | G | Writes PICA200-style GPU command words for each entry counted at +0x8, packing per-entry attribute fields into 32-bit words with 0xF0000 byte-mask headers and filling unused slots with 0xEA… |
| 003CD294 | 76 | a | 134-G | - | Initializes a large engine object: sets its first words to 0 and -1, sets the byte at +0x298 to 3, zeroes words from +0x90 to +0x364, and clears 0x80 bytes at +0x12868 with a memset-style h… |
| 003CD328 | 40 | a | 134-G | - | Zeroes the pointer at r0, then constructs twelve one-byte elements after it with element constructor 0x676AF8. |
| 003CD3DC | 128 | a | 134-G | - | Initializes four small nodes through 0x3CD388, sets a type byte of 5 on the first, zeroes the link words, and stores back-pointers to the owning object. |
| 003CD45C | 88 | a | 134-G | - | Zeroes an 18-byte record at r0. |
| 003CD4B4 | 112 | a | 134-G | - | Fills an 18-byte record with default byte values (byte 0 = 1, bytes 5 and 14 = 3, bytes 6 and 15 = 0x0f, byte 9 = 1, the rest 0); not clear which setting these are. |
| 003CD524 | 100 | a | 134-G | - | Constructs a 13-byte record by running four element constructors (alternating 0x676AF4 and 0x676AF0) over runs of three one-byte elements at offsets 1, 4, 10 and 13. |
| 003CD588 | 456 | a | 134-G | - | Fills a table of six 0x18-byte records (each element constructed by 0x3CD524) with flag bytes and a halfword code from 0xC0 to 0xF8, then copies the six records into the output array at str… |
| 003CD764 | 48 | b | platform | - | Takes a counter atomically (ldrex/strex): a positive value is negated and 1 returned, otherwise 0. |
| 003CD8E0 | 8 | b | platform | - | Entry that falls into the next function (no return of its own): callers run 0x003CD8E8 too. Adds 0x10 to its argument and then takes the recursive lock there (0x003CD8E8, 0x003CD764). |
| 003CD8E8 | 68 | b | platform | - | Takes a recursive lock: records the thread (TLS) as owner through 0x003CD764 or counts one more. |
| 003D2360 | 60 | b | platform | - | Reads one byte of the console configuration (the top byte of the word returned for request 0x000B0000, using global 0x006B4784) through a service call and returns it. |
| 003D239C | 60 | b | platform | - | Reads one byte of a system setting through a service call (global 0x006B4780, request word 0x000A0002) and returns it. |
| 003D23D8 | 56 | b | platform | - | Reads a 0x1C-byte configuration block (request 0x000A0000) and copies its six words into the object. |
| 003D2410 | 128 | b | platform | - | Reads a configuration word (request 0x000D0000) under a lock, and when the call at 0x003C7EEC succeeds, returns whether that 16-bit value is at least the 16-bit value at 0x00703000+0x2C; wh… |
| 003D2490 | 156 | b | platform | - | Reads console configuration blocks (requests 0x000B0000 to 0x000B0003, two of them 0x800 bytes) into the object and stores two halfwords from the last read at +0x1004 and +0x1006. |
| 003D252C | 56 | b | platform | - | Reads a 0xC0-byte configuration block (request 0x000C0000) and returns bit 5 of its first word as 0 or 1. |
| 003D2564 | 60 | b | platform | - | One IPC request (header 0x00020000, svc 0x32); stores a reply byte through its argument. |
| 003D25A0 | 4 | b | platform | - | Entry that falls into the next function (no return of its own): callers run 0x003D25A4 too. With 0x003D25A4/0x003D2564: reads one byte of console configuration over IPC (header 0x00020000,… |
| 003D25A4 | 28 | b | platform | - | Reads one byte of console configuration through 0x003D2564 and returns it. |
| 003DBB54 | 40 | a | 134-E | - | Initialises a 16-byte record with the same layout as the one at 0x003DC2BC: three words zero, bytes 0, 0xff, 0, 0. ALBW-138: nn::snd's DSP delay, made by the factory's kind 6; ported there (DspDelay). |
| 003DC2BC | 40 | a | 134-E | - | Initialises a 16-byte record: three words zero, a zero byte at +0xc, 0xff at +0xd, zero bytes at +0xe and +0xf. ALBW-138: nn::snd's DSP reverb, made by the factory's kind 5; ported there (DspReverb). |
| 003DFF78 | 304 | a | 134-E | - | Validates a request record against two float bounds and, when the flag at +0x56 is 1, an id check; then writes its scaled values (times 1000 through a magic-constant multiply, floats to int… ALBW-139: nn::snd FxDelay's parameters (SndFxDelay::setParameter), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 003E00A8 | 156 | a | 134-E | - | Constructor for an object: sets vtable 0x006EFD70, 250 at +4, floats at +8 and +0xc, clears its fields, and sets an entry count of 4 at +0x55 with its arrays cleared. ALBW-139: nn::snd FxDelay's constructor (SndFxDelay), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 003E0500 | 500 | a | 134-E | - | Recomputes this object's output values (the same kind of pow-curve scaling as FUN_0040CE44) and then zeroes the buffer at +0x28 (size at +0x2c) through FUN_001164F4. ALBW-139: nn::snd FxReverb's filter update (CpuReverbCore::update), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 003E0828 | 372 | a | 134-E | - | Validates a request record against float bounds, a per-slot kind byte at +0x104 and integer limits at +0xf0 to +0x100; when accepted copies the record into the slot at +4 and calls FUN_003E… ALBW-139: nn::snd FxReverb's parameters (SndFxReverb::setParameter), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 003E099C | 340 | a | 134-E | - | Constructor for an object (the 0x003E0 counterpart of FUN_0040D2DC): sets vtable 0x006EFD80, integers 60, 4000 and 100, floats, copies a table from 0x007A0694, sets the 0xBE0, 0xE60 and 0x8… ALBW-139: nn::snd FxReverb's constructor (SndFxReverb), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 003E35DC | 4 | b | platform | - | Entry that falls into the next function (no return of its own): callers run 0x003E35E0 too. With 0x003E35E0: GSP FlushDataCache of an address range (IPC header 0x00080082, via 0x003E3D74). |
| 003E35E0 | 48 | b | platform | - | GSP FlushDataCache(range) over IPC through 0x003E3D74 (header 0x00080082) with a handle read through 0x0010AF18. |
| 003E3D74 | 60 | b | platform | - | IPC request with header 0x00080082 (svc 0x32): the service call behind 0x003E35E0. |
| 003E40F4 | 220 | a | 134-C | - | Initializes a 0xDC-byte object: sets the word at +4 to 1, zeroes most fields, sets halfword 0xFDE8 at +0x20, sets several words to -1, and clears two blocks through 0x001164F4 and 0x0011049… |
| 003E41D0 | 156 | c | 134-C | - | Returns a memory size: if the field at +0x10 is set, it returns -1 for values of 3 or more and 0 otherwise; if not, it computes a size from fields and flag bits, takes the larger of two siz… |
| 00409F74 | 24 | a | 134-D | - | Returns the table entry for an index: clears the top byte of the index (the tag), then returns the table base at +0x1c plus index times 92 bytes. |
| 0040C8EC | 296 | a | 134-E | - | Validates a request record (two float fields against a constant and 1.0; an id check against two limits when the flag at +0x5e is 1), converts the value at its first word (times 1000, divid… ALBW-139: nw::snd FxDelay's parameters (NwFxDelay::setParameter), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 0040CA14 | 168 | a | 134-E | - | Constructor for an object: sets vtable 0x006F043C, the value 250 at +0xc, floats at +0x10 and +0x14, 0x10000 at +0x50, clears its arrays and sets an entry count of 4 at +0x5d. ALBW-139: nw::snd FxDelay's constructor (NwFxDelay), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 0040CE44 | 464 | a | 134-E | - | Recomputes this object's output values from fields +0xc, +0x10, +0x14, +0x18, +0x1c and +0x24 to +0x28, using pow-curve calls and float-to-int scaling, stores the results as integers, then… ALBW-139: nw::snd FxReverb's filter update (CpuReverbCore::update), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 0040D150 | 396 | a | 134-E | - | Checks an incoming request record: its four float fields must lie between a constant (probably 0) and 1.0 and its pointers must be set; when accepted it takes a free node from the list at +… ALBW-139: nw::snd FxReverb's parameters (NwFxReverb::setParameter), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 0040D2DC | 356 | a | 134-E | - | Constructor for an object of at least 0x110 bytes: sets vtable 0x006F045C, default integers 60, 4000 and 100, zeroes its fields, and sets the 0x0BE0, 0x0E60 and 0x0820 fields from table 0x0… ALBW-139: nw::snd FxReverb's constructor (NwFxReverb), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 00489CE0 | 36 | a | 134-B | - | Calls the object's virtual slot +0x4C with the argument when the object's flag byte at +0x4C is set and the argument is nonzero; otherwise returns 0. |
| 0048B7E4 | 48 | a | 134-A | - | Drains the list at +0x20 (sentinel at +0x1C), calling 0x0049F6F4 on each entry's +8 pointer until the list is empty. |
| 0048B814 | 164 | a | 134-B | - | Looks up a name in the list with its sentinel at this+0x10 and returns the matching entry's value at +8, or the default stored at this+0x34 when no name matches. |
| 0048B994 | 60 | a | 134-B | - | Releases a registration entry: when the pointer at +0xC is set it clears it, frees the node with FUN_0010F1F8(48) and decrements the count at this+0x18. |
| 0048BAB8 | 60 | a | 134-B | - | Releases a registration entry like FUN_0048B994, but decrements the count at this+0x30 instead of +0x18. |
| 0048BAF4 | 60 | a | 134-A | - | Clears a node's link word if set, frees the 48-byte node through 0x0010F1F8, and decrements the counter at this+0x24. |
| 0048BB48 | 372 | a | 134-B | - | Finds an entry by name in the list at this+0x28 (building the name with FUN_0049B570 when no key is given) and calls the found entry's virtual slot +0x14, or falls back to FUN_0048B814. |
| 0048BD40 | 156 | a | 134-B | - | Resets a registration node in a list: when it holds an entry it releases that entry, then links it into the list at global 0x0079DB90 and increments the count there. |
| 0048BFBC | 56 | a | 134-B | - | Destructor for a second named object (vtable 0x006F50C8): unregisters it through FUN_0048BAB8 when the manager at global 0x007153D0 is set, then frees it. |
| 0048C0C0 | 44 | a | 134-C | - | Releases the sub-object at +4 through 0x006766E8, and when the pointer at +0 is set, releases it through 0x0058FA08 and clears it. |
| 0048C144 | 72 | a | 134-C | - | Releases the pointer at +0 (through 0x0058FA08, then zeroed), then releases the 12-byte block at +4 through 0x006766E8 and 0x00676724. |
| 0048C7CC | 28 | a | 134-D | - | Destructor: sets vtable 0x006F5230, calls 0x004A1520 (ported free), then releases through 0x0058FA5C. |
| 0048C7E8 | 16 | a | 134-D | - | Destructor: sets vtable 0x006F5230, then 0x004A1520. |
| 0048C7F8 | 292 | a | 134-D | - | Gets a buffer for a handle object from its source object (virtual slots +0x1C, +8, +0xC, +0x3C), allocates its 0x1C-byte record and a buffer of the size needed, and fails (freeing it) when… |
| 0048C91C | 100 | a | 134-D | - | Releases a handle object: calls its source object (slot +0x14), frees the record and its buffer. |
| 0048C980 | 16 | a | 134-D | - | An effect holder's work buffer size: slot +0xc of its wrapper, which falls into nn::snd's size of the DSP reverb (0x003DBD0C into 0x003DBD18) or delay (0x003DB7B8 into 0x003DB7C4). Corrected by ALBW-138. |
| 0048CD04 | 8 | a | 134-D | - | Entry that falls into the next function (no return of its own): callers run 0x0048CD0C too. Loads the word at +0x30 of its argument and then runs 0x0048CD0C (adds an entry to the lists of a… |
| 0048CD0C | 260 | a | 134-D | - | Adds an entry to the lists of slot r1 (lists at +0x0C and +0x28 with counts at +8 and +0x34): attaches a new handle (0x0048C7F8) when the slot has none, asks its owner object (slot +0x24) a… |
| 0048D088 | 292 | a | 134-A | - | Constructor for a 292-byte object: sets vtable 0x006F52FC, builds sub-objects at +0x6C, +0x7C and +0x98 with vtables 0x006F5930, 0x006F5988 and 0x006F7800, and stores the parent in +0x28. |
| 0048D1B0 | 60 | a | 134-A | - | Destructor for an object with a sub-object at +0x6C: sets vtables 0x006F52FC and 0x006F5930, detaches the sub-object through 0x00490C38, frees it through 0x004A1520, then tail-calls 0x0049F… |
| 0048F99C | 248 | a | 134-C | - | Constructs an engine object: zeroes its pointers and counts, copies two defaults from table 0x00714EC8, sets float fields and byte-fill regions, and stores the three arguments at +0xF8 to +… |
| 004900D0 | 456 | a | 134-A | - | Base constructor: sets vtable 0x006F5814, initializes sub-objects at +0x6C, +0xBC and +0x10C through 0x001096AC, then sets sub-objects at +0x98, +0xE8 and +0x138 with vtable 0x006F7820. |
| 00490298 | 108 | a | 134-A | - | Destructor for the object with sub-objects at +0x10C, +0xBC and +0x6C: sets vtables 0x006F5814 and 0x006F5930, detaches each sub-object through 0x00490C38 and frees it through 0x004A1520, t… |
| 00490C38 | 112 | a | 134-A | - | Detaches an object: clears its handle at +0x3c and the handles reached through +0x14 and +0x18 (via 0x0057EA74), then empties the list at +0x10 through 0x0049FCE8. |
| 00490CA8 | 40 | a | 134-A | - | Destructor: sets vtable 0x006F5930, detaches the object through 0x00490C38, then frees it through 0x004A1520. |
| 004929B8 | 56 | a | 134-B | - | Destructor for a named object (vtable 0x006F5CE4): unregisters it from the manager at global 0x007153D0 when set, then frees it. |
| 00493250 | 316 | a | 134-B | - | Constructs a named object: stores a name string, creates sub-objects with 32-byte name buffers, and stores the given size rounded up to 32 bytes (or the two given values) at +0x4C and +0x50. |
| 0049338C | 56 | a | 134-B | - | Destructor for a named object: sets its vtable, unregisters it from the manager at global 0x007153D0 when that is set, then frees it. |
| 00493800 | 1420 | a | 134-D | - | Builds one of seven kinds of effect chosen by a number 0 to 6 (jump table); 7 and above only store the kind and parameters. ALBW-138: only kinds 5 (the DSP reverb) and 6 (the DSP delay) are ever asked for (its two calls are both in 0x0025B1B4, a scan of code.bin for branches and words naming it), and those are ported; kinds 0 to 4 (the processor-side effects) are never reached. ALBW-139: kind 0 goes where 7 and up go (records the kind and parameters) and is ported; kinds 1 to 4 build the processor-side effects (src/game/sound/cpu_effects.h) and still stop as not ported. |
| 0049481C | 48 | a | 134-C | - | Creates an object through 0x0049823C, stores the string "LHI" in its field at +0x170, and copies a 0x1C-byte block from 0x006A8A6C into it; what "LHI" names is not clear. |
| 0049484C | 4 | a | 134-C | - | Forwards straight to the destructor at 0x00498290. |
| 00494F60 | 156 | a | 134-G | - | Creates the global object at 0x00715190 on first use: allocates a 0x54-byte object through 0x0010CEE0, sets its first word to the value the disassembler shows as "0PI" at 0x006F6A00, adds a… |
| 00495030 | 80 | a | 134-G | - | Destructor: sets the first word to 0x006F6A00, and if this object is the global's sub-object at 0x00715190 clears that global and calls the global's slot 0; then frees the object through 0x… |
| 004950E8 | 72 | a | 134-G | - | Allocates an object through the helper at 0x10CF28 (literal 0x48F4 in r0), constructs it with 0x497E80 when the allocation succeeds, stores it at +0x20 of the caller's object, and tail-call… |
| 004952D0 | 40 | a | 134-G | - | Destructor: sets vtable 0x006F6A10, releases the 68-byte block at +0x20 through 0x0058FA5C, then frees the object through 0x004A1520. |
| 00496C18 | 164 | a | 134-H | - | Allocates four arrays for the object, sized from its count arguments: a 12-byte-element array at +0x7a0, an 8-byte-element array at +0x7a4, a 4-byte-element array at +0x7a8 and a 2-byte arr… |
| 00496CCC | 280 | a | 134-H | - | Builds three small GPU-side records: a 2-entry array through 0x496C18, float constants written into sub-structures at +0x278, +0x27c and +0x280, halfword values at +0x268, and three record… |
| 00496DE4 | 328 | a | 134-H | - | Copies three input lists (12-, 8- and 4-byte items) into the object's arrays at +0x7a0, +0x7a4 and +0x7a8, frees the old arrays through the stub 0x3E35DC, allocates new ones, then appends t… |
| 00496FEC | 252 | a | 134-H | - | Allocates a 0x22-byte table of halfword index values (1, 2, 3, 6, 5, 7, 4 in order), stores its pointer at +0x38F0 of the object, writes small constants at +0x38F4 and +0x38F8, and calls 0x… |
| 004970E8 | 2084 | a | 134-G | - | Engine setup for the game object: runs the block loader 0x3CC530 on two blocks, does about nineteen name lookups through 0x562DFC with string literals, builds trig-based and static float ta… |
| 0049790C | 192 | a | 134-G | - | Constructs twelve 0x70-byte records and twelve 0x14-byte records inside the object, zeroes a 0x150-byte block, and sets up twelve 60-byte sub-records with a float constant each. |
| 00497E80 | 688 | a | 134-G | - | Constructor for the large engine object: sets its vtable (0x006F6DBC), writes default values into a repeated 16-byte-pitch layout (one zero word, then four bytes 0, 1 or 2, 0xff, 0xff), the… |
| 004981A4 | 144 | a | 134-C | - | Attaches the object in r1 to the object in r0 (detaching any previously attached one and decrementing its count), and when r2 is nonzero copies two 0x20-byte blocks from it. |
| 0049823C | 80 | a | 134-C | - | Constructs the base part of the object at +0x10 through 0x0048F99C, sets its vtable to 0x006F6E2C, clears the pointer at +0x140 and the words at +0x148 and +0x14C, and sets the byte at +0x1… |
| 0049828C | 4 | a | 134-C | - | Entry that falls into the next function (no return of its own): callers run 0x00498290 too. It is the destructor 0x00498290 entered one instruction early (the address passed as the per-elem… |
| 00498290 | 76 | a | 134-C | - | Destructor: sets vtable 0x006F6E2C, detaches the object at +0x140 (decrementing its count at +0x154), then tail-calls the base destructor 0x004A1520. |
| 00498700 | 468 | a | 134-H | - | Constructs a static float table at 0x0074F948 (288 bytes) on the first call, guarded by the flag word at 0x0070BD2C and a once-call at 0x100174, and frees it through 0x10E3C4 when its first… |
| 004988D4 | 280 | a | 134-H | - | Fills a table of 36-byte records (cosine and sine values for r7 segments, plus end records) and, when the second argument is nonzero, writes halfword index pairs through 0x1104E4. |
| 004989EC | 300 | a | 134-H | - | Constructs a static float table at 0x0074F8B8 (144 bytes) on the first call, guarded by the flag word at 0x0070BD28 and a once-call at 0x100174, and frees it through 0x10E3C4 when its first… |
| 00498B18 | 836 | a | 134-H | - | Generates a mesh table: for each of sb rings and r4 segments it computes cosine and sine values through 0x59163C and 0x5909A0 and divides, writing 36-byte (9-word) float vertex records, the… |
| 00498E5C | 568 | a | 134-H | - | Fills a ring table of 36-byte float records from sine and cosine values over r2 segments, with two end-cap records, and writes halfword index triples through 0x1104E4 into a second output. |
| 00499094 | 52 | a | 134-G | - | Copies four words from two globals into the object at +0x14, +0x18, +0x1c and +0x20: three words read through the pointer at 0x006A8B44 and one through 0x006A8B40; what the globals hold is… |
| 0049B570 | 552 | a | 134-B | - | Splits a string at its '/' character (0x2F): finds the text around it with FUN_00691568 and copies the parts out into the destination buffer through FUN_0010E3C4(352). |
| 0049BB88 | 68 | a | 134-C | - | Seeds a random-number state at r0 from the four words given, or uses the built-in defaults (1, 0x6C078967, 0x714ACB41, 0x48077044) when all four are zero. |
| 0049BC44 | 44 | a | 134-C | - | Calls the object's virtual slot +0x18 on itself, then tail-calls its virtual slot +0x1C. |
| 0049BE50 | 76 | b | platform | - | Waits for the object's kernel handle (svc #0x24) when its state at +0x78 is neither 0 nor 4, then sets that state to 4 and the byte at +4 of the block at +0x7C to 1, and returns the state. |
| 0049C008 | 332 | b | platform | - | Destructor for a handle-owning object: sets vtable 0x006F751C, and unless the global at 0x00715430 registers it, unhooks its pending request, acts on its state (0x0049BC44, or waits with sv… |
| 0049CEC8 | 408 | a | 134-A | - | Fills an output array with one result per entry of the global count 0x0079E048, calling 0x0010B954 on each entry's object and skipping entries whose flag at +0x12 is set. |
| 0049D0D8 | 272 | a | 134-A | - | Inserts an entry into a list sorted by the priority byte at +0x61, first removing it from its current list and fixing the counters. |
| 0049D3D8 | 200 | a | 134-A | - | Makes a 112-byte record through handler 0x0057D87C from its arguments, fills its flag at +0x61 and words at +0x64 and +0x68, and appends it to the list at +0x5C when present. |
| 0049D4A8 | 716 | a | 134-A | - | Runs one object's update pass: fills two entry lists, calls the object's vtable slot +0x28, sets its state through 0x0049DA04 (states 2 and 4), then empties the lists. |
| 0049D774 | 200 | a | 134-A | - | Removes a node's children from the list at +0x14 recursively, then runs state 7 through 0x0049DA04 and, if that succeeds, empties the node's list and calls vtable slot +0x10 of each entry u… |
| 0049D83C | 72 | a | 134-A | - | Under the lock at this+0x20+4, calls 0x0049D774 on the entry r1 when the lock is taken, then releases the lock. |
| 0049DA04 | 472 | a | 134-A | - | Changes an object's state (byte at +0x60) to one of eight states through a jump table, doing the list moves and vtable calls of each state's entry and exit. |
| 0049E800 | 76 | a | 134-A | - | Tears down the global pair at 0x007165A0: calls the first object's vtable slot 0 and then its slot +8, clearing each pointer. |
| 0049F6F4 | 60 | a | 134-A | - | Calls the object's vtable slot +0x10, then if global 0x007153D0 is set passes the object on to 0x0048BAF4. |
| 0049F76C | 36 | a | 134-B | - | Calls the virtual slot +0x44 of its argument with the argument itself as this, then returns it. |
| 0049F838 | 140 | a | 134-A | - | Under the lock at this+0x5C+4, walks the slot count and, for each non-null slot whose flag byte at +0x54 is not 1, sets the flag to 1 and calls the slot's vtable slot +0x14; then releases t… |
| 0049F920 | 144 | a | 134-A | - | Sets up the per-slot flags for the count in 0x0079E048: marks each slot's byte at +0x10 as 1, sets its byte at +0x12 by comparing the index with the value at +0x58, stores the count at +0x5… |
| 0049F9C8 | 160 | a | 134-A | - | Sets a per-slot flag byte at +0x54 for slot index r1 (table at +0x44) and, if the slot was not already flagged, runs the slot object's vtable slots +0x18, +0x14 and +0x1C. |
| 0049FAD8 | 136 | a | 134-A | - | Destructor for a list-owning object: sets vtable 0x006F78DC, drains the list at +0x14 through 0x0049D83C, sets state 7, empties the list at +0x10, then frees the object through 0x004A1520. |
| 0049FCA8 | 64 | a | 134-A | - | Recursively clears a node's child list, zeroing each child's links and owner word. |
| 0049FCE8 | 88 | a | 134-A | - | Empties a list: unlinks the head with 0x0049FB60, clears each node's links through 0x0049FCA8, and clears the head. |
| 0049FE74 | 292 | a | 134-A | - | Constructor for an object of about 0x124 bytes: runs the base constructor 0x004900D0, sets vtable 0x006F793C, and builds sub-objects at +0x15C and +0x188 with vtables 0x006F5930 and 0x006F7… |
| 0049FF98 | 144 | a | 134-A | - | Destructor for the object with sub-objects from +0x15C: sets vtables 0x006F793C and 0x006F5930, detaches and frees the sub-object at +0x15C and three 0x50-byte sub-objects, then tail-calls… |
| 004A07BC | 36 | a | 134-A | - | Makes r0 the global object at 0x00714E58 if that global is empty, and sets the object's flag byte at +0xBC to 1. |
| 004A08BC | 108 | a | 134-A | - | Constructs a 0x124-byte object through 0x0048D088, sets its vtable 0x006F7A30 and fields at +0xBC and +0xC0, and allocates a 60-byte sub-object with vtable 0x006F5988. |
| 004A0928 | 96 | a | 134-A | - | Destructor for an object with vtable 0x006F7A30: frees its +0xC0 sub-object through 0x0058FA5C, clears global 0x007165A0 through 0x0049E800 when set, clears global 0x00714E58 when its flag… |
| 004A13D4 | 104 | a | 134-C | - | Builds the 256-entry CRC-32 lookup table (polynomial 0xEDB88320) at 0x0079D790 and sets the ready flag at 0x00714E80 to 1. |
| 004C3914 | 104 | a | 134-C | - | Returns the shared object in global 0x00711DE8, creating it on first use: allocates a 0x4DEC-byte block, builds a helper object with vtable 0x006F8040, and initializes the block through 0x0… |
| 004C3DC0 | 52 | a | 134-C | - | Destructor for the shared object (vtable 0x006F8040): when the global 0x00711DE8 holds this object, it clears the global's two words, then tail-calls the base destructor 0x004A1520. |
| 004C4268 | 252 | a | 134-C | - | Initializes the 0x4DEC-byte shared object: zeroes its first words, builds an array (arguments 0x40 and 0x20) with constructor 0x00320B3C, sets flag bytes, sets up sub-objects through 0x0029… |
| 004E9534 | 80 | a | 134-C | - | Constructor for the 0x1604 block: zeroes the words from +0x26C to +0x280, clears an 0x80-byte block at +0x40 through 0x00110490, and builds an array (arguments 0x40 and 0x20) at +0x560 with… |
| 004EC564 | 200 | a | 134-D | - | One-time setup of an object (guarded by the byte at +0x78) that builds sub-objects from +0x24 and +0x50, looks up ids through FUN_0057F260 and FUN_0041E1C4 into +0x10, sets +0x14, +0x18 and… |
| 004ECA48 | 924 | a | (root) | FGS | The TaskRoot prepare (slot +0x28, vtable 0x006ED7DC): builds the first task's world, see "What the prepare does". |
| 0056130C | 40 | a | 134-C | - | Returns the word at +4 of the object it is given; a zero there is reported first through 0x0010AC24 with tag 0xE0A046DA. |
| 00561354 | 40 | a | 134-C | - | Returns the word at +4 of the object it is given; a zero there is reported first through 0x0010AC24 with tag 0xE0A046DA. |
| 00562B24 | 568 | b | platform | G | Builds a PICA200-style GPU command block for a table: writes a 0xF0-byte block through 0x3CD000, writes header words (0x000f029b, 0x000f028f, 0x000f0280, 0x000f02cb, 0x000f02bf, 0x000f02b0,… |
| 00562D5C | 160 | b | platform | G | Writes a PICA200-style attribute block: header words with 0x7000000 and 0xFF0000 masks, 0xEAD0FEAD filler, and copies attribute data in 0x80-entry chunks through 0x110D44 (0x1fc bytes per c… |
| 00562DFC | 360 | b | platform | - | Looks up a name in the symbol table of a loaded data block (entries of an offset and a packed code; a name matches when it ends at NUL or "."), and decodes the code. The layout looks like t… |
| 0057D87C | 112 | a | 134-A | - | Runs one of three handler kinds stored in the block at r0 (kind byte 1, 2 or 3), passing r1, and returns the handler's result or 0. |
| 0057F260 | 368 | b | 134-D | - | Takes the object at this+0x220 and returns its interior pointer (+8) when a type test passes, choosing the test by the object's kind byte at +4 (0, 1 or 2); returns 0 otherwise. Corrected by ALBW-138: the data manager's open sound archive, nw::snd's; behind SoundLibrary::hasArchive (docs/fixes.md, FIX (A)), not ported. |
| 0058080C | 56 | a | 134-C | - | Searches the circular list whose head is the first argument for the second argument and returns its index, or -1 when it is absent. |
| 00588054 | 36 | a | 134-A | - | Writes the constant 0x00600000 into a table entry of the object at r1 (entry at +8 plus count times 20, word +4) and stores r0's +0x28 into r1+0x60. |
| 00588A64 | 36 | a | 134-D | - | Looks up an entry by index in the table on the object at this+0x24: returns 0 when the index is at or past the count at +0x1c, otherwise adds 0x04000000 to the index and passes it, with obj… |
| 0058FA08 | 68 | a | 134-C | - | Same as 0x0058FA5C: passes the pointer to the handler from the table at global 0x00715210 through its virtual slot +0x1C; does nothing for null or when no handler is found; what the handler… |
| 0058FA5C | 68 | a | 134-C | - | Passes the pointer to the handler looked up in the table at global 0x00715210 (through 0x0010E2A4) by calling its virtual slot +0x1C; does nothing for a null pointer or when no handler is f… |
| 005909A0 | 380 | a | 134-F | - | cosf (armcc's mathlib): the pi/4 and pi/2 reduction shared with sinf and tanf, 0x005919C4 for large arguments, then the cosine or sine polynomial by quadrant (docs/arm-arithmetic.md, "The float library"). |
| 00590EC8 | 1672 | a | 134-F | - | powf (armcc's mathlib): the special cases, log2(x) * 16 in two parts from tables, times y, then 2^(n/16) from tables; its tail is 0x00591550. Sets errno through 0x00100986 (docs/arm-arithmetic.md, "The float library"). |
| 00591550 | 236 | a | 134-F | - | Part of powf (0x00590EC8), not a function of its own: its tail, two steps of scaling for an exponent of 126 or more, or an overflow or underflow. powf's 1,672 bytes end here, and the tail pops d8 to d10, which only powf pushed. |
| 0059163C | 456 | a | 134-F | - | sinf (armcc's mathlib): the reduction shared with cosf and tanf, 0x005919C4 for large arguments, then the sine or cosine polynomial by quadrant (docs/arm-arithmetic.md, "The float library"). |
| 005919C4 | 324 | a | 134-F | - | Large-argument float reduction (Payne-Hanek style): multiplies the input against a table of 32-bit words at pc+0x131ff8 to get the reduced remainder, stores the quadrant at [r0], and return… |
| 0068821C | 56 | a | 134-A | - | Creates a 0x228-byte object through 0x0010CF28 and, if that succeeds, constructs it with 0x0014CEE4. |
| 006887E0 | 56 | a | 134-A | - | Creates a 0xC4-byte object through 0x0010CF28 and, if that succeeds, passes it to 0x004A08BC to construct. |
| 00688938 | 88 | a | 134-B | - | Destructor for an object with vtable 0x006F54DC: releases its registration node if it holds one, then frees it. |
| 00688A00 | 88 | a | 134-B | - | Destructor for an object with vtable 0x006F54FC: releases its registration node if it holds one, then frees it. |
| 0068950C | 4 | a | 134-B | - | Tail jump to FUN_004929B8, the named-object destructor. |
| 00689650 | 108 | a | 134-B | - | Initializes a 256-byte string object (buffer pointer at +4, capacity 0x100 at +8, zero terminator, vtable 0x006F6FAC) and formats the text into it. |
| 00689894 | 148 | a | 134-C | - | Copies a NUL-terminated string from the source object (read through its virtual slot +8, up to 0x40000 bytes) into the destination object, capping the copy at the destination's capacity min… |
| 0068AE90 | 80 | a | 134-A | - | Invokes a stored member-function delegate with the same layout and virtual-lookup logic as 0x0068AF80. |
| 0068AF30 | 80 | a | 134-A | - | Invokes a stored member-function delegate with the same layout and virtual-lookup logic as 0x0068AF80. |
| 0068AF80 | 80 | a | 134-A | - | Invokes a stored member-function delegate (object at +4, function word at +8, adjust word at +0xC): applies the this-adjust, does a virtual lookup when the low bit is set, then tail-jumps t… |
| 0068B020 | 80 | a | 134-A | - | Invokes a stored member-function delegate with the same layout and virtual-lookup logic as 0x0068AF80. |
| 0068B380 | 88 | a | 134-B | - | Invokes a C++ member-function pointer stored in its argument: loads the object and the function slot and tail-jumps to the target, through the virtual table when the low bit is set. (A memb… |
| 0068BB24 | 80 | a | 134-D | - | Invokes a stored member-function pointer (object pointer plus adjustment, with a virtual slot when the low bit is set) by tail jump; returns at once when the pointer is empty. |
| 00691568 | 388 | a | 134-B | - | Searches for the last occurrence of one string inside another and returns its index, or -1 when there is none. |
| 00691BD0 | 24 | a | 134-B | - | Truncates a string buffer: writes a zero at the last byte of the buffer (its size minus one). |

## The audio task's prepare, and the sound archive's open (ALBW-144)

Written 2026-12-17. The walk above stops at `0x0049D4A8` (createTask), whose call of the new task's prepare goes through
the task's vtable, so the walk never followed it. One task the root prepare makes is the AudioTask (factory
`0x006887E0`), and its prepare (`0x004A081C`) is where the sound archive is opened.

### The path

All on the Prepare Thread (priority 0x31), inside the root task's prepare:

1. `0x004ECA48`, the root task's prepare, calls createTask at `0x004ECB48` for the AudioTask.
2. createTask runs the task's prepare in place, with no message or wait between them (`TaskMgr::createTask` in
   src/game/sead/task_mgr.cpp, ported from `0x0049D4A8`). That prepare is `0x004A081C`.
3. `0x004A081C` takes the current heap and the task's +0x2C (the sound singleton's list object, Links109758, made
   by `0x00105DBC`; checked with its type test `0x0057F60C`). It makes the 0x3C-byte audio manager (`0x0049E74C`,
   kept in the pair at `0x007165A0`: the manager first, its +0x04 part second) and starts it (`0x0049E9DC`).
4. `0x0049E9DC` copies the list object's +0x04, +0x08, +0x0C and +0x10 into the manager's +0x14 to +0x20. It moves
   the list object's members into the manager's own list (+0x24, offset +0x30), emptying the list object's. It makes default parts where the list object has none:
   +0x14 over `0x0010B6E0`, +0x1C over `0x0010B64C`, +0x18 over `0x00493EAC`. Then, in order:
   - the framework part (+0x14, vtable `0x006E07F8`), slot +0x10: `0x00321368`, which starts nn::snd and nw::snd;
   - the archive player (+0x1C, vtable `0x006E0790`), slot +0x10: `0x0048EABC`, which returns at once;
   - the third part (+0x18, vtable `0x006F6778`), slot +0x08, given the manager: `0x0048CF50`;
   - **the archive holder** (+0x20, Archive1097A4, vtable `0x006F7064`), slot +0x10, given the manager:
     **`0x004991E4`**, called at `0x0049EB80`;
   - each list member's slot +0x14, given the manager and the heap: the singleton's +0x30 (vtable `0x006F5270`,
     `0x0048CB18`), then its +0x34 (vtable `0x006C7BC0`, `0x0048C6A0`);
   - the archive holder's slot +0x14 (`0x004992EC`); then the manager's +0x38 is set.
5. `0x004991E4` keeps the manager at the holder's +0x2C and falls into `0x004991F0`. That checks that the manager's
   +0x1C is the archive player (type `0x00727624`, test `0x0057E4A4`), takes the heap (the current one when none is
   given), and opens by the holder's kind byte (+0x04):
   - kind 1, the path at +0x20: `0x004959A8`;
   - kind 2, the memory at +0x28: `0x00495B14`;
   - kind 3, the path at +0x20: `0x00495834`.

   Each open is given the archive player's data manager (+0x140) and sets that manager's +0x220. The game uses
   kind 1: `0x00109790` sets the kind byte to 1 and the path to "rom:/World/Sound/Jack.bcsar".

So the "dispatcher at `0x004992A8`" named on ALBW-143 is the kind-3 tail branch of `0x004991F0`, not part of
`0x004990C8`. `0x004990C8` is slot +0x10 of the archive object that the kind-3 open makes (vtable `0x006F7024`), called
from inside that open.

### The other tasks the root prepare makes in place

createTask runs every task's prepare in place, so each task the root prepare makes adds a prepare the first walk
missed. There are three:

- **An input task (ALBW-147), made first, at `0x004ECAF0`.**
  - It is made through the framework's slot +0x14 (TaskMgr+0x20, vtable `0x006E0850`; `0x0048E670`), whose slot +0x38
    (`0x0048E718`) calls createTask.
  - Factory `0x006887A8` (0xDC bytes, constructor `0x0048D41C`, vtable `0x006F5360`), callback `0x0048D1EC`.
  - Its prepare, `0x0048D288`, sets up input through nn::hid.
  - 30 functions in no story, 4.4 KB.
- **The AudioTask (ALBW-145), at `0x004ECB48`:** this section.
- **TaskRender (ALBW-148), at `0x004ECCAC`, after `0x004EC564`.**
  - Its prepare is `0x0014BDE0`: about 116 KB in no story, not classed yet.
  - Inside it, `0x0014A168` makes 15 screen faders the same way. Their factories come from a table at `0x00796774`,
    which the static initializer `0x005A7CEC` fills. Every fader's prepare is the empty default `0x0049FA74`.

createTask's other caller `0x004EE6C8` and makeTask's other caller `0x0049D1EC` were not reached in these walks. The
walks don't resolve every virtual call, so that means not found, not "never".

### When it runs

**Before the Prepare Thread reaches `0x004EC564`.** The root prepare makes the AudioTask at `0x004ECB48` and calls
`0x004EC564` later, at `0x004ECBA8`. createTask runs the task's prepare in place, so plain program order on that one
thread is all that orders them: no wait, no message, no task state. The main thread (priority 0x30) is in its frame
loop all this time. The Prepare Thread runs whenever the main thread sleeps between frames.

**Evidence.**

- The disassembly of the functions named above.
- A run of the original in Unicorn, through startup_run.py and ctr_kernel.py, run past RUN_END. The watch hooks saw,
  on the Prepare Thread, in this order: `0x004ECA48`, createTask (returning to `0x004ECB4C`), `0x004A081C`,
  `0x0049E9DC`, `0x004991E4` (from `0x0049EB80`), `0x004991F0` and the kind-1 open `0x004959A8`.
- `0x004ECBA8` had not been reached when the open began.
- At the open, the manager's parts had the vtables listed above, read from memory.

What the run needed, none of it in the harness yet:

- The static initializers. The table is at `0x006FD2C0`, 1,230 offsets. Without `0x005B95F4` the tick rate at
  `0x00715458` stays 0, every frame's sleep is 0 ns, and the Prepare Thread never runs. Two entries stop in the
  harness (`0x005A39C8`, `0x005F30B8`).
- The input lock at `0x007A067C`, made free.
- The HID ring read `0x003E63E8`, answered empty.
- The kernel's config and shared pages (`0x1FF80000`), mapped as zeros.
- The framework part's start (`0x00321368`), skipped. nn::snd's and nw::snd's starts need the DSP.

Past the open, the run stops in the file read (`0x00499800` into nw::snd's file stream), because the harness has
no RomFS. So the open's own work and the steps after it were read in the disassembly only, not run. ALBW-143's
full-prepare test needs the same additions.

### What it reaches

The same walk as above, from `0x004A081C` and the slot targets read at the open (`0x00321368`, `0x0048EABC`,
`0x0048CF50`, `0x004991E4`, `0x004992EC`, `0x0048CB18`, `0x0048C6A0`, `0x00493EAC`). Two rules are tighter than the
first walk's:

- a vtable counts only when it is stored into an object (not into a global, such as the type tests' statics) and
  has at least two function slots, and it ends where another referenced vtable begins;
- fall-through counts only for functions with no return at all.

The walk finds 362 functions: 61 already native (3.8 KB), 29 class (a) (4,036 bytes, 3.9 KB), and 272 class (b)
(30,268 bytes, 29.6 KB).

Class (b) follows the boundary approved on ALBW-138: the archive, the archive player's library side, the sound heap
and the buses are nw::snd's, and the platform layer replaces them. It covers:

| what | functions | bytes |
|---|---|---|
| nw::snd (0x003F0000 to 0x0041FFFF) | 154 | 20,696 |
| nw::snd's archive reader (0x00569000 to 0x0056FFFF) | 53 | 3,212 |
| the three opens and the archive classes they make (`0x00495834`, `0x004959A8`, `0x00495B14`, `0x004990C8`, `0x00499174`, `0x00499800`, `0x004998AC`, `0x0049A68C`, `0x0049A8EC`, `0x0049A900`, their type tests and destructors), the sound heap's wrapper (`0x00495760`, `0x004957A8`, `0x00494510`, `0x004945B0`) and `0x0057F260` | 23 | 3,528 |
| nn's heap (`0x003E655C` to `0x003E6D50`), which the sound heap is built on | 12 | 1,112 |
| nn::snd | 13 | 288 |
| nn::fs, the SDK, the C library, and helpers reached only from nw::snd (`0x0056137C`, `0x0011038C`, `0x001110BC`, `0x00111EE4`, `0x00111EF0`) | 17 | 1,432 |

The opens sit beside `0x00495BD0`, the group load that 138 put behind `SoundLibrary`. They become one more call of
that interface; the platform's csar reader (src/platform/audio/csar.h) opens the player's Jack.bcsar.

Class (a), each read in the disassembly (the starred ones down to their calls only):

| address | bytes | what |
|---|---|---|
| 004A081C | 160 | The AudioTask's prepare: the current heap, the task's +0x2C checked as the sound list object, the audio manager made and started with it. |
| 0049E74C | 180 | Makes the audio manager once, in the given heap: 0x3C bytes, vtable `0x006F762C`, its +0x04 part built by `0x0010DA7C` with vtable `0x006F761C`. Kept at `0x007165A0`, the part at `0x007165A4`. |
| 0049E9DC | 540 | Starts the audio manager: copies the list object's parts and members, makes the missing parts, calls each part's start in the order above. |
| 0049F688 | 84 | Takes the first node off a list and returns it (null when the count at +0x08 is 0); `0x0049E9DC` moves the members with it. |
| 0049E92C | 176 | The manager's stop, once it has started (+0x38): the archive player's slot +0x14, the holder's slot +0x18, each member's slot +0x18, the framework part's slot +0x14; then +0x38 is cleared. |
| 0049EBF8 | 148 | The manager's destructor (vtable `0x006F762C`): its stop, then the parts it made itself deleted and cleared. * |
| 0049EC8C | 148 | A second form of the destructor, with the same steps. * |
| 004991E4 | 12 | Archive holder, slot +0x10: keeps the manager at +0x2C; falls into `0x004991F0`. |
| 004991F0 | 252 | Checks the manager's archive player, picks the heap, opens by kind (1 and 3 a path, 2 memory). |
| 004992EC | 8 | Archive holder, slot +0x14: falls into `0x004992F4`. |
| 004992F4 | 276 | Sets up the archive player from the holder's sizes (`0x0048EB80` when +0x10 is set, else `0x0048EB14`), then its sound heap of +0x0C bytes (`0x00495760`). |
| 00499408 | 4 | Archive holder, slot +0x18: returns at once. Never called; preserved. |
| 00321368 | 108 | Framework part, slot +0x10: `0x0048EF78`, then nn::snd's `0x003DDB5C` (with 1.0) and `0x003DE2D0` (with 0), then nw::snd's `0x004102BC` given `0x003DE120`'s answer (0, 1 or 2; any other leaves it). |
| 0048EF78 | 284 | Copies the framework part's settings into nw::snd's sound system parameters (+0x30 to +0x50) and sets +0x54. With +0x5C clear: its slot +0x3C (`0x003DE268`, nn::snd's start), then the library's size (`0x00408468`) into +0x20, a block of it into +0x1C, nw::snd's start (`0x00408030`) and +0x5D set. With +0x5C set: a user block sized by `0x0040854C` into +0x58 and handed over (`0x004084F8`), then the size and block, with no start. |
| 0048EB14 | 108 | Archive player setup without a user area: the archive's size (`0x0056A0D0`) at +0x130, then `0x0048EBE8`. * |
| 0048EB80 | 104 | The same with one. * |
| 0048EBE8 | 264 | Allocates the archive player's buffers (+0x120, +0x128, +0x138, +0x13C) at the library's sizes (`0x00569F3C`, `0x0056A0A0`) and sets the player up. * |
| 0048ED44 | 76 | Two nw::snd calls on a sound player (`0x00409F74`, `0x00407AB8`). * |
| 0048CB18 | 228 | The singleton's +0x30, slot +0x14: keeps the manager; allocates its work (+0x18) and an array of records (vtable `0x006F525C`). * |
| 0048C6A0 | 256 | The singleton's +0x34, slot +0x14: when the data manager holds an archive, sizes (`0x00408F50`), allocates (+0x14) and sets up (`0x00408EC4`) its library object, then joins it to the player (`0x00112364`). |
| 00112364 | 36 | The join at the end of `0x0048C6A0`. * |
| 00493EAC | 48 | The manager's default third part (0x10 bytes, vtable `0x006F6778`) over `0x0048CF5C`. |
| 0048CF5C | 20 | Its base constructor (vtable `0x006F52C8`). |
| 0048CF50 | 4 | Its slot +0x08 (the manager's call): falls into `0x0048CF54` (native), which keeps the manager at +0x04. |
| 00493EDC | 4 | Its slot +0x04: a branch to `0x0058FA5C` (native). |
| 00493D8C | 288 | Its slot +0x0C: checks the archive player, then `0x0048ED44` on a player. * |
| 0057EE84 | 36 | Its slot +0x14: true when its byte +0x08 is set, else `0x0057E050`'s answer. |
| 0057E050 | 116 | Asks each member of the manager's list (slot +0x2C): true at the first that answers true, false when none does. |
| 0058FA08 | 68 | Frees a block through the heap that holds it (`0x0010E2A4`, slot +0x1C). |

### Proposed stories

| story | KB | functions | what | entry points |
|---|---|---|---|---|
| 144-A | 3.9 | 29 | The AudioTask's prepare and the audio manager it starts: the archive holder's slots with the three opens behind `SoundLibrary`, the framework part's start (nw::snd's and nn::snd's starts behind it), the archive player's setup, the two members' starts, the default third part, and the teardown | 0x004A081C, 0x0049E9DC, 0x004991E4, 0x004992EC, 0x00321368, 0x0048C6A0, 0x0048CB18 |
| platform | (b) | - | The `SoundLibrary` calls 144-A adds, on the PC: open the archive (the csar reader on the player's Jack.bcsar; the players, the sound heap and the buses that 138's objects use), the sound system's start (the audio device), the player's setup sizes, the sound heap | - |

29 functions in one subsystem, called in one order from one place, so one story. Split in two it would fall below
3 KB. Its test runs `0x004A081C` in Unicorn on both sides with the singleton made (startup_sound), and hooks the
library calls and compares them in order, as startup_sound_prepare does. ALBW-143 then needs 144-A, and its
full-prepare test needs the harness additions listed under "When it runs".
