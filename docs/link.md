# Link

Link's code: the Player object (0x728 bytes, made by the factory 0x0060456C with the constructor 0x001DEA54) and what hangs off it. This page holds the harness
that every Link story tests with, then the parts ported so far, how Link is made, put at his door and taken out, with what of it is open ("Making Link"), and last what he does at every step
("Link's own frame").

## The harness

Link's functions mostly call out to code that isn't ported yet: the effect manager, his model, animations, the
sound. The harness tests one piece of Link's code at a time without any of that. The piece runs twice on the same
named state: once as the original's machine code in Unicorn (`tests/link/link_harness.py`), once as our port
(`tests/link/link_cli.cpp`, on `tests/link/link_world.h`). Every call the piece makes outside itself goes to a stub,
which prints a **tag** instead of running anything. The two printouts are compared line by line.

### A case

A case is a short script that both sides read:

    block Player Player              an object of a known type, zeroed (`block Sets EmitterSet 4` for an array)
    block State PlayerState
    set Player model @Model          a field: a hex word, f:2.25, a matrix as 12 comma-separated floats,
    set Player m3D4 f:2.25           @NAME or @NAME.I for a pointer to a block, or 0 (f:nan works too)
    ret stateLevel 2 1 1             what a stub answers, in turn; then 0 (or the stub's own default)
    slot S 6E6CF0 @State             the story's own commands (here: make an effect slot, then call its methods)
    call S update @Player
    dump                             print every field of every block

The output is one line per event:

- `T <stub> <args>` for each stub call. A pointer argument is printed as the block it points into: `Sets.1`, or
  `S+w1` for a field of one. A stack object prints as `L`, a string as `'text'`, and null as `0`.
- `R <hex>` for a value a call returns.
- `D <block> <field> <value>` for each field after a `dump`.

Since both sides print names rather than addresses, the original's 3DS pointers and our 64-bit ones compare equal.

### Naming the Player's state

A case names each object the code reads as a **block** of a **type**. A type lists its fields by name: on the Python
side as offsets into the original's object (`TYPES`, `add_type`), on the C++ side as members of our structure
(`LINK_FIELD`), with the same names in the same order. A field is named after the member it is in our port (`model`,
`flags`), or `m<offset>` while its meaning is unknown (`m3D4`).

The types every Link story meets:

| Type | What it is |
|---|---|
| `Player` | the Player itself. Fields so far: `m3D4` (a float, a height), `m3DC`..`m3E4` (a vector), `m3E8` (an angle), `model` (+0x600), `m614` |
| `PlayerState` | the Player's object at +0x40C, every effect slot's owner. `m28` is the value 0x00537B48 maps from 2..5 to 0..3 (else 4); `m2C` picks the +0x658 slot's set |
| `Player614` | the object at Player +0x614 (`m42`, a halfword; `m9C`) |
| `Model` | Link's model, opaque: only passed on to stubs |
| `Mtx34`, `Word` | a 3x4 matrix; a single word |

A story adds its own types and fields as it needs them, on both sides. A field of kind `-` is named only: a pointer
to it prints as `NAME+field`, but it isn't dumped (the lamp slot's callback object, whose own fields are listed
after it).

### Stubbing an outside call

On the original's side, add the function's address to the story's stub table:

    0x00537B48: H.Stub('stateLevel', 'p'),

The second argument says how the tag prints each argument register in turn: `p` a pointer, `i` a word, `s` a
sead::SafeString (its text), `n` a C string, `l` a stack object (`L`), `-` nothing. It can also be a function
`(world, regs) -> [strings]`, for a tag that shows what an argument points to (`createEmitterSet` prints the create
info's name, flags and byte). `fill=` writes what the function would write into memory. `default=` sets the return
value once the case's `ret` values run out: `'r0'` returns the first argument. `silent=True` skips the tag. The stub
for 0x00100174, sead's static guard, is silent, so the type objects are just made again on each check.

On our side, the port calls through a small host interface (for the slots, `EffectSlotHost` in
`src/game/player/effect_slots.h`). Each method's comment gives its address. The test program implements the interface
by printing the same tag and taking its answer from `World::retWord` or `World::retPtr`. When the function is ported,
the game implements the interface with the real call, and the tags stay as the test's record of what was called, in
what order and with which arguments.

What runs as the original rather than as a stub is whatever is small and self-contained: the matrix copy 0x001151EC,
the sine table lookup 0x00115154, the array constructor 0x00100118. Our side runs our ports of these.

## The effect slots (ALBW-214, ALBW-215)

`src/game/player/effect_slots.cpp`. The Player constructor makes a row of small objects at +0x630 onward. Each holds a
particle effect (an nw::eft emitter set), and each frame its update puts the effect on one of Link's joints. Every
slot's owner (+0x08) is the Player's object at +0x40C. The update is given the Player itself.

The base (0x002D43C8, vtable 0x006DD698) holds the current set at +0x04, the owner at +0x08, three words at +0x0C kept
from the set's first emitter at the create (0x002D42E8), and a stop byte at +0x18. Its virtual calls:

| Slot | Address | What it does |
|---|---|---|
| 0 | per class | sead's type check: the class's own type object, then the root's (0x0072680C) |
| 2 | 0x002D4388 / per class | create: nothing in the base |
| 3 | 0x002D4390 | clear: forgets the set |
| 4 | 0x002D438C / per class | update: nothing in the base |
| 5 | 0x002D429C | gives a value to every emitter of the set (0x004CF5DC) |
| 7 | 0x002D433C | gives every emitter back kept word k |

Each create follows one pattern: 0x002C2C9C fills a 0x40-byte create info from an effect in the effect table
(`[0x00711010]+0x10`). Then bit 0 of +0x18 and the byte +0x1C are set, and 0x002C2D00 makes the set. Each update sets
bit 30 of the set's +0x164, copies a joint's matrix into the set's +0x80, and updates the set (0x004CEAF0).

The slots at +0x630 to +0x690, by vtable:

| At | Vtable | Effect | What's special |
|---|---|---|---|
| +0x630 | 0x006E6CF0 | +0x1C to +0x28 | four sets, one per level 0x00537B48 answers. The others fade (0x004CF478), and none is placed at level 4. The level is asked again for each step |
| +0x634 | 0x006E88C4 | +0x2C | joint 0x0053ED3C |
| +0x638 | 0x006E8914 | +0x30 | joint 0x0053ED3C |
| +0x63C | 0x006E7FC0 | +0x34 | joint 0x0053ED3C |
| +0x640 | 0x006E495C | +0x38 | joint 0x0053ED74 |
| +0x644 | 0x006E6CA0 | +0x3C | the arrow. It sits at the bow slot's (+0x640's) "Arrow_pos" emitter, at the height of the Player's +0x3D4 plus a half, turned by the Player's angle (0x004D8AEC). Where it is placed is kept at +0x24 |
| +0x648 | 0x006E7F98 | +0x40 | the hammer's: "HammerA" as the create info's name |
| +0x64C | 0x006E893C | +0x4C | "Tornado_Attack": a model animation (0xA8 bytes) stepped and applied while the set is alive and the slot not stopped |
| +0x650 | 0x006E8F7C | +0x50 | the hookshot's "hook" emitter, kept at +0x1C |
| +0x654 | 0x006E9904 | +0x54 | "Boomerang_Wait": an animation like the tornado's, its frames reset to the start at the create |
| +0x658 | 0x006E7FE8 | +0x44, +0x48 | two sets, picked by the owner's +0x2C (2 to 5, else the first). The others fade when they're there. The +0x614 object's +0x9C goes to the set's +0x74, +0x78 and +0x7C |

| +0x65C | 0x006E9954 | +0x58 | the lamp's, below |
| +0x660 | 0x006E992C | +0x5C | joint 0x0053ED3C |
| +0x664 | 0x006E7F48 | +0x60 | the bottle's: a "Bottle" animation like the tornado's, but bound with 0x00169608 to the resource at +0x1EC of the Player's profile (0x0019B04C). The create calls 0x004CEA18 on the new set with (1, 1), puts the first frame back to the start and steps it once. The update steps and applies it while the set is alive, without the stop byte check the others have |
| +0x668 | 0x006E58B8 | +0x64 | joint 0x0053ED3C |
| +0x66C | 0x006EA6D8 | +0x68 | joint 0x0053ECB4 (the model's +0x88) |
| +0x670 | 0x006E9DD4 | +0x6C | joint 0x0053ED3C; the create sets bit 19 of the new set's +0x164 |
| +0x674 | 0x006EAA68 | +0x70 | as +0x670 |
| +0x678, +0x67C | 0x006EA700 | +0x74 or +0x78 | one class made twice, its byte +0x1C 1 at +0x678 and 0 at +0x67C. It picks the effect (1: +0x74) and the joint (1: 0x0053ED58, the model's +0xA0; 0: 0x0053ED14, +0x9C) |
| +0x680 | 0x006E88EC | +0x7C | joint 0x0053ED74. The constructor makes it twice and stores both here, so the first is lost (docs/discoveries.md) |
| +0x684, +0x688 | 0x006E6C78 | +0x80 or +0x84 | one class made twice, its byte +0x1C 1 at +0x684 and 0 at +0x688 (1: +0x80). A size springs (0x0014D994) from 0.8 while the set is alive: toward 0.8, then 0.56 from the 20th frame and 0 from the 50th, floored at 0.01 by comparing its bits as a signed word, so a negative size also becomes 0.01. When the set isn't alive the size goes back to 0.8. The size goes to the set's +0x74, +0x78 and +0x7C |
| +0x68C | 0x006E6CC8 | +0x88 | joint 0x0053ED3C |
| +0x690 | 0x006E7F70 | +0x8C | joint 0x0053ED3C |

Each joint getter returns the matrix of the joint whose index the model keeps at the getter's offset:
`model+0x10 -> +0x24 -> +0x14` is the array of matrices, 0x30 bytes each.

The Player constructor gives some of them starting values: -1 at the arrow's +0x20 and at the hookshot's +0x1C, the
pairs' side bytes, and 1.0 and 0 as the fading pair's size and speed (0x0014D9B4). It also gives the arrow slot the
bow slot, but only when that slot's type check passes for 0x006E495C. The harness's `slot` command does the same.

### The lamp's slot

The lamp (0x006E9954, 0x60 bytes, the "Kandelaar_Attack" animation, its resource at the table's +0x428) swings its
effect. The slot holds an emitter callback object at +0x1C (vtable 0x006EF844, then the slot, then the emitter it
answers for). The create marks the set's "Rot_jnt" emitter (bit 4 of its entry, `res+0x0C`, 0x40 bytes each) and
hands the set the callback (the set's +0x16C). When the set updates, it calls the callback (0x003B5790) for each
emitter. For "Rot_jnt", the callback turns the emitter's matrix round y by the slot's angle (+0x34) and keeps where
the emitter lands (+0x3C).

The update takes where the emitter moved since the last frame, turned into Link's facing (0x004D7F70 by minus the
Player's +0x3E8). The angle then chases the angle of that movement's (y + 0.2, z) (sead's atan, inlined), through
0x00324610: the speed takes a tenth of the gap, the angle moves by the speed, and the speed keeps 0.85 of itself. When
the +0x614 object's +0x42 is 1 and the length of the Player's +0x3DC changed by 0.01 or less since the last frame,
the up part counts five times. While the set isn't alive or the slot is stopped, the angle and its speed are 0.

In the harness, the set's update is a stub, so the callback doesn't run there. The case's `move X Y Z` gives where
the emitter is after the next update of a set that has a callback. The callback itself is tested apart
(`call S callback K`).

### Shadow Link

Two of these classes' code (0x006EA6D8's at 0x003C0128 and 0x006EAA68's at 0x003C1EEC) sits among Shadow Link's
states (EnemyShadowLinkStateFireRod and EnemyShadowLinkStateSandRod name themselves at 0x003C0FB8 and 0x003C1A7C).
Shadow Link doesn't make them, as far as the binary shows:

- Their vtables are referenced only in the Player constructor's literal pool (0x001DF418, 0x001DF420), and their
  functions only by those vtables.
- The constructor's one caller is the factory 0x0060456C. The only word holding that factory is at 0x005B8AC0, where
  it is registered under the profile 0x20 (the word at 0x006930E0).

The code more likely sits there because the game keeps an item's code together: the Fire Rod's and Sand Rod's slots
beside Shadow Link's Fire Rod and Sand Rod states. That is read from where the code sits; it is not checked. Whether
Shadow Link's actor (EnemyShadowLink) makes an actor of profile 0x20 is also not checked.

The tests are `link_slots_joint`, `link_slots_levels`, `link_slots_arrow`, `link_slots_anim`, `link_slots_hook`,
`link_slots_two_sets`, `link_slots_joint2`, `link_slots_pair`, `link_slots_fade`, `link_slots_bottle`,
`link_slots_lamp` and `link_slots_lamp_callback`.

## Link's small parts (ALBW-216)

`src/game/player/player_parts.cpp`. The Player constructor makes these before the effect slots. All but the slit
image are made only as far as their constructors; what they do is for later stories.

| At | Constructor | Vtable | Size | What it holds |
|---|---|---|---|---|
| +0x5F8 | 0x002D40FC | 0x006DD688 | 0x3C | a disposer of the current heap (0x0010DA7C with option 3); 600.0 and 1.0 at +0x10 and +0x14, the rest cleared (+0x2C is left as the heap gave it) |
| +0x5FC | 0x0031E4DC | 0x006E0744 | 0x38 | a disposer; the Player (+0x10) and the game's input singleton's +0x340, its third controller wrapper's +0x10 (+0x14) |
| +0x610 | 0x0038F174 | 0x006E6DA8 | 0x20 | a base (0x0035D69C, vtable 0x006E3FAC) holding the Player's +0x2CC at +0x0C, then the Player at +0x1C |
| +0x618 | 0x002D1348 | 0x006DD678 | 0x34 | a disposer; the Player's +0x614 object (+0x10), floats and bytes cleared |
| +0x61C | 0x002D4C30 | none | 0x3C | the slit image, below |

In the harness, a part's disposer joining its heap is a stub (`disposer`). On our side the test program stands in for
sead's IDisposer constructor and the heap's new[] (`heapNew`, `heapNewIn`), which answer from the case.

### The slit image

The slit image (`SlitImage`, 0x3C bytes, no vtable) is an effect from the table's +0x18 (a pointer to the effect's
resource, where the slots' entries are words) with a model animation named "SlitImage". It has a state machine on
main's StateMgr (src/game/common/state_mgr.h), its handlers in the table at 0x006A3340:

| State | Enter | Each frame |
|---|---|---|
| 0 cState_Sleep | 0x004D02B0: the set stopped (0x004CF864 with 0, -1; 0x004CF478 with 0, 0), its emitters hidden (0x004D02E8 clears bit 10 of each one's first halfword) | 0x002D46A4: nothing |
| 1 cState_FadeIn | 0x002D481C: the set started (1, -1; 1, 0), the first emitter's alpha 0 (0x004CF5B0), its emitters shown | 0x002D46AC: a frame further (+0x2C) until the fade's length (+0x30), then Active; the alpha the share done of 255, rounded up |
| 2 cState_Active | 0x002D4818: nothing | 0x002D46A8: nothing |
| 3 cState_FadeOut | 0x002D4868: as FadeIn's, the alpha 255 | 0x002D4760: as FadeIn's, then Sleep; the alpha 1 - 255 * the share done |

The share done is 0 before the first frame or with no length, 1 at the end, else the frames times the step at +0x34
(1.0 from the constructor). FadeOut's alpha is the original's slip that happens to work: 1 - 255 * the share, rounded
up and cut to a byte, wraps round to 257 - 255 * the share. So the fade runs from 249 or so down to 2 rather than 0, and
a fade with no length shows 1 for its one frame.

The constructor fills the effect's create info itself (two empty strings, the effect, bytes 1, 1, 1 and 0xC4) instead
of calling 0x002C2C9C. It sets bits 0, 16 and 19 of the new set's flags and stops it (0x004CF478). It fills the
animation's rate object itself rather than through 0x002C11E8, builds the machine and puts it to Sleep. Last, it starts
the animation at a random frame: a number from the input singleton's generator ([0x007124F0]+0x660, 0x00111A64) times
2^-32 times the first frame's end (+0x14), rounded up.

**Is it the wall merge's?** Not settled. What the binary shows:

- "SlitImage" is a resource of Link's own. It is listed at 0x005D648C with link, Link_anm, the swords, the shields,
  Bottle and Bell.
- SlitChange.bch is not the slit image's. It is loaded by another actor's class (vtable 0x006E9E90, its slot 7 at
  0x003BB774, which also binds four animations named from the table at 0x007128C0).
- The environment has PESlitFilter.bch and SlitChangeFirst.bch. Those go with crossing between the worlds at a
  fissure rather than with wall merging. That's going by the names; it isn't checked.
- What starts the fade isn't found. The only calls to the slit image's change of state (0x00663BDC) are from its own
  handlers and its constructor, so whatever starts FadeIn changes the state another way (not checked).

The tests are `link_slit_image`, `link_slit_image_states` and `link_player_parts`.

## Link's state machine (survey)

What Link is doing (standing, walking, swinging the sword, taking a hit, going through a door, talking) is one of 178
named states, run by the object at Player +0x614. Read from the code, not yet run; each claim below names the address
it was read at.

### Where the Player's frame goes

The Player's vtable is 0x006D1A88; its +0x1C, the slot nearly every actor overrides, is its per-frame update 0x001DE420
(calc). It returns early while Player +0x6BB is set (after a call to 0x002927A0 with its third argument 1), else
updates its parts in turn: the gauge (+0x5F8, 0x002D3CD4), the stick (+0x5FC, 0x0031E324), his movement (+0x604, 0x003426E4),
0x001DD1D8, **the state machine (0x002927A0 on +0x614, with the Player's +0x608)**, 0x00342C24, what can hit him (+0x608,
0x00361C34), 0x001DC9C8, the wall merge (+0x618, 0x002D12F8), the low-hearts warning sound, 0x001DCF58 and
0x002904F8 on +0x614. The Player constructor 0x001DEA54 doesn't use main's StateMgr (0x0010A794); the machine is
the game's own, below.

### The state machine (+0x614)

Made by 0x002933AC (968 bytes; vtable 0x006DA494). Its fields as far as read:

| Field | What it is |
|---|---|
| +0x10, +0x14, +0x18, +0x1C | the Player, then the Player's +0x5FC, +0x600, +0x604 |
| +0x40 | the previous state (a halfword, 0xFFFF at first) |
| +0x42 | **the current state** (a halfword, 0 at first: Wait) |
| +0x44 | frames in the current state (cleared on each change, counted by 0x002927A0) |
| +0x48 | a 0x1CC-byte buffer (allocated through 0x0010CF28) that holds the current **action**, one object per kind of state, built in place |
| +0x4C, +0x50 | the Player and the machine itself; each action's constructor is given +0x4C |
| +0x54 | an object 0x00377354 builds, with seven parts made after it |
| +0x84, +0x7F, +0x80, +0xC5, +0xC7, +0xC9, +0xCA | bytes 0x002927A0 and 0x002908B8 read and set (not named) |

**The state table** at 0x007111A8 (ported in `src/game/player/player_states`, ALBW-223): 178 rows of 0x10 bytes,
indexed by the state number. Byte 0 is the state's **kind** (0 to 24), byte 1 is 0 in every row; the halfword at +2
is a number per state (112 different values; 0x002927A0 tests it for zero at the end of a frame; what it is: not
checked); the word at +4 flags (bits 0x100, 0x200, 0x400, 0x800 and 0x1000 are tested in 0x002927A0 and 0x002908B8);
+8 the state's name, a sead::SafeString (its vtable 0x006F5988, then the text at +0xC). The kind, halfword and flags
are in the binary's data; the names are made at start-up by the static initializer 0x005C88D4 (6,296 bytes), which
also sets 0x00711198 to two -1 words, 0x007111A0 to two zeros and 0x0079654C to four SafeStrings naming layout panes
("N_ArrowT_00", B, L and R); no word in the binary names those statics but the initializer and the
arrows' destructor 0x00119DD4. The table's destructor is upstream's
`func_00119E0C.cpp`. The test `link_state_table` compares every row and the statics with the original's after the
initializer runs.

**The kinds' table** at 0x006A33C8: 25 C++ member-function pointers (word, then adjustment), one per kind; each is a
7-instruction function (0x006541A4 to 0x00654444) that builds that kind's action in the +0x48 buffer, given +0x4C.
Each action has its own vtable: +0x08 is called when it is left, +0x10 when a state is entered (with the old and
new state numbers and the parameters), +0x14 each frame (with the state number). +0x18, +0x1C and +0x20 are empty in
the base (0x002D5A34, 0x002D57F8, 0x002D5AD8) and some kinds override them. +0x1C is asked once a step, just before he is placed
("What is shown of him"), and one kind alone has it: kind 1, damage (0x003647C4), which holds him where the thing that has him wants him, in states 0x22, 0x23 and 0x26.

**A change of state** is asked for through 0x002D55D0: it writes the wanted state at the action's +4 as a halfword
(-2 there means none; a number from 0xFFFFFFFE up asks nothing) and returns the action's +8, a parameter block of
32 bytes the asker fills (words, floats and bytes, by request; ours is `RequestParams`, little-endian, read and
written through its accessors by offset). 0x002908B8 (1,520 bytes) carries it out when the frame's work is done: if the new
state's kind differs from the current one, the old action's destructor (its vtable +0x08) runs and the new kind's
action is built; then the animations start, +0x10 runs with the change, +0x40 takes the old state, +0x42 the new,
+0x44 is cleared. Between states of the same kind, the action carries on (Wait to Move keeps kind 0's object). The
change itself leaves the request at +4: 0x002D5320 clears it (and the parameters), called from 0x002927A0 and
0x0028F370.

**Each frame** (0x002927A0, 3,048 bytes; ported in ALBW-225, below): a pending request (+0x48's +4 not -2) goes
straight to the change; otherwise dying, a fall or a hit may ask for a state, and if none does, +0x44 counts up and the
action's +0x14 runs. Then 0x002908B8, then the end-of-frame work.

### The machine as ported (ALBW-224)

`src/game/player/state_machine`: the constructor (0x002933AC), the request (0x002D55D0), the action base (0x002D5C70)
and the change (0x002908B8). The tests are `link_machine_build`, `link_machine_request`, `link_machine_change` and
`link_machine_anims`.

- **The action** is a std::variant over the 25 kinds in a block of the heap, where the original has a 0x1CC-byte
  buffer (FIX (A), docs/fixes.md). A change of kind destroys the old action, then builds the new one, then enters it,
  in the original's order; the tests trace the original's own destructors, constructors and enter handlers and compare.
  On the original's side a kind's constructor runs as the action base and sets its vtable; its own fields belong to
  that kind's story.
- **Until a kind is ported** it is a stand-in: in the game, building, leaving or entering it stops the program
  (notPorted) at that kind's constructor, destructor or enter handler. Only the tests set the log that records them.
- **The action base** keeps the Player and the machine (+0x28, +0x2C), pointers to the Player's +0x3D0 (the position),
  +0x3DC, +0x59C, +0x3E8 (the angle), +0x5AC and +0x620, the Player's parts at +0x5FC to +0x608, and the angle twice
  as it was (+0x58, +0x5C).
- **The constructor** makes seven parts (0x001663BC, named in Shift-JIS "カメライベント", camera event; then 0x002FCDA0,
  0x00502E5C, 0x001B687C, 0x002FDFE8, 0x00230174, 0x002FCFC8), each only if its allocation succeeded, through
  StateMachineHost (below, "The seven events that can take Link over"). Most of the machine's floats start at 0.0 (the word at
  0x0029375C); +0x9C is 1.0 and +0xB4, +0xB8 are 0.5. It writes itself into the first word of both animation
  channels of the Player's +0x600 object (+0x3C and +0x5C).
- **What the change decides:** +0x84 by the new kind and state (flags 0x200 and 0x400, +0x7C, +0xC9, the kind 23
  items by their first parameter, kind 24 from +0x160); the animation from the row's halfword (0x0053F7CC's when it
  is 0, -2 for 0x12 when the +0x3C channel already plays 0x12); for Move, the walk (7) or the run (10) by the
  sword part's +0x24 times 0.0855 (0.095 when the Player's +0x5B0 is 1.0), times an actor's rate when the Player's
  +0x620 is set; and the blend frames (0 from kind 2 or from state 0x11, 20 from 0x84 or 0x88, 3 to state 5, 5 to
  0x4B, 1 to 0x17 and 0x51, else 6). The run is chosen when the rate's bits, as a signed word, are above 0.065's: the
  same as comparing the floats, except that a NaN with its sign clear counts as a run.

### The seven events that can take Link over (ALBW-431)

An event holds the game while something plays out (docs/world-frame.md, "The events"). Seven of them are Link's own, made with his state machine and
kept as long as it is, whether they are ever used or not. `src/game/player/player_events` makes them, in this order; each is null when the heap had no room for it.

| at | made by | bytes | table | what it is for | built on | rank |
|---|---|---|---|---|---|---|
| +0x60 | `0x001663BC` | 0x108 | `0x006C88BC` | the camera goes somewhere and comes back; its maker is handed the name "カメライベント", camera event | itself | 0 |
| +0x64 | `0x002FCDA0` | 0xB0 | `0x006DE704` | some frames pass | the actors' event | 0 |
| +0x68 | `0x00502E5C` | 0x334 | `0x006EE364` | he goes down | an event with its own talk | 11 |
| +0x6C | `0x001B687C` | 0x10C | `0x006CEE60` | he gets a thing and holds it up | the camera's | 7 |
| +0x70 | `0x002FDFE8` | 0x84 | `0x006DE7F0` | a way in (docs/world-frame.md, "The event of a way in") | the plain event | 7 |
| +0x74 | `0x00230174` | 0x28C | `0x006D3A4C` | the bell: he rings it, picks a place and is flown there | the camera's, with a talk in it | 1 |
| +0x78 | `0x002FCFC8` | 0x2F8 | `0x006DE740` | talks of his own, by a number at +0x2CC; its answers tell 5 to 10 apart. Which talks they are isn't traced | an event with its own talk | 11 |

- **The thing got** makes a heap of its own as it is made: "GetMdlHeap", 0x4000 bytes of the current heap, for the thing's model. With no room for it the event is there all the same, with no
  heap. While it runs, the effects of the group 8 stand still (`0x001B6840`, `0x001B681C`), and its camera waits until it is told where to look. It is one of those that start at once, in the middle of whatever asked (+0x12).
- **The bell** has seven states, named in the binary: Wait, UI, SwingBell, Warp, TakeOff, End and Miss. Whoever comes to carry him (+0x278) goes on in it too (`0x0053283C`).
- **Three of them hold a talk** (docs/messages.md, "A talk"), and each talk listens to every event from the moment it is made. The one for going down has a listener more, at +0x2F8,
  that is on no list until something puts it there.

They are made and destroyed, and what is small of how they run is done. What isn't stops with its address: how a talk runs, the bell's states, going down and the numbered talks. The tests
are `link_events_build` (every byte of the seven, and each thing they take of the heap missing in turn), `link_events_run` and `link_machine_build`.

### Each frame, as ported (ALBW-225)

`StateMachine::update` (0x002927A0), with `burn` (0x0028FA44), `updateCE` (0x002904F8, called from the Player's calc
0x001DE420, not from the update), `check53FD30` (0x0053FD30, 11 callers), `resetM20` (0x00362834) and `clearRequest`
(0x002D5320). Tests: `link_machine_update`, `link_machine_hits`, `link_machine_burn`, `link_machine_ce`,
`link_machine_check`. In order, each frame:

1. +0x20 to +0x2C cleared and +0x3C set to -1 (0x00362834). The Player's +0x69B, +0x6A7 and +0x6B3 cleared, except in
   a state with flag 0x1000 when the flag argument and 0x0052E8A0 are both zero. +0x84 to 0xFF when +0xC7 is set and
   +0x84 is neither 0xF nor 0xFF and 0x0052EE58 and 0x0052E5E4 say no (0x0052E5E4 is given +0x84 as a signed byte: the
   item kinds give it their item's number, below). Without the flag, +0x80 counts down, or when it
   is zero, +0x7F. +0xCA cleared.
2. **Burning ground** (0x0028FA44): when the Player's +0x604 says the ground burns (+0x16B), the dot product of its
   vector at +0x170 with the way Link faces (from 0x004D80A4, its y left out) picks DamageFireF (0x1F, not positive) or
   DamageFireB (0x20), with his angle and a push of 0.1. Not with +0x7F or +0xB0, in a kind-1 (damage) state, with 0x1F
   or 0x20 already asked, when 0x0052E8A0 says so, or in a state with flag 0x100.
3. A request now pending goes to the change, without the frame handler.
4. **Dying** (DieBefore, 0x98): with 0x0052E8A0 set and not in 0x28, 0x58 or 0x5A, when [0x0070B728]'s +0x44 is the
   part at +0x68 and the state has flag 0x800, if 0x00552FC0, the Player's +0x5B0 not 1.0, 0x005591A0, or just landing
   from a fall (in 0, 0x3F or 0x29 for 3 to 6 frames after 0x11 to 0x14) says so. 0x00584A38 on that part sets +0xBD.
5. Without the flag, when 0x0053FD30 and 0x0053B3E8 say so, the record at +0x114 is set (its +0x22 is what 0x0053B3E8
   found) and the frame goes to the change.
6. **A fall** (DamageFall, 0x11): the Player's +0x604's +0x4B8 or 0x005530A4, unless 0x0052E8A0, [0x0070B728] busy
   with the part at +0x74, Link in 0x11, 0x28, 0x29, 0x5C, 0x5D, 0x7B to 0x7D, 0xA6 or 0xA9, or a kind-0x15 state.
7. **A hit**, from the Player's +0x608 (`HitReceiver`, `HitInfo` in hit_receiver.h; "What can hit Link"): taken only outside flag-0x100
   states, with +0x6C6 clear, +0x5B0 1.0, 0x00361910 no, +0xB0 clear, 0x003617B0 yes, +0x598 set, no flag, +0x7F
   clear. A push (kind -1) moves Link by +0x354 (y left out). Otherwise the hit's direction is the angle from where it
   came (0x004D80EC), or its own direction's (0x0068C690, turned round) when it has one; "behind" is the turn from
   Link's angle past 0x40B60B60 by 0x0058E2B8, and turns the angle round. The state by kind: 0 to 2 Damage Normal,
   Middle, Big (F or B), 3 and 4 Boyoyon (the angle turned round again), 5 Piyori, 6 BiriBiri, 7 and 8 Fire, 9 Ice,
   others NormalF. Then FirePillar (0x18) for some hits from an actor (by +0x50 against the Player's +0x2CC, the room
   kind 7 or 0x25), Hammer, Tornade and BoomerangPull by what hit, the swimming states in deep water (a quarter of the
   push), and DamageShield (0x27) when 0x0053F2D4 says a shield took it and the hit allows it (+0x370 flag 8). The
   action's +0x20 is told, and the state is asked with {angle, push, shield, kind 3, no damage, the actor's number}; the
   model's +0xFC is set to 1.0.
8. Otherwise the frame: +0x44 counts up and the action's +0x14 runs with the state and the flag.
9. The change (0x002908B8). With none, in a state whose row's halfword is 0, +0xC5 clear and +0xC7 set, the animation
   0x0053F7CC picks starts on both channels with 6 blend frames. Then: +0xC5 cleared when the +0x3C channel plays 0x87
   and 0x0053EDBC says so; 0x002FD11C on the part at +0x70 when it is busy and its +0x7C is 2 or 4, if 0x00552FC0, the
   +0x604's +0x4B8, +0x5B0 not 1.0 or state 0x11 says so; +0x90 counts while +0x96 is set and, past +0x95, clears bit 0 of [0x00708998]'s +0x18's +0x188, calls
   0x001E8A70 and starts again; 0x0028FE68 on +0x98; 0x00377308 on +0x54; the request cleared (0x002D5320); +0xC1 moved
   to +0xC2; and +0xC4, when clear, set unless the room's kind is 7 or 0x25 or the Player's +0x6BD is set.

**State -1.** The previous state (+0x40) is -1 until the first change. 0x002904F8 reads its flags from the state table
anyway, so it reads the statics at 0x00711198 (flags 0xFFFFFFFF); docs/discoveries.md has what that does.

### The 25 kinds

The enter (+0x10) and frame (+0x14) handlers' sizes in bytes; each kind has more functions of its own (its
constructor, its helpers), not counted here. Upstream has matched some constructors; none of the enter or frame
handlers.

| Kind | States | Names | Constructor | Vtable | Enter | Frame |
|---|---|---|---|---|---|---|
| 0 | 0–10 | Wait, Move, Jump, KokkoJump, HammerJump, HammerJumpBig, HammerJumpBigLanding, Landing, Flutter, DashStagger, IceStagger | 0x0034AF60 | 0x006E3098 | 0x00347FE8 (1392) | 0x00349214 (7500) |
| 1 | 11–41 | DamageNormalF, DamageNormalB, DamageMiddleF, DamageMiddleB, DamageBigF, DamageBigB, DamageFall, DamageDrown, DamageSandDrown, DamageLavaFall, DamageBiriBiri, DamagePiyori, DamageBoyoyon, DamageFirePillar, DamageHammer, DamageTornade, DamageTornadeWait, DamageBoomerangPull, DamageSwimF, DamageSwimB, DamageFireF, DamageFireB, DamageIce, DamageGrab, DamageGrabLikeLike, DamageBelchLikeLike, DamageBelchLikeLikeUp, DamageChewUpLikeLike, DamageShield, DamageSceneChange, DamageLayerChange | 0x00365C84 | 0x006E4984 | 0x00363A0C (3512) | 0x00364A34 (4688) |
| 2 | 42–48 | CutRF, SwordBrace, SwordWalk, SwordCompete, SwordRolling, SwordSpecialRolling, SwordDrinkPurple | 0x0032079C | 0x006E0754 | 0x0031E54C (816) | 0x0031F000 (6044) |
| 3 | 49–50 | ShieldUp, ShieldWait | 0x0034B1C0 | 0x006E30C8 | 0x0034AFD0 (4) | 0x0034AFD4 (492) |
| 4 | 51–52 | FireShotWait, FireShot | 0x00366118 | 0x006E49B4 | 0x00365E40 (160) | 0x00365EE0 (568) |
| 5 | 53–54 | BowWait, BowShot | 0x0028E3D0 | 0x006DA434 | 0x0028E084 (396) | 0x0028E210 (448) |
| 6 | 55–57 | HammerWait, HammerAttack, HammerMiss | 0x00347950 | 0x006E3038 | 0x00346B24 (296) | 0x00346E10 (2880) |
| 7 | 58–62 | TornadeWait, TornadeAttack, TornadeFloat, TornadeWinded, TornadeLanding | 0x00366FC8 | 0x006E4A14 | 0x00366694 (572) | 0x003668D0 (1784) |
| 8 | 63–67 | SwimWait, SwimAccel, SwimLand, SwimDive, SwimFlowing | 0x002DD468 | 0x006DD7E0 | 0x002DCAE4 (344) | 0x002DCC3C (2092) |
| 9 | 68–73 | DashWait, DashShot, DashBreak, DashBreakUp, DashAttachWall, DashBrake | 0x002D6F2C | 0x006DD6F0 | 0x002D5D40 (724) | 0x002D6348 (3044) |
| 10 | 74–75 | BoomerangWait, BoomerangShot | 0x0038B648 | 0x006E6D18 | 0x0038B424 (156) | 0x0038B4C0 (392) |
| 11 | 76–82 | HookShotWait, HookShotShot, HookShotHooked, HookShotGraspPull, HookShotWaitPull, HookShotAttachWall, HookShotWaterSwitchPull | 0x003782D4 | 0x006E58E0 | 0x003773F8 (768) | 0x003778BC (2432) |
| 12 | 83–85 | SandRodWait, SandRodShot, SandRodDestroy | 0x003665B4 | 0x006E49E4 | 0x00366158 (368) | 0x003662C8 (748) |
| 13 | 86–87 | IceRodWait, IceRodShot | 0x00347F08 | 0x006E3068 | 0x00347B98 (368) | 0x00347D08 (512) |
| 14 | 88–102 | StageIn, StageInFalling, StageInSwim, StageInTornadeJump, StageOut, StageOutFalling, StageOutTornade, ZeldaScroll, LayerScroll, UraOmoteIn, UraOmoteOut, StairUpOut, StairDownOut, StairUpIn, StairDownIn | 0x003A9BC8 | 0x006E8964 | 0x003A5EA4 (6024) | 0x003A7A14 (8628) |
| 15 | 103–106 | PreWallIn, PreWallOut, PreWallOutForce, PreWallOutForceDamege | 0x0038EFE8 | 0x006E6D78 | 0x0038E13C (1932) | 0x0038EA34 (1460) |
| 16 | 107–114 | Grab, ReverseGrab, Lift, Throw, CantGrab, GrabHeavyWait, GrabHeavyUp, LiftAndThrow | 0x002DCA80 | 0x006DD7B0 | 0x002DBC50 (2092) | 0x002DC598 (1256) |
| 17 | 115–119 | Grasp, Push, Pull, GraspPull, WaitPull | 0x00379068 | 0x006E5910 | 0x003783F4 (708) | 0x003786B8 (2452) |
| 18 | 120–122 | OpenDoorSuccess, OpenDoorFailure, DoorMove | 0x002DADA4 | 0x006DD750 | 0x002DA530 (792) | 0x002DA848 (1372) |
| 19 | 123–125 | GetDemoBefore, GetDemoAnm, GetDemoMessage | 0x0028F108 | 0x006DA464 | 0x0028E480 (1936) | 0x0028ED74 (916) |
| 20 | 126–144 | OneAnm, RailWalk, Pullup, TakeAlong, TakeAlongBandolero, WarpHoleOut, WarpHoleIn, WarpFloorOut, WarpFloorIn, WarpSagesOut, WarpSagesIn, BroomRide, BroomWait, BroomTransferOut, BroomTransferIn, BroomLandA, CrossResult, DemoWalkToTarget, DemoNoMainGame | 0x002DA3A4 | 0x006DD720 | 0x002D7168 (4084) | 0x002D8484 (7968) |
| 21 | 145–151 | Talk, Read, Look, Check, Touch, AnmFromFlow, FlowRailMove | 0x002DE8E4 | 0x006DD810 | 0x002DD5B0 (836) | 0x002DDEFC (2536) |
| 22 | 152–155 | DieBefore, DieAnm, Resurge, DieRental | 0x002DBAF4 | 0x006DD780 | 0x002DAE08 (1496) | 0x002DB3E0 (1812) |
| 23 | 156–172 | Ignite, Insectnet, BottleDrink, BottleBeeRelease, BottleRelease, RingBell, MissBell, BellWait, BombSet, WearHintGlasses, UseFruitDoron, UseFruitDahlian, EatApple, WaitBottleMessage, CheckKinsta, BowLightWait, BowLightShot | 0x0038DF24 | 0x006E6D48 | 0x0038B670 (2244) | 0x0038C3F8 (6808) |
| 24 | 173–177 | RSStart, RSWait, RSSwing, RSSwingInv, RSFollow | 0x002567B0 | 0x006D6870 | 0x00255E6C (456) | 0x00256034 (1916) |

The enter and frame handlers alone come to about 101 KB. The names are the game's own ("Ura" and "Omote" are Japanese for
back and front, likely Lorule and Hyrule: not checked; "Damege" is spelled so).

### As he stands and walks (ALBW-475)

Story L5 of the survey below: what his state machine and kind 0's frame ask outside themselves while he stands and walks
(`src/game/player/link_walk`, his steps in `src/game/sound/link_steps`). All 27 are ported and joined to the game.

- **The walking motion** (`0x002D5350`): standing at a speed of 0; above 0.065 motion 10 (running), at 22.4 frames a
  step for each unit of speed; above 0.035 one of two walks, at 32; else motion 5 at 35.2. Flat on a wall it plays at
  0.9 of that. The two thresholds compare the float's bits as a signed word (`0x0028F1FC`, `0x0028F2B8`).
- **The speed** (`0x002900EC`) is the stick's push times 0.095, or 0.0855 with its flag, and then times the rate of what
  he carries when that has one.
- **Footsteps** (`0x002D57FC`) are heard when the legs' motion passes one of its two frames with him on a floor: 16 and
  46 of motions 5 and 7, 38 and 8 of 10, 15 and 33 of 13, 23 and 0 of 14. `0x004EB78C` names the sound
  `SE_PL_FOOTSTEP`, adds the ground's name when the archive has that, takes one of three versions of it, drawing again
  while it gets the last one, and gives its label to `0x004EA868`.
- **How a step sounds** (`0x004EA868`, `src/game/sound/step_sound.cpp`). The rate of the legs' motion gives half of itself:
  that much of the full volume, up to all of it at a rate of 2, and a tenth of it added to the pitch. Then chance: up to a fifth
  off the volume, and the pitch from 0.9 to 1. Its fourth argument asks for Shadow Link's step instead of Link's: at the actor at the sound system's
  +0x5C, which is `EnemyShadowLink` while he is there (set at `0x002BB248`, cleared at `0x002BB338`), and through the sound player
  0x04000008. Who asks for that is `0x004EBEB0`, not ported.
- **The ground** (`0x002D55E8`), when its flags have 0x80, takes him into state 0x14 (kind 0xB), 0x13 (kind 6), or, for
  kind 0xC, 0x3F with the flippers and 0x12 without.
- **`0x0054682C` takes the actor's number as its second argument**: Link's +0x620 from `0x0055365C`, the action's +0x70
  from `0x00546F18`.

What his body, head and shield touch is asked of the world (`0x004A9640`, docs/collision.md, "Who is hit"); his
listeners `0x00361B04`, `0x00361BEC` and `0x00362198` stop when something does. "What still stops him" has the whole list, in the order he meets it.

**Tests.** `test_link_walk.py` runs each function alone against the original, and kind 0's frame cases and the machine's
hit cases with them run on both sides instead of answered; `test_link_steps.py` the footsteps; `link_door` kind 0's
camera. The hit cases check only that the two agree: the contacts are the query's, which the case answers.

### Kind 0: standing, walking and jumping (ALBW-226)

Kind 0's action (vtable 0x006E3098, ported in src/game/player/action_wait) holds states 0 to 10. Its vtable: +0x00
0x00553820 (the type check), +0x08 the destructor 0x0034AFB4, +0x10 enter 0x00347FE8, +0x14 frame 0x00349214, +0x18
0x0034914C, +0x1C and +0x20 the base's (0x002D57F8, 0x002D5AD8), +0x24 0x0055365C.

Its own fields, set by the constructor 0x0034AF60 after the base: +0x70, +0x71, +0x74 and +0x7C cleared, +0x78 -1,
+0x80 and +0x84 the Player's +0x3E8 (the way he faces), +0x88 0.0. The destructor clears the Player's +0x604 +0x52B,
which a jump sets.

The enter handler, by the state entered (it switches on the state as unsigned, so nothing else happens for any other):

| State | What it does | Who asks, and what they write |
|---|---|---|
| 0 Wait | 0x0028C8EC(model, 4) when the model's +0x50 (signed) is 0x4F or 0x50 | |
| 1 Move | nothing | |
| 2 Jump, 3 KokkoJump | below | 0x00349190 asks 3 when 0x00588BE4 answers 0x71 or 0x72 (the words at 0x00693224, 0x00693228) for the actor at the Player's +0x620, else 2; 0x002D6904 (in kind 9's frame, 0x002D6348) asks 2. Neither writes anything |
| 4 HammerJump | +0x58 = the block's +0x04; the speed from it at 0.05 sideways, 0.6 up; the sound "SE_PL_JUMP_S" (0x004EA104 on [0x00711F50]) | 0x00290784 (at 0x002907F0): +0x00 a byte (0 for 4), +0x04 a word, the way |
| 5 HammerJumpBig | +0x58 = +0x04; the speed at 0.1 and 0.9 only when the byte at +0x00 is nonzero; 0x0028C8EC(model, 1); "SE_PL_JUMP_L" | the same asker, its byte nonzero |
| 6 HammerJumpBigLanding | +0x70 = 0; +0x71 = the Player's +0x3E0 (the speed's y) above 0xBE800000 (-0.25) as an unsigned word | 0x00349214 (kind 0's frame, at 0x0034AA10), writing nothing |
| 7 Landing | as 6; then, when the block's +0x01 byte is set, the +0x3C channel's frame (0x0053EDAC) given to both channels (0x0028D700, with 1.0) | 0x003A7A14 (kind 14's frame, at 0x003A7E70) writes +0x01 from its +0xBA; 0x00346E10 (kind 6's frame), 0x00349214 (kind 0's own frame, twice), 0x002D6348 (kind 9's frame) and 0x003A7A14 again (at 0x003A84B4) write nothing |
| 8 Flutter, 9 DashStagger, 10 IceStagger | 0x0028C8EC(model, 1) | |

"The block" is the request's 32 bytes (RequestParams; the action's +0x08 on). The askers were found by every `bl`
to 0x002D55D0 with a `mov r1, #state` in the eight instructions before it (9 hits for states 2 to 7; 0x00349190's two tail calls take their number another way).

**Jump and KokkoJump.** +0x88 takes the Player's height (+0x3D4). +0x80, the way, is turned to the nearest eighth of a
turn: `((way + 2^28) >> 29) << 29`, where 2^28 is made at run time from the float 0x4D800000 by 0x00114608. Then
0x005468EC (only kind 0's enter calls it, 7 times; it builds 0x00377220's 0x34-byte probe from the Player's +0x2CC
with 0.2, 1, 1, then answers 0x005465D0's for the action, the way and two distances) is asked, by the eighth the way
falls in:

| Eighth | Asked (its answer kept) | Speed sideways, up |
|---|---|---|
| 0, 1, 7 | (1.5, 3.0) ignored; (3.5, 6.0) nonzero: 6 | 0.14, 0.4 |
| 4 | (1.25, 3.0) ignored; (1.75, 6.0) nonzero: 6; then (3.0, 9.0) nonzero: 9 | 0.1, 0.4 |
| 2, 3, 5, 6 | (0.5, 3.0) ignored; (2.5, 6.0) nonzero: 6 | 0.12, 0.4 |

The eighth for the speed is taken again from +0x80 after the calls (0x005465D0 is given its address). An answer of 6
(not 9) makes both speeds 1.2 times. Then, when 0x005841A8 on the game object ([0x00706E20]) finds an actor of kind
0x11 (the word at 0x006930A4) from its +0x3DBC0, that is, answers other than its +0x3DBC8, the speeds are 0.08 and 0.3
whatever came before. The Player's +0x3DC gets the sine table's two values for the way (0x006C3AB8, as
angle_table_pair) times the sideways speed, with the up speed between them; +0x604 +0x52B is set; 0x004EAA98 runs on
[0x00711F50] (its only caller; ported with the frame, below).

**+0x18** (0x0034914C): when +0x74 is set, 0x0029218C(the machine, +0x78, +0x7C, 0, 0), then +0x74 = 0, +0x78 = -1,
+0x7C = 0. Who calls an action's +0x18: not checked.

Outside the kind and not ported: 0x0029218C.

### Off a ledge (ALBW-514)

How far the leap has to carry him is asked with a ball (`src/game/player/link_leap.cpp`), not with a line. 0x00377220 makes it ready: 0x34 bytes on the
caller's stack, with a listener of its own (0x0037709C, through a delegate at +0x04), whose it is (+0x14, Link's number, so he doesn't meet himself), its
radius (+0x18) and two switches (+0x30, +0x31). 0x005465D0 sends it, always with a radius of 0.4, whatever it was made with: from Link's place, a hundredth
up, so far ahead the way he leaps; and when it met nothing, from there so far down. 0x00376DF8 takes each way two radii at a time, the last step to the end
itself, and asks for a moved ball (0x004A7620) at each. **It met something only when the ball was also pushed**, by more than 2^-23 in x, y or z.

**What counts** (0x0037709C), by the face's kind:

| the face | counts |
|---|---|
| looks up by less than a tenth, with +0x31 set (Link's is) | never: a wall |
| ground 0x13 ("Jump"), kind 2 | yes; with +0x32 set (nobody's here is) only when it doesn't face the way +0x2C |
| ground 0x13, any other kind, with +0x30 set (Link's is) | never |
| kinds 3 to 6 | when it is not flat: it looks up by 0.99 or less |
| any other | never |

So flat ground never counts. What he finds is the lip of another ledge, or a slope, ahead of him or under where he would be; then he leaps a fifth faster and
higher, over it (the table above). What counted last is kept: its ground at +0x1C, its kind at +0x1E, its normal at +0x20.

As he lands (state 6 or 7) 0x004EB5E8 plays "SE_PL_LANDING", or the sound of that name for the ground under him (0x004EBC10), as his footsteps do.

0x0054668C is the same as 0x005468EC with both distances 0; what calls it isn't ported.

**Tests** (`tests/differential/test_link_leap.py`): `link_leap_counts`, every kind of face on four grounds, with how far it looks up at and beside both limits;
`link_leap_field` and `link_leap_pool`, balls sent from places drawn in the player's own rooms, with the distances he asks for and with any; `link_leap_lands`,
each of the 25 grounds. In `link_walks_field` he walks off the ledge before his house, leaps, lands and goes on.

### Kind 0's frame (ALBW-227)

The frame handler 0x00349214 (7,500 bytes) is given the state and a flag (the machine's 0x002927A0 passes its own).
With it come the three functions only it calls: 0x00349190 (the jump's request), 0x002D5ADC (walking; it sits among
the action base's functions, but its only callers are 0x0034A658 and 0x0034ADCC here) and 0x004EAA98 (the jump's
sound, from the enter handler). 0x00348558 (3,060 bytes), the action button, is ALBW-229's ("The action button"
below). The end's 0x003408A4 (16 bytes, kind 0's frame its only caller) is written in place: the Player's +0x604
+0x4F8 and +0x4F4 set.

**The start.** `ok` is the flag clear and 0x0052E8A0 (the Player) zero. In states 0, 1, 9 and 10 (as unsigned), with
`ok`, and the machine's state (+0x42) not 4 or 5:
- with the machine's +0x7C set and 0x0054C9F0 (the +0x5FC part) nonzero, 0x0054D108 with the Player's +0x6B1 (signed)
  at most -1, or 0x0054D11C with +0x6A5 the same; when neither, "SE_S_NG" (0x00587F74 on [0x00711F50]); the frame
  ends either way;
- otherwise the items and buttons below, which may end the frame.

Then 0x002D55E8 nonzero ends it; the Player's +0x620 set copies +0x5C to +0x58; then the state's step, then the end.

**The items.** 0x001DDAF0 answers each item the Player has (null when none), asked in the order 0, 2, 8, 7, 9, 3, 4,
6, 10, 11, 12, 13, 14, 16, 17, 5, then the bottles 0x12 to 0x16. With the Player's +0x620 clear, each item's +0x07
(usable) is set, or its "no" kept, when the Player's +0x5B0 is 1.0 (a float, compared as a word, read again for each):

| Item | State its button asks | Usable when | Else "no" |
|---|---|---|---|
| 0 | 0x005466E8's answer (its way at +0x00, +0xC9 cleared) | always | |
| 2 | 0xA4 BombSet | 0x00552FC0, then 0x005462AC on the Player's +0x5F8 | yes |
| 8 | 0x33 FireShotWait | 0x00552FC0, 0x0054634C | yes, and 0x00519D38 on [0x007142C8] |
| 7 | 0x53 SandRodWait | 0x00552FC0, 0x005463AC | yes, and 0x00519D38 |
| 9 | 0x56 IceRodWait | 0x00552FC0, 0x0054638C | yes, and 0x00519D38 |
| 3 | 0x4B BoomerangShot | 0x00552FC0, 0x005463EC and 0x001DD3A0 zero | yes, and 0x00519D38 |
| 4 | 0x35 BowWait | 0x0054630C | yes |
| 5 | 0xAB BowLightWait | +0x5B0 **not** 1.0, and 0x0054640C | yes (also whenever +0x5B0 is 1.0) |
| 11 | 0x4C HookShotWait | 0x005463CC | yes, and 0x00519D38 |
| 6 | 0x37 HammerWait | 0x005462CC | yes, and 0x00519D38 |
| 10 | 0x3B TornadeAttack | 0x0054632C | yes, and 0x00519D38 |
| 12, 13 | 0x9C Ignite, 0x9D Insectnet | always | |
| 14 | 0xA5 WearHintGlasses | always | |
| 16 | 0xA6 UseFruitDoron | 0x0052E2B8 | yes |
| 17 | 0xA7 UseFruitDahlian | always | |

A bottle, by what it holds (0x00537C14 on the Player's +0x40C with its number): 0 or 0xE "no"; in rooms 7 and 0x25
([0x00709DF8]'s +0x18, signed) 0xB "no" and 0xD needing 0x00552FC0; elsewhere 0xB and 0xD needing it; anything else
usable. The "no"s only take effect when the item's button is pressed. The checks before the buttons: 0x00348558
nonzero ends the frame; 0x0054C984 with +0x5B0 1.0 (read through +0x40), the Player's +0x4B4 set and the machine's
+0x7C clear asks 0x44 DashWait ("no" with +0x620 set); item 0 usable asks 0x005466E8's state; 0x0054CA0C with the
Player's +0x438 set plays "no" with +0x620 set (ending the frame when 0x00587F74 answers nonzero, else on to the
state's step) or goes to the buttons; else 0x0054C9CC, 0x0053F5E0 not 3, 0x0054000C or 0x0053F958, and 0x00552FC0
clear +0xC9, run 0x002919DC and ask 0x31 ShieldUp.

Each button's check is the original's 0x0054CE64 with the item's number (bit 0x10 of the pressed word for the item in
slot 1, 8 for slot 2), one function per item; the host has one method per check, named by the item (`item2Pressed`
for 0x0054CD04, and so on), and the ten checks of the Player's +0x5F8 (`item2Ready` and the rest) are ten functions
with the same code: its +0x10, a float, at least 0.0. All are ported (below, "The button checks"); the test host maps
each method to its address.

The buttons, in order: 0x0054CD04 (2), 0x0054CD30 (8), 0x0054CC78 (7), 0x0054CC00 (9), 0x0054CE94 (3), 0x0054CA88
(4), 0x0054CF70 (5), 0x0054CB88 (6), 0x0054CCA4 (10), 0x0054CE38 (11), 0x0054CFC8 (12), 0x0054CF9C (13), 0x0054D020
(14: with the machine's +0xC0 set, signed, and +0x5B0 1.0 it clears +0xC0 and plays "SE_PL_Glasses_OFF" instead),
0x0054CCD0 for each bottle (BottleDrink 0x9E for 0 to 4, 8 and 0xC; 0x9F BottleBeeRelease for 5; 0xA0 BottleRelease
for 6 and 7; 0xA8 EatApple for 9 and 0xA; 0xB and 0xD 0x9E in rooms 7 and 0x25, else 0xA9 WaitBottleMessage; the
bottle's number at +0x00), 0x0054CB5C (16), 0x0054CD5C (17). A request for a constant state never answers null, so
the original's checks of that answer (after 0x44, 0xA4 and the bottles) are never true; a bottle holding 0 whose
request answered null would go on to the next bottle, any other ends the frame.

The Sand Rod (0x0054CC78) looks up the actor at the Player's +0x624 (0x0052FBA0) and asks its vtable +0x00 about the
type object at 0x00725B28 (made once, guarded by 0x00725B24), as if to ask 0x55 SandRodDestroy for it; but the test
that would is of a constant 0 (0x00349D38), so it always asks 0x53.

**Each state's step** (the stick's strength is the +0x5FC part's +0x24, "moving" when above 0, NaN not):

| State | Step |
|---|---|
| 0 Wait | +0x80 = the way; 0x002D5AB0; the way turned half toward +0x5C's nearest eighth (0x0051D2CC); 0x001DCD60 (0.8) nonzero: 0x00349190; else unless 0x002D5A38, moving and the machine's +0xCF clear: Move |
| 1 Move | +0x80, 0x002D5AB0; moving: 0x001DCD60 to 0x00349190, 0x002D5A38, then 0x002D5ADC (1.0) and 0x002D5350 with 1 when +0xC5 is set or the +0x3C channel is on 0x13 (+0x52 with 0x0053EDBC zero, or +0x50), else 0; stopped: the same two checks, then on ice (the Player's +0x604 +0x328 bit 2 and +0x33C 9) with the speed's length at least 0.07 (a signed word) IceStagger, else Wait |
| 2 Jump | the way turned 0.1 toward +0x80; the model's +0xFC by height (below) unless +0x620; landed (0x00552FC0) after 15 frames: +0x52B cleared, Landing |
| 3 KokkoJump | the +0x5FC part's input word bit 0: 0x004EB418, 0x001DC3C4 with a zero vector, Landing, +0x52B cleared. Else the way turned half to the stick's (0x0054C998); the Player's +0x604 +0x510 gets the way's sine and cosine times (0.0005 x strength + 0.002), +0x528 set; +0xFC by height; the speed's y below 0 grows by 0.024; landed: Landing |
| 4, 5 HammerJump(Big) | the way turned 0.1 toward +0x58, +0x5C = the way; landed after 5 frames: HammerJumpBigLanding from 5, Landing from 4 |
| 6 HammerJumpBigLanding | 0x002D5AB0; +0x71 set when the speed's y is above -0.25 (unsigned word); not on the ground: the model's +0xC8 set. Else, the +0x5C channel's end (0x0053EE30) below 3.0 (signed word): 0x004EB5E8 unless +0x70; else moving: Move, or 0x0053EDBC: Wait; then +0x70 set when 0x00552FC0 again |
| 7 Landing | as 6, and not on the ground also sets [0x0070BB18]'s +0xFAA; on the ground, first time: 0x004EB5E8 and, with the Player's +0x344, 0x004A1B9C with "Land"; +0x70 set always |
| 8 Flutter | on the ground: Wait, 0x004EB5E8, "SE_PL_FALL" and "SE_PL_FALL_UNDER" stopped (0x002DF0B0). Else frames below 5: the speed's y 0, +0x88 = the height; frame 5: y 0.4; more than 0.25 below +0x88: "SE_PL_FALL_UNDER", Wait; frame 1: the animation 0x42 (1, blended, 6) and "SE_PL_FALL"; +0xFC = 1 + 0x3F333334 x drop / 5, unclamped; 0x0028D7A4 on the channels with 1.0 and 6.0; the speed's x and z times 0.9 |
| 9 DashStagger | 0x002D5ADC (0.8); the +0x3C channel done (0x0053EDBC): Move when moving, else Wait |
| 10 IceStagger | moving: Move; off ice: Wait; on ice, the channel not done: "SE_PL_SLIDE" (0x004E9BEC); done: Move or Wait |

The jumps' +0xFC is 1 + 0.75 x (height - +0x88 - 0) / 5, at least 1.0 as a signed word (a real division by 5).

**The end**, reached after the state's step only: with `ok` and 0x00552FC0, the Player's +0x604 +0x4F8 = 0x0054C998
(the stick's way) and +0x4F4 = the stick's strength (0x003408A4).

**0x00349190**: with the Player's +0x620 set and its actor found (0x0052FBA0), 0x00588BE4 answering 0x71 or 0x72
asks KokkoJump; else Jump.

**0x002D5ADC (walking, given a scale)**: +0x5C = 0x0054C998 (the stick's way). With the Player's +0x5B0 not 1.0, the
way is taken at once; else turned toward it by 0.09 on ice, 0.25 elsewhere. The speed is 0x002900EC's (given the
machine and that "not 1.0") plus +0x60, which grows by 0.0004 a frame to 0.0185 while the speed is above 0.0931
(signed words) and is 0 otherwise, times the scale. Not 1.0: a speed above 0 goes into the Player's +0x59C as it is,
with +0x5AC 0, when the +0x5FC part's +0x28 is above 0, or negated with +0x5AC 1 when below (NaN: neither). 1.0: +0x59C
and +0x5A4 get the speed times the way's sine and cosine. It answers the speed.

**0x004EAA98**: with the sound object's +0x58 set, "SE_PL_JUMP_COMMON" on it (0x0014E500), then "SE_PL_JUMP" made into
0x00688F58's 0x50-byte block, played on the object (0x004EBC10) and on +0x58 (0x00150A84), +0x58 read again before
each.

Tests: link_wait_frame_early, _items, _buttons, _states and link_wait_jump_sound. Branch coverage on the original's
side over the four functions, measured once: 424 of the 442 directions of the conditional branches and conditional
calls (95.9%), and all 17 jump-table targets. The 18 not reached: a constant state's request answering null (11:
0x44's, 0xA4's and nine of the bottles'), the type object's guard (3), the constant 0 before SandRodDestroy (1),
IceStagger's second look at the stick (1: moving already left at the start) and 0x004EAA98's second and third looks
at +0x58 (2). (Two words in the literal pool decode as branches and are not counted.)

### The action button (ALBW-229)

0x00348558 (`WaitAction::interact`), called from kind 0's frame in states 0, 1, 9 and 10: a nonzero answer ends the
frame. With it come its own callees 0x00361A20 (`findInFront`), 0x00362104 (`check362104`), 0x00553720 (`canAct`),
0x0054A588 (`check54A588`), 0x005462EC (`aboveZero`) and 0x004EBA20 (`setSound7C`). The machine's +0x20 to +0x3C
hold what it found: +0x20 the kind of thing Link can do (a byte), +0x24 the actor's number (its +0x2CC), +0x28 what
the actor's vtable +0x4C wrote, +0x30 to +0x38 passed on with a grab, +0x3C the found node's +8.

**What is in front of Link.** 0x00361A20 lets go of the receiver's (Player +0x608) last list, putting each node on
the free list at +0x3A0, then asks 0x004A8F40 on the world [0x00709D28] with the receiver's +0x374, +0x278 and +0xD4
and the mask 0x2000; with more than one found it sorts them (0x0048C258, the comparer 0x00437950). For each node in
order: the actor by its number (0x0052FBA0), of the type at 0x00726A64; its kind is what its vtable +0x4C answers.
The first whose kind 0x00553720 allows is taken, unless the kind is 1, 4, 5, 0xC or 0x14 (0xB only in room 0x10)
and 0x004A8030 finds something (mask 0x38) on the line from half a unit above Link to half a unit ahead of that
point, along the way he faces (0x004D80A4 with y zeroed). In the game's own host the question and the line are the world's
(docs/collision.md; "Who is hit" has the actors in front of him), and the sorting is `HitReceiver::sortFound`. With nothing before him
that is all; at the first one found it stops at what he is told of it (his listener 0x00361FA4), which is not ported.

**0x00553720**, may Link do kind k: 0 never; 8 as 0x0052E620 answers, 9 as 0x0052E83C answers; the rest by the word
at 0x00710E10 + 12k + 8 (28 rows; only kind 7's, 0x18, and kind 9's, 1, are nonzero), three checks in turn: the
Player's +0x5B0 (bit 1: must not be 1.0; bit 2: either; neither: must be 1.0, compared as a word), 0x00552FC0 (bit
4: must not be 1; bit 8: either; neither: must be 1), and the Player's +0x620, what he carries (bit 0x10: must be
set; bit 0x20: either; neither: must be clear). So every kind but 7 needs +0x5B0 1.0, 0x00552FC0 1 and nothing
carried; 7 (throw) needs something carried.

**With nothing taken**: 7 when Link may throw; else 8 when 0x0052E620 allows it and 0x00362104 (the same query on
+0x384, +0x278 and +0x130, answering the receiver's +0x5D2 as a signed byte) answers 0, or answers 1 with the
Player's +0x5F4 +0x3B64 against the way Link faces below -0.8 (compared as an unsigned word, so a negative NaN counts
as below); else 9 as 0x0052E83C allows. A taken 0x17 becomes 8 or 9 the same way when they are allowed.

**The button** (bit 0 of the input word). Without it the function answers 0 with the kinds set. With it, each kind
asks for a state and fills its request:

| Kind | State asked for | Notes |
|---|---|---|
| 0 | 0x6B Grab, with no actor | only when kind 4 is allowed |
| 1, 0x18 | none | the action's +0x74 1, +0x7C the actor, +0x78 the machine's +0x28 |
| 2 | 0x78 OpenDoorSuccess | SE_PL_OPEN_DOOR_NG_HOUSE when the actor is of the type at 0x00726954 and 0x0054A588 says so |
| 3 | 0x79 OpenDoorFailure | |
| 4, 5, 6, 0x14 | 0x6B Grab, 0x70 GrabHeavyWait, 0x72 LiftAndThrow, 0x6F CantGrab | the actor, +0x3C, +0x30 to +0x38 and a flag |
| 7 | 0x6E Throw | |
| 8 | 0x001DCE44 with the +0x5F8 part's +0x10 above 0; else SE_S_NG and kind 0's grab | |
| 9 | 0x001DCE44 | |
| 0xB | 0x91 Talk | SE_S_DECIDE_DO_BUTTON |
| 0xC, 0xD, 0xE | 0x92 Read, 0x93 Look, 0x94 Check | the sound object's +0x7C set, SE_S_DECIDE_DO_BUTTON |
| 0xF, 0x13 | 0x73 Grasp, 0x76 GraspPull | |
| 0x10 | 0x95 Touch | SE_S_TOUCH_TELEPHONE when the actor's kind (0x00588BE4) is 0x118 or 0x119 |
| 0x11 | 1 Move with the stick pushed, else 0 Wait | only with the actor of the type at 0x00726A64 and its vtable +0x50 answering 0 |
| 0x12 | 0x80 Pullup | |
| 0x15, 0x1A | 0x81 TakeAlong | |
| 0x16 | 0x82 TakeAlongBandolero | SE_PV_CALL (0x004EAF8C) |
| 0x17 | 0x81 TakeAlong | SE_PV_WAIT (0x004EAF8C) |
| 0x1B | 0xAA CheckKinsta | |
| 0xA, 0x19 | none | |

A state asked for and answered ends the frame; when nothing was taken and the Player's +0x5B0 is not 1.0 the button
plays SE_S_NG.

The type objects at 0x00726A64 and 0x00726954 are made the first time through, behind their guards (0x00726A60,
0x00726950); ours has them made already. link_wait_act_find, _can, _fallback and _button compare the original's code
with ours by region, through `interact M`; block coverage on the original's side, measured once: 75 of the 82 blocks
of the seven functions and all 26 jump-table targets. The 7 not reached are the two type objects' first making (3)
and 0x00553720's paths for the flag bits 1, 2, 4 and 0x20, which no row of the table has (4).

### The button checks (ALBW-243)

0x0054C970 to 0x0054D12C (but 0x0054C998, upstream's, and 0x0054D04C) and the gauge's checks 0x005462AC to
0x0054640C, in `src/game/player/player_buttons`. The +0x5FC part's +0x14 is a sead::ControllerBase: the part's
constructor stores the input singleton's +0x340, the third controller wrapper's +0x10, which is where sead puts a
wrapper's base after its addon's vtable and list node; the checks read its +0x00 (padTrig, pressed this frame) and
+0x10C (padHold), as sead names them.

- **An item's button** (0x0054CE64): 0x10 when the item is the Player's +0x6A5 (a signed byte), else 8 when it is
  his +0x6B1, else none. Each "pressed" check is that bit in padTrig, one function per item; the bottles' (0x0054CCD0)
  is item 0x12 plus the bottle, cut to a signed byte.
- **Let go** (`item4Up` to `item11Up`: 0x0054CA3C, CF24, CD88, CC2C, CAB4, CBB4, CEC0, CDD4): the item has a bit, the
  bit is not in padHold, and the engine's +0x23 ([0x00712468]) is clear; for 10 and 11 the object at 0x0070B728 must
  also be busy with nothing (+0x44 null). "Let go" is from the code: the bit not held. 0x0054CFF4 is the hammer's
  button held.
- **Fixed bits:** 0x0054C970 and 0x0054C984 padHold's and padTrig's 0x2000; 0x0054C9CC padHold with 0x4000 and not
  0x2000; 0x0054C9F0 padTrig with 0x10, 8 or 2; 0x0054D108 and 0x0054D11C padTrig's 8 and 0x10.
- **0x0054CA0C** tests padTrig against item 1's bit with 0x4000 added. It adds with an `orrs`, whose result is never
  zero, so its "item 1 has no button" exit (0x0054CA20, 0x0054CA24) never runs: 0x4000 pressed counts whether item 1
  is in a slot or not.
- **0x0054CB00** (only 0x005466E8 calls it): without padTrig's 2, the fallback way and -1. With it, 0 and the
  fallback, or, when the Player's +0x5B0 is 1.0 as a word and the part's +0x24 above 0 (a NaN is not), the part's +0x2C
  plus the word at 0x00710DBC.
- **The gauge:** eleven functions, the +0x5F8 part's +0x10 at least 0.0 (-0.0 is, a NaN is not); 0x0054636C is called
  only by 0x003ABB24, which item's it is not checked. 0x005462EC (above 0.0) was ported with kind 0 (`aboveZero`).

Which item is which number, from the kinds that check them: 3 the boomerang, 4 the bow, 6 the hammer (0x00346E10), 7
the Sand Rod, 8 the Fire Rod, 9 the Ice Rod, 10 the Tornado Rod (0x003668D0), 11 the hookshot (0x003778BC).

`StateMachineButtons` (src/game/player/state_machine_buttons) is the state machine's host as the game has it for
these: each button and gauge method calls its port, and the game's host derives from it. The Link tests' host derives
from StateMachineHost and keeps answering in their place, mapped to the original's functions.

0x0054D04C is not a button check, though it sits among them: from a vector of two floats it writes a length (0 while
its object's +0x18 is set; else the vector's length cut to 1.0, scaled by (+0x20 - +0x1C) / +0x20 when +0x1C is set
and not above +0x20), a way (0x004904CC's answer plus a quarter turn) and that way plus [0x00708998]'s +0x18's
+0x1A8. Only 0x0031E324, beside the sword's kind, calls it; it is left for that code's story.

**The tests** (test_link_buttons.py, leaf_cli's `button_<name>`): each check as the original's code in Unicorn and as
ours, on the same part and a state (padTrig, padHold, the two slots, the engine's +0x23, [0x0070B728]'s +0x44, the
word at 0x00710DBC, the Player's +0x5B0) written at fixed places on the original's side. Every instruction and both
outcomes of every condition of the 45 functions are reached, but 0x0054CA0C's two above, which cannot run.

### The item kinds (ALBW-232)

Six kinds, each a waiting state and a shot, in `src/game/player/action_items`: the shield (kind 3), the Fire Rod (4),
the bow (5), the boomerang (10), the Sand Rod (12) and the Ice Rod (13). Their +0x18, +0x1C and +0x20 are the base's.

| Kind | Built | Entered | Each frame | Left |
|---|---|---|---|---|
| 3 | nothing of its own | nothing | ShieldUp: the way from the stick to its nearest eighth for frames 0 to 5, turned to at 0.2; ShieldWait (0x32) when the model's +0x3C ends; the button (0x0054C9CC) not pressed: Wait or Move; held, SE_PL_Shield_UP on frame 2. ShieldWait: the turn at 0.2, and the button | the base's |
| 4 | +0x70, +0x71 cleared | FireShotWait: the way from the stick, SE_PL_FireRod_SET. FireShot: the gauge (the Player's +0x5F8) down 150, the machine's +0xC7 cleared | 0x0052E5E4 with 8; FireShotWait: the way to its nearest eighth at 0.5, the button let go (0x0054CAB4) kept at +0x71, FireShot from frame 5; FireShot: Move early when the second channel's frame less its end is 25.0 or less (as a word), its end, and the fire (0x0018B874) at 0x0053EE40's frame 10 | +0xC7 set |
| 5 | +0x70 the Player's +0x644 when of the type at 0x00726E8C; +0x74 to +0x80 cleared | +0x74 cleared. BowWait: the way from the stick to its nearest of 8 (0x0051D134), SE_PL_Arrow_SET. BowShot: an arrow (0x004E2880 on the bow's +0x24), two more 10 degrees either side with the Player's +0x444 at 3, SE_PL_Arrow_SHOT, the gauge down 150 | 0x0052E5E4 with 4; BowWait: the turn at 0.2, the button let go (0x0054CA3C) at +0x74, BowShot from frame 10; BowShot: the turn at 0.15, Move early against 4.0, its end from frame 12 | the base's |
| 10 | +0x70 the Player's +0x654 | the way from the stick at +0x58; BoomerangShot: SE_PL_Boomerang_SHOT | 0x0052E5E4 with 3; BoomerangWait: Wait unless the +0x604's +0x324 has bit 1 or 8 or its +0x168 is set, else the turn at 0.15 and BoomerangShot on the button (0x0054CE94) from frame 10; BoomerangShot: the turn at 0.2, the throw on frame 5 (0x001DB5B4) with the gauge down 75, its end | the base's |
| 12 | +0x70 cleared | SandRodWait: the way to its nearest quarter, the sand raised (0x001488B8, 0x00148724) and its number kept at the Player's +0x624, SE_PL_SandRod_SET. SandRodShot: the sand (0x00147DBC), the gauge down 75, +0xC7 cleared | 0x0052E5E4 with 7; SandRodWait: the turn at 0.15, SandRodShot on the button let go (0x0054CC2C) from frame 10 with SE_PL_SandRod_SWING; SandRodShot: its end or Move early against 10.0; SandRodDestroy: the sand (0x00148354) on frame 15, its end | the sand let go (0x00147DA0), +0xC7 set |
| 13 | nothing of its own | IceRodWait: the way from the stick to its nearest eighth, the shot made (0x0051131C) and its number kept at the Player's +0x628, SE_PL_IceRod_SET. IceRodShot: the shot (0x00510388), the gauge down 150 | 0x0052E5E4 with 9; IceRodWait: the turn at 0.15, IceRodShot on the button let go (0x0054CBB4) from frame 10 with SE_PL_IceRod_SWING; IceRodShot: its end or Move early against 10.0, and +0xC7 cleared | the shot let go (0x00510288), +0xC7 set |

0x0052E5E4 answering no puts Link back in Wait, or Move while the stick is pushed (the +0x5FC part's +0x24 above 0; a
NaN is not), before anything else in the frame. "Turn" is 0x0051D2CC toward +0x58 at the rate given; 0x002D56A8 (with
1.0) follows or comes before it as each kind has it. The sand and the shots are found by number (0x0052FBA0) and used
only when of their type (the objects at 0x00725B28 and 0x007279C4, each made once behind its guard).

**The throw** (0x001DB5B4): nothing while the boomerang numbered by the Player's +0x62C is still found; with the
Player's +0x440 at 3, nothing while three actors of kind 0x37 are found (0x005841A8, counted from the game object's
+0x3DBC0). The boomerang starts from the place in 0x0053ED3C's matrix (a joint of Link's model: which, not checked): its
distance across the ground from Link, taken along the throw's way (0x004D80A4), 0.8 above Link's feet. Its kind is 0x35, 0x36 with the
Player's +0x440 at 1, 0x37 at 3. **The Ice Rod's shot** (0x0051131C) starts at Link's place with its way, +0x44 1.0
with the Player's +0x458 at 3 or more, +0x50 -1 and +0x2C0's bit 0; 0x0051E5F8 is given 0x004D80A4's vector for the way
and 1.0, its y cleared, with 1.0 and 0.5 (what it answers is not used). Both fill the block 0x004C4AF4 makes an actor from
(`ActorSpawn`, cleared by 0x002DFF7C: zero, the four halfwords at +0x50 -1 and the scale (1, 1, 1)), with the
profile 0x0019B04C answers for the kind and, for the boomerang, Link's number at +0x4C.

**The tests** (test_link_action_items.py): each kind entered from Wait (kind 0 left, the kind built), its frame
handler run with `frame M STATE 0`, and left back to Wait. A dump shows each ported kind's own fields only while the
action is of that kind (on the original's side, while the buffer holds that kind's vtable). The type objects are taken
as made, their guards set, as in kind 0's tests; [0x00711088] and sead's Vector3f::ones are written as their static
initializers leave them. Coverage on the original's side, measured once over the six tests: every instruction of the
24 functions and both ways of every condition, but for the six type objects' first making (their guards set).

### Talking, reading and following a path (ALBW-244)

Kind 21, in `src/game/player/action_talk`: Talk (0x91), Read, Look, Check, Touch (0x95), AnmFromFlow (0x96) and
FlowRailMove (0x97). Constructor 0x002DE8E4, destructor 0x002DE970, enter 0x002DD5B0, frame 0x002DDEFC; +0x18, +0x1C
and +0x20 are the base's. Its vtable +0x00 (0x005470F8, a type check, as each kind has its own) is not ported, as for
the other kinds.

**Built:** +0x70 the Player's rail (+0x6E4), +0x8B 1, +0x8C to +0x90 and +0x9C -1, the rest 0. **Left:** the model's
look let go (0x0028C920 with 0 and sead's Vector3f::zero, rates 0.1 and 0.5), the machine's +0xC7 set, the Player's
+0x6C6 cleared.

**Entered:** Link's +0x3DC x and z cleared and +0x78 cleared. 0x001DC3C4 (a zero vector, 1) follows unless map flag
0x8A (bank 3, 0x005822A0) is set and 0x8B is not.
- Talk to Touch, unless from another state of kind 21: +0x89 whether from kind 0x13; +0x74 the actor's number (the
  request's first word); +0x8B 1 unless the machine's +0xCB was set (it is cleared); the actor, when of the type at
  0x00726A64, gives the way (0x004D80EC from Link to its +0x3D0) plus an eighth, cut to eighths, at +0x58.
- AnmFromFlow: its two animations from the request's halfwords at +8 and +0xA (+0x8C, +0x8E); the first played
  (0x002DD4B0); +0x90 the state before (-1 from itself); the machine's +0xCC cleared.
- FlowRailMove: speed 0, the look let go, 0x001E6778 with the rail, the Player and the request's bytes +0xC and +0xD
  (signed). In room 0x10 the Player's +0x6C6 and +0xA8 are set and +0xA4 is the height of the rail's first point
  (0x001E6720). +0x90: unchanged from itself, the state before from kind 21, 0x91 from 0x58 (with +0x74 the request's
  first word and +0x8B 1), else 0. +0x98 1 (run) from AnmFromFlow with either animation 10, or with the machine's +0xCC
  set (cleared); 2 with the request's float at +0x10 above 0 (kept at +0xA0). +0x8C, +0x8E, +0x9C -1.

**0x002DD4B0** plays an animation on both channels (blended over 6 frames, 0 while 0xAC plays) and sets the model's
mode (0x0028C8EC): 0 for 0x9F, 1 for 0x96 and 0xA0, 2 for 0xA7 and 0xAC, 7 for 0x9E, 8 for 0xA1 and 0xA2, 9 for 0xAD
and 0xAE, none for others.

**Each frame, Talk to Touch:** but Touch, the sword put away (0x002DDBA0); Talk with 0x63 playing calls 0x0028D7A4 with 0.6 on the first channel;
turn to +0x58 at 0.1; but Touch, the look (0x002DD8F8). With +0x88 set (written outside this kind: where, not
checked) back to Wait or Move (Talk lets the look go first). Else Talk with no actor or from kind 0x13 waits; on frame
10 the actor, when of its type, is asked through its vtable +0x50: yes clears the Player's +0x620 and the state goes
on, no (or no actor) goes back to Wait or Move.

**AnmFromFlow:** Link's +0x3DC cleared; +0x88 ends it; turn at 0.15, the look; when the animation ends, the first goes
to the second, the second to the state at +0x90, or with none, the machine's animation.

**FlowRailMove:** 0x001E5FC4 moves Link along the rail at +0x94 and answers a step. In room 0x10 his height is drawn a
tenth of the way to +0xA4 each frame. The animation: with +0x9C negative by the speed (0x002DDCE0: standing at 0; else
walking (7) with +0x98 0 or running (10) with 1, at the speed times 16 times 2.7 (0x402CCCCC, a hair under) or 2.1, at
least 1.0; else 0x002D5350); else +0x8C then +0x8E as AnmFromFlow does. With the Player's +0x620 set, 0x59 plays on
the first channel. Then the look, and the speed chased (0x0068C794) to 0.02 (0.018 on step 3) walking, 0.06 running,
or +0xA0. Step 4 is the rail's end: speed 0, the Player's +0x6C6 cleared, the state at +0x90.

**The sword** (0x002DDBA0, with +0x8B set): the machine's +0xC7 cleared; with 0x88 playing, when it ends +0xC7 is set
and the machine's animation plays, else its end at 0 or more sets the machine's +0x84 to -1; otherwise with +0x84 0,
0x88 plays with SE_PL_SWORD_PUT_IN (0x004EBA34), with +0x84 another value it becomes -1 and the machine's animation
plays.

**The look** (0x002DD8F8): with the actor at the Player's +0x610's +0x18 (not null, not the object itself) and
0x00556068 yes, its place (its vtable +0x20) is looked at (0x0028C920 with 1), +0x78 counts the frames it stays put,
and with the object's +0x10 set Link's way (+0x58) is the angle to it (`sead::angleIdx`, the atan2 the code inlines).
With none, the look is let go unless the Player's +0x6BF is set.

**The tests** (test_link_action_talk.py): link_talk_enter, link_talk_frame and link_talk_flow, as the item kinds'
tests. Coverage on the original's side, measured once over the three: every instruction of the 9 functions and both
ways of every condition, but for the type object's first making (its guard set), the enter's exit for a state outside
0x91 to 0x97 (only kind 21's states reach it), and the look's second 0x00556068 answering no (below). Where 0x001E6720
answers no, the original's height is its stack's leftovers, so those cases write over +0xA4 before the dump. The
running rate's compare as a word gives what a float compare gives for every value the multiply can make (a NaN comes
out positive), so its break cannot fail.

Two departures (docs/fixes.md): the look's place and the rail's height stay 0 where the original reads its stack's
leftovers (the second 0x00556068 answering no; a rail with no point in room 0x10).

### Doors (ALBW-245)

Kind 18, in `src/game/player/action_door`: OpenDoorSuccess (0x78), OpenDoorFailure (0x79) and DoorMove (0x7A).
Constructor 0x002DADA4, destructor 0x002DAE04 (the base's), enter 0x002DA530, frame 0x002DA848; +0x18, +0x1C and
+0x20 are the base's. Every function it calls was a host method already.

**Built:** +0x78 Link's way (the Player's +0x3E8), the rest 0. **Entered:** Link's +0x3DC x and z cleared.
- OpenDoorSuccess and OpenDoorFailure: the door's number from the request's first word (+0x70); Failure plays
  SE_PL_OPEN_DOOR_NG first. The door, when of the type at 0x00726A64, gives Link's way (+0x78) as its own way (its
  +0x3E8) turned half round, and the start (+0x88): its place (+0x3D0) plus 0x004D80A4's vector 0.7 along its own
  way, the vector's y cleared.
- DoorMove: the door by the number kept (0 when entered straight from another kind), of the same type, gives the end
  (+0x7C): 3.0 along the turned way, y cleared; +0x94 and +0x98 cleared, +0x78 the turned way. With no door,
  nothing.

**Each frame, OpenDoorSuccess:** turn to +0x78 at 0.2. When the animation ends (0x0053EDBC): with a door of the type
at 0x007260C8 whose kind (0x00588BE4) is 0xAE or 0xAF (the words at 0x00693318 and 0x0069331C), DoorMove once
[0x0070B728]'s +0x44 is free, else nothing; otherwise DoorMove when the door answered 2 (+0x74) and [0x0070B728]'s
+0x44 is free; otherwise Wait or Move by the stick. Before it ends, at frame 10.0 of the animation (0x0053EE40), the
door (of the type at 0x00726A64) is asked through its vtable +0x50: the answer's low byte is +0x74, and the Player's
+0x620 is cleared. **OpenDoorFailure:** turn at 0.2; Wait or Move when the animation ends.

**DoorMove:** the door (type 0x007260C8) with its +0x494 set marks +0x94. Until then the model plays animation 0 on
both channels. After: turn at 0.1; the place along the way, from +0x88 to +0x7C, is t = +0x98 times 0x3D888889 (a
fifteenth, rounded), at most 1.0 as the float's bits compare; when the gap across the ground (x and z) to it is more
than 0.1, or NaN, Link heads for it (0x004D80EC) at 0.1, else he stands. His speed (+0x38) is the way's sine and
cosine (0x00115154) times that, its y (+0x3DC's) cleared, then 0x002D5350 (0, 7, the speed). At the place after 15
frames, Wait or Move; else +0x98 counts on.

**The tests** (test_link_action_door.py): link_door_enter, link_door_open and link_door_move, as the item kinds'
tests. Coverage on the original's side, measured once over the three: every instruction of the three functions and
both ways of every condition, but for the two type objects' first making (their guards set). The bits compare of t
gives what a float compare gives for every value the multiply can make, so its break cannot fail. The places where
the fifteenth's rounding shows were found by search: the frames 7, 3 and 14 with a door place that puts the gap on
either side of 0.1.

### Entering and leaving areas (ALBW-252)

Kind 14, in `src/game/player/action_stage`: StageIn (0x58), StageInFalling (0x59), StageInSwim (0x5A),
StageInTornadeJump (0x5B), StageOut (0x5C), StageOutFalling (0x5D) and StageOutTornade (0x5E). Constructor
0x003A9BC8, destructor 0x003A9CAC, enter 0x003A5EA4, frame 0x003A7A14 and vtable +0x18 0x003A7730 (vtable
0x006E8964). The kind's other states (0x5F ZeldaScroll to 0x66, stairs, scrolls and the fissures) stop at their own
case's address in both handlers: ALBW-253 and ALBW-254 port them. State 0x60's frame case is the handler's return.

**Built:** every field from +0x70 to +0xEE 0 but +0xA8 (1.0) and +0xBB (1); +0x90 the Player's +0x61C (a state
machine); the +0xF0 handle set up by 0x002E1BB4 (its value and its +0x06 0). **Left:** the part at the machine's
+0x70 told (0x002FD11C, 1) unless its +0x7C is 2; unless the machine's +0xC8 is set: from state 0x61 the +0x61C
machine changed to state 0 (StateMgr's change, inlined) and 0x002D3110 on the +0x604's +0x28; 0x001DC928 (1) and the
+0x604's +0x166 set. Then the handle let go (0x002E1B70).

**Entered** (every state): 0x004CDB2C on [0x0070B728] and the machine's +0x74; the machine's +0xBE, +0x8C and the
+0x604's +0x166 cleared.
- StageIn: 0x0028C76C on the model; each entry of [0x0070BB18] (+0x90 of them at +0x98) gives Link's place to its
  +0x20 and +0x24 (0x003879AC) where set. +0x70 keeps his place. Unless +0xE4 is set already (StageOut sets it), it
  is 0x005400C4: the room at [0x00709DF8]+0x18 of kind 0x18, 0x19 or 0x1A and number 0. Set, Link is put 3.0 behind
  (0x004D80A4 along his way turned half round, y cleared) by 0x001DE378; clear, the machine's animation (0x0053F7CC)
  plays on both channels over 6 frames. With +0xE4 the room is looked up in StageIn's table (13 rows of 32 bytes at
  0x006A3490: kind, number and +0x08, the word of +0x08 against the room's halfword); found (+0xEC, the row at
  +0xEE), Link is raised by sead's ey times the row's +0x0C. +0xE8 cleared.
- StageInFalling: 0x0028C76C, +0x8B cleared, 0x002919DC. StageInSwim: the speed (+0x3DC) cleared, 0x0028C76C,
  0x0028D7A4 (1.0) on both channels. StageInTornadeJump: 0x0028C76C; +0x70 and Link's way from [0x0070C8E0]'s +0x10
  and +0x28; +0x7C 2.75 back from there (y cleared) and 3.0 lower; Link put at +0x7C.
- StageOut: +0x70 is Link's place 4.0 along the machine's +0x88 (the sine table inlined, 0x00115154's sums); from
  kind 8 (swimming) +0x89 set and animation 0x63 on both channels over 30 frames from SwimDive (0x42), 6 otherwise;
  0x001DC3C4 with a zero vector and 1; +0xE4 set. The actor of the request's third word, when of the type at
  0x0072665C, goes to 0x0052138C, which answers a byte, a word and a halfword: 4, 0x11, 0 picks row 0 of StageOut's
  table (3 rows at 0x006A3630), 0x17, 1, 0 row 1; with a row Link is raised as StageIn's (every row's +0x0C is 0).
- StageOutFalling: from Jump (2) animation 0x11 on both channels; SE_PL_FALL_FLOOR (0x004EA104). StageOutTornade:
  nothing more.

**Each frame** the +0x604's +0x166 is cleared first.
- StageIn: the speed's y cleared unless +0x89. On the state's 16th frame, and when +0xE8 reaches 45, the actor of
  [0x0070C8E0]+0x32 (0x0052FBDC; only when the room's +0x08 is not negative, and of the type at 0x00726954) is told:
  first 0x003057B4 (0x001E4090, 0x003249B4, 0x004A8304 with its +0x484), then 0x0030598C (its +0x4A8 2, its
  closing sound by kind, SE_DoorHyruleSmall_CLOSE for the kind at 0x00693350 or SE_DoorHouse_CLOSE, its +0x4AA set,
  0x001E4090). While 0x00520A8C on [0x00712450] answers yes and +0xE4 is set, nothing more. Otherwise +0xE8 counts
  up, 0x001DC928 (0), and 0x0014A204 tells each of [0x00712450]'s 15 entries with +0x1E9 set (vtable +0x10, 1 when
  the count wrapped to 0). Up to 15 nothing more. Then with +0xE4 Link walks to +0x70 at 0.08 (0x003A762C) and the
  row's +0x10 is added to the speed's y, his height held between +0x18 and +0x1C when +0x14 is set (NaN stays);
  without, he is there at 45. At 240 frames, Wait. There and the part letting go (0x003A78A8), Link is put on +0x70
  (with +0xE4) and goes to Wait or Move by the stick.
- The walk (0x003A762C): the gap across the ground to +0x70 at most the speed (NaN not): stopped and there.
  Otherwise his way to it (0x004D80EC) to the nearest eighth (0x10000000 added, the low 29 bits cut), kept unless the
  second argument is set. His speed (+0x59C) is the way's sine and cosine times the speed, the y of +0x3DC cleared;
  0x002D5350 unless +0x89 or +0x8C.
- The part (0x003A78A8): none, or 0x002FD11C (0) answering no: Link waits. With the stick's squared length (at
  [0x0070B728]+0xC8's +0x118 and +0x11C) at most 0.01 as a signed word, Link's x and z speed cleared.
- StageInFalling: 0x0028D700 (4.0, 1.0) on both channels; with the +0x604's +0x324 bit 1 or 8 or +0x168, "Land"
  goes to 0x004A1B9C once (+0x8B) when the Player's +0x344 is set. At 240, Wait; otherwise with 0x00520B48 clear and
  the part letting go, state 7 with +0xBA as the request's second byte. StageInSwim: before 240 the same two checks,
  then state 0x3F.
- StageInTornadeJump: before frame 15 Link held at +0x7C, his speed cleared; to 30 his speed's y up by 0.055 a
  frame; to 39 pushed by his way's sine and cosine times 0.01 and 0.015 up. The model's +0xFC is 1 plus a twentieth of
  his height above +0x80. At 240, Wait; from 39, with the +0x604 as StageInFalling's, 0x00520B48 and the part, state 7.
- StageOut: 0x0014A204 (1 to frame 15), 0x001DC928 (0); at 400 Wait; the walk at 0.1 and the row as StageIn's.
- StageOutFalling: the x and z speed slowed by a tenth; the model's +0xC8 set when none of the +0x604's three is;
  0x001DC928 (0); at 400 Wait. StageOutTornade: at 400 Wait.

**+0x18:** with +0xB8 set, +0xB9 clear, +0x98 set and 0x005416A0 on it yes, +0xB9 is set and the +0x5F4's
+0x3B4C and +0x3B64 vectors turned round. With +0xE0, the actor of +0xBC (type 0x0072665C) answering 0x005416A0
clears it; with +0xE1, the part at the machine's +0x70 answering 0x002FDB08 (0) clears it.

**Reached from later states:** the walk (0x003A762C) and the part check (0x003A78A8) are also called by ZeldaScroll's
frame case (0x003A8234, ALBW-253), the walk with its second argument 1 there only. They are ported here.

**The tests** (test_link_action_stage.py): link_stage_enter, link_stage_frame, link_stage_frame_others and
link_stage_leave, as the door's. Coverage on the original's side, measured once over the four: every instruction
and both ways of every condition of the functions above (the enter and frame for these states and their heads) but
for: the three type objects' first making (their guards set); the enter's default (the machine enters kind 14 only
for 0x58 to 0x66); the inlined bounds check of [0x0070BB18]'s entries (the loop runs while the count is above the
index, signed, so it cannot fail); the walk's second argument set (ZeldaScroll's); state 7's request answering
null (only 0xFFFFFFFE and up do); a StageOut row without a hold (all three rows have one); in the destructor's
change of the +0x61C machine, its logger (+0x10; ours stops at 0x0010BEB4, as StateMgr's change does) and the two
checks of a member pointer's adjustment for 0 after its low bit was found set (they cannot be taken). The state-0x61
cases set the machine's state by hand (`set M current 61`) and give the +0x61C machine its handlers through the
`mgr61c` command, each direct or through a vtable on the original's side.

Breaks: every check fails when broken but three, whose breaks are equivalent changes:
- The stick compared as an unsigned word: the squared length is a sum of squares, and the 3DS runs with default NaN
  (FPSCR 0x03000000), so its sign bit is never set.
- The room's +0x08 compared without its sign: every row's +0x08 is small and positive.
- StageOut's row 1 replaced by row 0: past their keys the two rows are the same.
The 0.0 taken from StageInTornadeJump's height is not broken: x - 0.0 is x for every x.

### Stairs and scrolling (ALBW-253)

Kind 14's ZeldaScroll (0x5F), LayerScroll (0x60), StairUpOut (0x63), StairDownOut (0x64), StairUpIn (0x65) and
StairDownIn (0x66), in `src/game/player/action_stage` beside the kind's other states (above), with the helpers only
they call: 0x003A5CFC (the stair actor nearest Link), 0x003A7928 (the stairs' walk) and 0x00121E74, which runs on into
0x00121E7C (the stairs' view). 0x61 and 0x62 are below ("Crossing through a fissure").

**The stair actors.** Both searches go over the game's actors of kind 0x167 (the word at 0x006935FC) through
0x005841A8 on [0x00706E20], from its +0x3DBC0 to its +0x3DBC8, one slot after another, and take those of the type at
0x0072665C whose halfword +0x2E is the one wanted: the first found, then any strictly nearer by the squared distance
(x, then y, then z; a NaN distance is never nearer). 0x003A5CFC measures from Link's place; 0x00121E7C from the place
[0x0070FB60]+0x1C points to.

**Entered.**
- ZeldaScroll: +0x70 is Link's place moved along the machine's +0x88 by its +0x8C (the sine table inlined); +0x58 is
  +0x88 turned half round. Unless the Player's +0x5B0 is exactly 1.0, +0x8D (and the byte at +0x40) says whether the
  +0x5F4's +0x3B4C points against the way to +0x70 (the dot product below 0, NaN not). From kind 8 +0x89 is set,
  animation 0x63 plays on both channels (over 30 frames from SwimDive, 6 otherwise) and the x and z speed are cleared;
  from Jump (2) +0x8C is set and animation 0x11 plays. The machine's +0xBE is cleared. With the Player's +0x620 the
  actor of that number, of the type at 0x007260D0 and answering 0 at its vtable +0x6C, gets 0x001DC3C4 with a zero
  vector and 1. Then 0x002DEFCC on [0x00711F50].
- LayerScroll: +0x88 is the request's first byte; from 5, 0x0028C8EC (1) on the model; the machine's +0xBE and +0x8A
  cleared.
- StairUpOut and StairDownOut: the machine's +0xBE cleared, +0xE1 set, +0xBC the request's third word. Its actor
  (0x0052FBA0) must be of the type at 0x00725B48, or nothing more. +0xCC and +0x70 are its place; +0xC0 is its place
  2.0 out along its way turned half round (5.0 for StairUpOut in the room of kind 0xE and number 0), y cleared.
  +0xD8, +0x58 and +0xDC are its way; +0xE0 and +0xB9 cleared. Then the view (below, its first flag set for
  StairUpOut), and the handle's value cleared at once.
- StairUpIn and StairDownIn: the stair actor nearest Link with +0x2E 3 (StairUpIn) or 2; +0xE2 says whether there is
  one, and with none nothing more. +0x70 is its place; +0xC0 1.0 behind it (its way turned half round, y cleared);
  +0xCC 2.0 to one side of +0xC0 (StairUpIn, its way turned three quarters, the length -2.0) or 1.0 to the other.
  +0xD8 is the turn Link walks round: 512673920 (about 43 degrees, 0x4DF47644 as a float) or twice that; +0x58 starts
  at the actor's way plus the turn less a quarter (StairUpIn) or less the turn plus a quarter. +0xC4 is the climb, 3 / (2 pi times 2, times 2) times 8 for StairUpIn,
  3 / (2 pi times 2) times 5 for StairDownIn, taken from +0xD0 (StairUpIn) or added to it.

**The view** (0x00121E74 on [0x00708998] gives 0x00121E7C its +0x18, the handle, and two flags): the stair actor
nearest [0x0070FB60]+0x1C with +0x2E 2 when exactly one flag is set, 3 otherwise. The middle of its box (its +0x40C's
+0x18's +0x34: the least corner, then the most), at the height of that place, moved half the box's depth (its most z
less its middle z) along the actor's way turned half round (0x00115154). Row 0x23 of the table at 0x00708AA0 (44 bytes
a row) for the first flag, 0x24 otherwise, copied; its +0x08 turned by that way, and when the way is exactly 0 its
+0x1C moved by [0x00708998]+0x18's +0x1BC less the middle's x. All go to 0x00120FBC with the row's +0x28 (0 with the
second flag), 0 and the vector (-1, 0, -1); the answer is the row's +0x2A. With no stair actor the original reads its
+0x40C through null; ours stops there (FIX (A), docs/fixes.md). Our side reads the row through the host
(`cameraRow`); whether anything writes the table is not checked (code.bin has 54 references to it).

**Each frame.**
- ZeldaScroll: the +0x604's +0x52C set. On frame 1 +0x70 again, +0x58 the machine's +0x88 (not turned), and the push.
  At 400 frames it is over; otherwise with +0x5B0 exactly 1.0 Link walks to +0x70 at 0.11 keeping his way (0x003A762C,
  its second argument set); otherwise the byte at +0x40 is +0x8D, his x speed -0.07 (backward) or 0.07, and it is over
  at 60. His way chases +0x58 by an eighth (0x0051D2CC). Over: with 0x0052E8A0 yes and [0x0070B728]'s +0x44 set and
  the machine's part 2, state 0x98; otherwise once the part lets go (0x003A78A8): after kind 8 0x0028D7A4 (1.0) on both
  channels and state 0x3F, after Jump state 7, otherwise Wait or Move by the stick; with +0x5B0 1.0, 0x00341A34 with
  Link's place, 1 and 1; then 0x004EA118 on [0x00711F50].
- LayerScroll: nothing (the handler's return).
- StairUpOut and StairDownOut: 0x001DC928 (0), [0x0070BB18]'s +0xFA9 set, the +0x618's +0x30 raised to 1. Up to frame
  10 (15 for StairUpOut in that room; the frame compared unsigned) his way chases +0x58 by a tenth and he walks
  (0x003A7928) toward +0x70 times t plus +0xC0 times 1 - t, t the frame over the count (StairDownOut: the frame times
  0.1; neither can pass 1.0), stopping on the last frame; on it +0xD8 becomes +0xDC. Then +0xD8 turns a degree a frame
  (the word at 0x00711D18, 11930465, set by 0x005F77F0; less for StairUpOut, more for StairDownOut), his way chases it
  by a fifth, and he walks toward +0xCC 10.0 out along it (y cleared). From frame 80, once, the part at the machine's
  +0x70 answering 0x002FD11C (1) sets +0xE0 and +0xB9. His y speed is 0.02 on StairUpOut, -0.01 on StairDownOut.
- The stairs' walk (0x003A7928): the gap across the ground to the place; when it is at most 0.02 (the float's bits
  compared) and he should stop, he stops there; otherwise his way to it (0x004D80EC). His speed is the way's sine and
  cosine times 0.02 (0 stopped), its y as given; 0x002D5350 with five times the speed.
- StairUpIn and StairDownIn: [0x0070C8E0]'s +0x10 is the spot. With no stair actor, or past frame 140, Link is put on
  the spot with [0x0070C8E0]'s +0x28 as his way, and Wait. Otherwise his speed cleared (sead's Vector3f::zero),
  0x001DC928 (0), and [0x0070BB18]'s entries given the spot (as StageIn's). On frame 1, when the sine of +0x28 is
  under 0.5 in size (within 30 degrees of the axis the table's first value is 0 on), the view, its first flag set for
  StairUpIn, second set; its answer goes to +0xF6. From frame 1 the +0x618's +0x30 raised to 1; on frame 33 the handle
  let go (0x002E1B70) and its value cleared; 0x002D5350 at 0.1 (0x3DCCCCCC). Up to frame 60 +0x58 turns a sixtieth of
  +0xD8 (signed, truncated; less for StairUpIn, more for StairDownIn), his way a quarter turn off it, and he is put at
  +0xCC plus 2.0 (StairUpIn) or 1.0 along +0x58 (y 0), +0xD0 having moved a sixtieth of the climb (0x3C888889). After
  60 he goes toward the spot at 0.06 across the ground; within a squared distance of 0x3B6BEDFA (bits compared, in
  three dimensions, then across the ground), or with the way's length 0 or NaN (0x00115DC8, whose answer ours now
  returns too), he is put on the spot with its way, the handle let go, 0x001DC928 (1), Wait and +0xB9 set.

**Who asks for these states.** In code.bin two places ask for ZeldaScroll with a constant, both in the machine's
updateCE (0x002904F8): at 0x00291028, when the machine's +0xD8 record is set, and at 0x002913E4, for the exit actor at
the machine's +0xD4, with +0x88 the way from Link to that actor (0x0068C690) and +0x8C 5.0. The same code picks
StageOutFalling, StairDownOut, StageOutTornade or StageOut by the exit actor's +0x2E. No instruction asks for
LayerScroll with a constant (searched: a `mov r1, #0x60` within seven instructions before a call of 0x002D55D0 or
0x002D55E8: none); what asks for it is not checked. Which rooms use ZeldaScroll and which LayerScroll is the rooms'
data, not the code: not checked.

**The handle.** StairUpOut and StairDownOut clear the handle's value right after the view hands it to 0x00120FBC,
where StairUpIn and StairDownIn keep it until frame 33 and let it go (0x002E1B70). What 0x00120FBC puts in the handle,
and what clearing it means, is not checked.

**The tests** (test_link_action_stage.py): link_stage_scroll, link_stage_stairs_out and link_stage_stairs_in. The
stair actors are three blocks on the game's list (one slot per pointer on our side, four bytes on the original's),
each answering the type checks in turn. A stairs case whose view finds no stair actor is a fault case: the original
must fault at 0x00121FE8 and ours stop there with exit 91. The 0x003879AC stub now prints the place's three words on
both sides, so StageIn's cases compare the place given to [0x0070BB18]'s entries too. Coverage on the original's side,
measured once over the three: every instruction and both ways of every condition of the six cases and the three
helpers but for: the type objects' first making (0x007260CC, 0x00725B44, 0x00726658; their guards set); the clamp of
t at 1.0 in StairUpOut and StairDownOut (0x003A908C, 0x003A9260), which no frame reaches; and the inlined bounds
check of [0x0070BB18]'s entries, as StageIn's. The cases also write rows 0x23 and 0x24 of 0x00708AA0 apart (the
`row` command, on both sides), as code.bin has the two the same, with their +0x28 and +0x2A both 0x3C; the angles
whose sine from the table is exactly 0.5 (0x1555BD32, 0x6AAA42B2) and just under (0x1555BD1B, 0x6AAA42D6) were
found by search. The 0x004D80EC stub now prints the target's three words on both sides, so every walk's target is
compared.

Breaks: every check fails when broken but ten, whose breaks are equivalent changes:
- The nearest-stairs compare written as "not at most": with the VFP's flags that is the same test as "above", NaN
  included.
- The box's middle y from other corners: the place's height replaces it.
- The +0x1C's move by the box's middle x after the push rather than before: it is made only when the way is exactly
  0, whose sine from the table is 0, so the push has no x.
- The +0x618's +0x30 raised when below 1 rather than at most 1: 1 stays 1.
- The stairs' walk's gap compared as a float (at most 0.02, NaN not) rather than by its bits: a square root is never
  negative.
- The machine's +0xBE cleared again in ZeldaScroll's and the Out stairs' enter: the kind's head (0x003A5EA4) has
  cleared it already. (Two breaks.)
- The In stairs' first distance test (in three dimensions) dropped or made "at least": the test across the ground,
  which follows, is never above it. (Two breaks.)
- The length's test "above 0" made unsigned: a length is never negative.

### Crossing through a fissure (ALBW-254)

Kind 14's UraOmoteIn (0x61) and UraOmoteOut (0x62), "ura" and "omote" being the back and front of a thing: Lorule and
Hyrule. Both are in `src/game/player/action_stage`, with the helpers only they call: 0x001E97D8 (the points turned
half round), 0x00432E58 (the points through a matrix), 0x0016CEA0 (the blend), 0x0013346C (an animation sampled),
0x004EAA8C (0x004102BC with 4 and the side turned over), 0x00296090 (running into 0x00296098) and 0x002964A4 (running
into 0x002964B8), and the slit image's start (0x002D48B4), place (0x002D4A7C) and step (0x002D4AA8) in
`player_parts`. 0x0048B5D4 (a quaternion from an axis and an angle) is `quat_from_axis_angle` in `mtx_math`.
UraOmoteOut takes Link out of the world he is in and into the wall's fissure; UraOmoteIn brings him out on the other
side. The slit image is the Player's +0x61C (above): UraOmoteOut fades it in (state 1 over 0x32 frames), UraOmoteIn
fades it out (state 3 over 0x28 frames); a start into the state it is in already does nothing.

**The slit image's matrix.** Both build it from the +0x5F4's axes: its x is +0x3B64 and its z +0x3B4C negated, both
turned round when Link's +0x5AC byte says so (set for UraOmoteOut, clear for UraOmoteIn), its y +0x3B58, and its place
the offset (0, 0, -5) along those axes (the vector at 0x007965E4, which the static initializer 0x005F77F0 sets) plus a
point: +0x3B40 for UraOmoteOut, for UraOmoteIn the fissure's place moved onto the line along +0x3B64 through +0x3B40.
Placing it sets bit 30 of the set's flags, copies the matrix to the set's +0x80 (0x001151EC) and hands the set to
0x004CEAF0.

**The step** (each frame, 0.05 for UraOmoteOut, -0.05 for UraOmoteIn): unless its +0x38, the slit image's state runs
its frame and counts it. Then the first emitter's +0x110 and +0x128 move by the speed times 25, held to -1..1 by the
float's bits (a NaN goes to its sign's end), times -0.003 and -0.0025, and are kept within 5 of 0 the same way; the
emitter's flags gain 0x6000. Unless it is asleep, its animation steps and is applied to the set.

**Entered.**
- UraOmoteIn: +0xBB cleared. The fissure is the actor of kind 0x167 and the type at 0x0072665C nearest Link (the
  stairs' search, by the distance's square root, starting from 9999.9: one further away is not found); with none the
  original reads its place through null, and ours stops there (FIX (A), docs/fixes.md). The +0x604's +0x52A set; the
  points 0x002C1658 answers for the +0x604's +0x28's +0x08 turned half round about the +0x5F4's +0x54 through its
  +0x30 (with a count of 0 not at all). Link is put (0x001DE378, way 0) at the fissure's place, 5.0 along +0x3B4C
  (-5.0 when the byte at +0x40 is clear), 0.125 back along +0x3B64 and 0.05 up; that place is +0x3B40. Then 0x002D3110
  (1) on the +0x28, the slit image started (out) and its +0x38 set, the filter "Environment/PESlitFilter.bch" on
  [0x0070BB80] (0x0027033C, 0 and 1), and the blend: 0x001696F8 on its +0x1C's +0x0C with a list of one, entry 1 when
  the byte at +0x40 is set and 0 otherwise, when that +0x0C exists and its +0x04 is above the number.
- UraOmoteOut: +0x98 is the request's actor (+0x04, never null: its one request, 0x0029126C in the machine's updateCE,
  sends the machine's +0xD4 when set); +0xB8, +0xB9 and +0x9C cleared, +0x94 the Player's +0x5C0. When flag 0x161 is
  clear (0x00584B94 on [0x0070B728]) and the actor's kind (+0x2E's low byte) is 5 and its +0x32 is 10, the game loads
  "Environment/SlitChangeFirst.bch" from the archive "World" (0x00504D48 on [0x0070BC28]) and takes its first
  animation into +0x9C: its length to +0xAC, the frame +0xA0 and +0xA4 0, the speed +0xA8 1.0, +0xB0 and +0xB4
  cleared. With no resource, or one with no animation, the original reads through null; ours stops there (FIX (A)).
  Then +0xBB set, the slit image started (in) at +0x3B40 and its +0x38 set, the byte at +0x40 copied to 0x007128A8,
  0x004102BC (4, the byte with bit 0 turned over), the machine's +0xBE cleared.

**The blend's leftover.** 0x0016CEA0 fills its list's entry on the stack and writes one word of it, +0x14, as `lr`
with its low byte set (`lr | 0xFF`): its caller's return address with 0xFF below, 0x003A6DFF from UraOmoteIn's enter,
0x003A8BFF from UraOmoteOut's frame. Only the low byte is read: 0x001696F8 hands the list to 0x00169344, which reads
+0x14 as a signed byte (0x001693F8). Below 0 the play takes the animation's own loop bit (its +4, bit 0); 0 or more
gives 0 or 1. The upper three bytes, the compiler's leftover in `lr`, are never read. Ours keeps the byte alone
(`BlendEntry::loop`, -1), and the tests compare the low byte and leave the upper three out.

**Each frame.**
- UraOmoteIn: +0x38's first word -0.05 (the byte at +0x40 set) or 0.05; the step; the +0x604's +0x52A set up to frame
  0x5F; [0x007142C8]'s +0x33E gains 4. Frame 0x1E sets +0xBB; 0x46 clears the slit image's +0x38 and bit 0 of
  [0x0070B960]+0x2C1E; 0x4B 0x00270784 (0x14) on [0x0070BB80], 0x00271D94 on [0x0070BC60], 0x00270878 (0) when the
  machine's +0xC0 byte is set, and when 0x00540304 on [0x00711F50] says no, 0x0058843C with the room: yes sets the
  sound's +0x7D and calls 0x004EC4FC (0x3C, 1), no calls 0x004EC4FC (0xA, 1); what each stands for is not checked; 0x58 clears flag 0x3C4;
  0x5B 0x002D3110 (0) on the +0x28; 0x5F remakes the +0x5F4 (0x001FE4C0) and the +0x5AC record (0x001E45E0) keeping
  its first byte, clears +0x5A8 and +0x5B0, puts (-1, 0, 0) at +0x5B4 and turns +0x3B4C and +0x3B64 round. Once the
  slit image is asleep and past frame 0x7D (unsigned), when the part at the machine's +0x70 answers 0x002FD11C, Wait
  or Move by the stick. Every frame "SE_S_URAOMOTE_AFTER" (0x00587B50).
- UraOmoteOut: +0x38's first word as above; the step; [0x007142C8]'s +0x33E gains 4; at frame 1000 +0xBB is cleared.
  Up to frame 45 (10 when the actor's kind is 5 and its +0x30's low byte is 5 to 8; what +0x30 stands for is not checked) the
  slit image is placed again each frame; after, the +0x604's +0x52A is set. Frame 5 clears the slit image's +0x38,
  0x14 sets flag 0x3C4 and 0x15 0x002D3110 (1) on the +0x28. While the slit image is Active, bit 0 of
  [0x0070B960]+0x2C1E is set. Frame 0x14 also calls 0x00270954 on [0x0070BB80], the filter again (0x0027033C, 0 and
  0x14), the blend and 0x002706E0 (-1).
  With SlitChangeFirst, from frame 0x78: +0xB8 ends the frame; unless +0xB9, the frame +0xA0 moves by +0xA8 (+0xA4 the
  one before), wrapping round the length with +0xB4 (counted in +0xB0) or held to 0..length; 0x0013346C samples it
  (a looping animation's frame taken into 0..length, a frame below 0 first raised by whole lengths; any other's held
  there), each column of the sample's matrix scaled by its scale, and that matrix taken into the fissure's frame (W·M·W⁻¹,
  W the +0x5F4's +0x3B4C, +0x3B58, +0x3B64 and +0x3B40 as columns) and written to the +0x28's +0x08's +0x1F0. When
  it does not loop and has reached its end (0 going backward, the length otherwise) the matrix there is made the
  identity, and the end follows. Without SlitChangeFirst the end follows once the slit image is Active past frame
  0xB4 (unless +0xB8, which ends the frame, or +0xB9).
  The end: when the part answers 0x002FD11C, flag 0x161 set (only when SlitChangeFirst played), +0xB8 set,
  "SE_S_URAOMOTE_TO_URA" (rooms of kind 0, 2, 4, 9, 0xA, 0xB, 0xC, 0x12 and 0x16) or "SE_S_URAOMOTE_TO_OMOTE"
  (0x00587F74), and 0x00296098 on the sound's +0x4C. Unless +0xB8, "SE_S_URAOMOTE_START" (0x00587B50), the sound's
  +0x40's +0x84 cleared and 0x002964B8 with the frame.

**Who asks for these states.** Of the 274 calls of the request functions 0x002D55D0 and 0x002D55E8 in code.bin, one has
`mov r1, #0x62` within the seven instructions before it (0x00291268, the call at 0x0029126C) and none `#0x61`. What
asks for UraOmoteIn is not checked.

**The actor in the request.** The request's parameters are eight words on the 3DS, and UraOmoteOut's actor is a
pointer in the word at +0x04. Ours keeps it in a typed field, `RequestParams::actor`, and leaves the word 0 (FIX (A)).
Only 0x0029126C's request carries it.

**The tests** (test_link_action_stage.py): link_stage_fissure_in and link_stage_fissure_out. The slit image is made by
its own constructor (`slit`, as test_link_player_parts.py) and put at the Player's +0x61C before the kind's action is
made. The fissures are two actors on the game's list. A case with no fissure, or with SlitChangeFirst missing or
empty, is a fault case at 0x003A6A10, 0x003A7048 or 0x003A706C. The request command takes `@NAME` at +0x04 for the actor (the word on the
original's side, the field on ours), and the 0x001E45E0 stub writes the case's `ret remade` word over the +0x5AC record. Coverage on the original's side, measured once over the two: every instruction and both ways
of every condition of the four cases and the helpers but for: the type object's first making (0x0072665C's guard,
set); the slit image's change of state inlined into its start (0x00663BDC's body: an exit handler, which none of its
four states has, a timeline, a virtual handler, no state at all), and a fade of 0 frames (the states pass 0x28 and
0x32); in the step, a virtual handler, a timeline (0x00352210), and a push inside -1..1 (the states pass only
plus and minus 0.05, which times 25 are past it); and 0x00432E58's inlined bounds check, which cannot fail.

Breaks: every check fails when broken but seven, whose breaks are equivalent changes:
- The fissure search's "nearer" made "at least as near": only the fissure's place is used, and two at the same
  distance are at the same place only when they are the same place.
- The points turned only for a count above 0 rather than not 0: a negative count runs no loop either way.
- The blend's return address one instruction off: its low byte is set either way.
- The step's speed made -0.04 or 0.06: times 25 either is past the clamp at -1..1, as -0.05 and 0.05 are. (Two
  breaks.)
- The non-looping frame's "past the length" made "at least the length", and the animation's end tested as "at least
  the length" rather than "equal": a frame that does not loop is held to the length, so it is never past it. (Two
  breaks.)

### What a scene does with him

Kind 20 (vtable 0x006DD720; `player/action_scene.*`) is every state that something other than the player puts him in: scenes, warps, the witch's
broom, a bandit who drags him off. A state is entered by 0x002D7168, one case for each, and every one of them
first sets his model's +0x100 to 1. Ported are the constructor (0x002DA3A4), the destructor (0x002DA4B8) and the enter handler with all they ask.

| state | entered at | what happens as he enters it |
|---|---|---|
| 0x7E OneAnm | 0x002D71E4 | one motion, its number the halfword at +0 of the parameters (below); shown again when he comes from DemoNoMainGame |
| 0x7F RailWalk | 0x002D7830 | +0x70 the stage's rail whose number is the parameters' byte +2, none when there is none; +0x74 their byte +3; where the rail begins (+0x80) and how long it is (+0x8C) |
| 0x80 Pullup | 0x002D78DC | +0x90 the number of the actor that does it (the word at +8, as in all below) |
| 0x81 TakeAlong | 0x002D78EC | the same, and +0x76 cleared |
| 0x82 TakeAlongBandolero | 0x002D7904 | the same; he faces away from the actor, when it is of the type at 0x00726A64 |
| 0x83 WarpHoleOut | 0x002D79C8 | +0x94 where the hole is (type 0x00725B48; else where he stands), 0.15 on along z; he stops, lit; the hole is told (its slot +0x4C, type 0x0072688C); +0xF9 and +0xFA what the actor of the type 0x00725FB8 has at +0x478 |
| 0x84 WarpHoleIn, 0x88 WarpSagesIn | 0x002D7E48 | he is put 0.15 on along z, lit; sounds may start again (0x004EB178) |
| 0x85 WarpFloorOut | 0x002D7C70 | he stops, lit; +0xA4 how fast his motion plays; with the parameters' byte +5 not 0, the place at their word +0xC is kept for the cover (+0xF4); the effect "Go" of the floor (0x0019C330, type 0x00725E88) |
| 0x86 WarpFloorIn | 0x002D7D68 | he faces as the kind began (+0xB4); half of +0xA8 is taken off his place; +0x6BC of him 1; sounds may start again |
| 0x87 WarpSagesOut | 0x002D7DCC | he is put 0.15 on along z and stops, lit; "SE_S_WARP_HOLE_SAGE_IN" |
| 0x89 BroomRide | 0x002D7E7C | +0x100 and +0x10C where he is; he stops |
| 0x8A BroomWait, 0x8B BroomTransferOut | 0x002D72D0 | nothing |
| 0x8C BroomTransferIn | 0x002D7EE0 | +0x100 where he is; the lights (0x0070BB18's entries) put 25 above him; the way in's event over (0x002FD11C) |
| 0x8D BroomLandA | 0x002D7FC4 | +0x77 cleared |
| 0x8E CrossResult | 0x002D7FD4 | a motion for how a StreetPass battle ended (so its name says), the halfword at +0 (+0x124): 0x89 with "SE_PL_EVENT_CROSS_SWORD_UP" and face 3, 0x93 with face 4, 0x94 with face 5; the last two put his things away (+0x84 of the machine 0xFF) |
| 0x8F DemoWalkToTarget | 0x002D80F4 | +0x94 the place at the parameters' +0x10, +0x58 the way at their +0x1C |
| 0x90 DemoNoMainGame | 0x002D812C | all of him hidden (0x001DC844) |

"Lit" is 0x001DE2B0 and 0x001DE330: a color laid over his model and his 25 things, and their own colors back.

**OneAnm's motions.** Both halves of him play it, blending over 6 frames unless said. +0xFD says what comes after; the names are from the sounds
that go with them. "Away": his things are put away (0x002919DC) when the parameters' byte +4 is not 0.

| motion | +0xFD | what else |
|---|---|---|
| 0x00 | 1 | over 25 frames; away |
| 0x53 | 2 | without blending; +0x166 of his moves cleared |
| 0x70 | 1 | the Triforce held up: face 1, its sound, away; he turns half round |
| 0x72 | 0 | over 24 frames; away; his model's +0x100 is 0. On ground of kind 0xC with 0x80 of its flags it is the motion 0x63 and +0xFD is 1 |
| 0x73 | 0 | the sword held up: its sound, face 3, away; he lets go of what he holds (0x001DC3C4) |
| 0x74 | 0 | without blending; while he holds something his upper half plays 0x59 |
| 0x89 | 1 | the sword held up after the Triforce: face 3, its sound, the music stopped, away, the effects "TriForceGet" and "TriForceGetPose" |
| 0x8F, 0x90, 0xAF | 1 | away |
| 0x9B | 3 | +0xFE is 0x9C, the motion after it; away |
| 0xAA | 0 | |
| 0xAB | 0 | +0x166 of his moves cleared, +0x6C6 of him set |

Any other number plays nothing, and what the state before left goes on.

**How long a rail is** (0x005469FC): 20 straight pieces along one curve from its first point to its last. The points between are not looked at. The
curve's handles are the first's +0x24 and the last's +0x30, or with +0x74 at 0 the first's +0x30 and the last's +0x24. The sum starts from the
first point of the rail at the action's +0x70, not of the one it is given; RailWalk gives it the same one.

**Letting go** (0x001DC3C4): what he holds, when it is there, of the type 0x007260D0 and has its +0x4F1 set, is asked through its slot +0x5C, given his
number and a speed. When it answers 0 he keeps it. Otherwise he has nothing any more, and with the last argument not 0 the actor's +0x2E0 is given 2.

**Leaving the kind** gives back his +0x166, +0x6C6 and his model's +0x100, and shows him again after DemoNoMainGame; none of it while the machine's
+0xC8 is set.

Left as stops:

| address | bytes | what |
|---|---|---|
| 0x002D8484 | 7,968 | a frame of any of the 19 states |
| 0x002D815C | 808 | the kind's slot +0x18; who calls it was not checked |
| 0x0038F194 | 64 | WarpFloorOut's cover is all in (0x006E6DEC's slot +0x0C): he is put at the place kept, and WarpFloorIn asked for |
| 0x001E4A5C | - | the slot +0x5C of what he holds, in two of the fifteen classes built on 0x007260D0; the others have eight more, and none is ported |

In play his machine asks the game for all of it (`player_host.h`). What only the actors answer has nothing ported behind it: the hole's slot +0x4C, and the slot +0x5C above.

**How it was compared.** `link_scene_motions`, `_warps`, `_carried`, `_rail` and `_left` run the constructor, destructor and enter handler as the original's
own code: every call in order and every field. `link_scene_through_0` to `_5` go through the states and motions on a whole Link from the player's files:
every byte of him, his parts and what is drawn of him, with the actors answered as not there. `link_scene_hidden`, `_colored`, `_asked`, `_missing` and `_go` call each function by itself.

### Not checked

- What the kinds stand for in play beyond their states' names, which actors offer which kind, and what +0x5B0 and
  0x00552FC0 stand for.
- The halfword at +2 of a state's row.
- What +0x1C and +0x20 of an action are for (0x002927A0 calls +0x20 before asking for a damage state), and who calls +0x18.
- What 0x0052E5E4's rows at the Player's +0x694 hold (an item's number at +5 of each, by the code), which of the 3DS's
  buttons the pad bits 0x10, 8, 2, 0x2000 and 0x4000 are, and what the Player's +0x440 to +0x458 stand for (the item
  kinds compare them with 3, and +0x440 with 1); what 0x0018B874, 0x004E2880, 0x00148724 and 0x0051E5F8 do.
- Whether anything outside 0x002927A0 and the actions asks for a state change (0x002D55D0's callers are not counted).
- Which of the 178 states the game ever enters.

## Round a corner

`0x00341458`, with `0x003405D8` for each of its lines (`src/game/player/link_corner.cpp`, `PlayerPart604::roundCorner`
and `wayBlocked`). His step calls it (not ported yet).

It does something only when all of these hold: he has a way to go (+0x59C is not three zeros); bit 1 of +0x324 is clear;
and one of the walls he touches (+0x348, those with their byte at +0x3C0 set) faces against that way, its product with it
under -0.95 (about 18 degrees of straight at him).

1. A line one unit long along his way, from half a unit to one side of him, 0.1 above his place.
2. **Met nothing:** he is moved toward that side. The other side is not looked at.
3. Met: the same from half a unit to the other side. Met too: nothing is done. Nothing there: he is moved toward it.

Moved: as far as his speed across the ground is long is added to it across the way he looks, and then each of the
speed's x and z is held to 0.08 either way, **0.02 in deep water (kind 0xC with bit 7 of +0x328) and on ice (kind 9 with
bit 1)**. So the limit holds his whole speed of that frame, not only the part that was added.

A line is asked of the whole world (`CollisionMgr::line`): the mask 0x18, his own number passed over, 0.1 at +0x2C and
(0, 0.1, 0) at +0x30, the faces gathered before when +0x16C is set, the lists 0xFF. Its listener is his part's own at
+0x1B4 (`0x003427A0`), which with +0x16D clear counts everything; `0x00341458` always asks that way. `0x003405D8` keeps
the line's direction at +0x1E8 and its third argument at +0x16D for that listener.

## His head

`Player::look` (`0x001DD1D8`) with something to look at turns the way to it back toward the way he faces, by
`0x004D891C` (`way_held`, `src/game/common/way_math.cpp`): the angle between the two (`0x004D89B8`, 0 to pi), times the
share asked (1), held to the most (50 degrees), and then the way that far from the first to the second (`0x004D8650`).

`0x004D8650` turns the direction evenly round (a slerp) and takes the length evenly between the two. Its edges:

- two ways within 0.999999 of the same direction are mixed in a straight line;
- within that of opposite, it goes round by a quarter turn about a given axis (the length then goes by the share within
  its half, as the direction does). **Player::look gives no axis**, and the two are mixed in a straight line: the
  direction stays the first's until half way;
- a share of 0 or less answers the first way, 1 or more the second.

The arc cosine is the C library's (`0x00590570`, `albw_crt::acosf`), with its square root that sets errno
(`0x00601AA0`).

Compared: `link_corner` (the corner on a Link made whole, the lines' answers made up), `link_head`.

## What can hit Link

`src/game/player/hit_receiver.*`: the object at the Player's +0x608 (`HitReceiver`; made by `0x003623F8`, moved each frame by `0x00361C34`, taken apart by `0x00362808`). The binary has no names for any of it; ours follow what the code does.

Link's drawn body plays no part in what touches him. Six plain shapes stand round him instead, and each has its own job. Two of them answer when something else in the world looks for him; with the others his own code looks for what is near him. A place below is above his feet unless it says otherwise, and "ahead" is the way he faces.

| shape | how big | where, each frame | what it is for |
|---|---|---|---|
| `body` +0x1C, a ball | radius 0.4 (more in five states, below) | 0.4 up | **what others touch**: its target is in the collision's list 8. The first of the two with which he looks for what hit him (`0x003617B0`) |
| `head` +0x78, a ball | radius 0.4 | 0.4 above his head joint | the second `0x003617B0` tries |
| `ahead` +0xD4, a ball | radius 0.5 | 0.5 up, 0.5 ahead | what the action button finds (`0x00361A20`) |
| `around` +0x130, a ball | radius 1 | 1.0 up | what `0x00362104` asks about, when the button found no one |
| `guard` +0x18C, an upright cylinder | 1 wide, 1.5 high | 0.3 ahead of his center joint, its middle 0.75 up | what `0x00361910` tries before a hit is taken |
| `painting` +0x1F8, the same | the same | only while he is a painting: ahead of him by twice his +0x604's +0x54, its middle 0.75 up | **what others touch of a painting**: its target is in list 14 |

**By his state.** Three things change, and nothing else does:

- **`body` is bigger** in SwordWalk, AnmFromFlow and FlowRailMove (1.25 times) and in DashShot (1.2 times): `0x0052E860`.
- **`body` is somewhere else** in SwimDive, where it is at his center joint.
- **Others can't touch him at all** in part of DashBreak, when he has run into something and hops back (`0x0054012C`): from the state's second counted frame on, for as long as he is no lower than where he stood when he ran into it. If he falls more than 1 below that, he can be touched again. DashBreak's `body` is also placed straight on
  his feet, which is the same place as ever.

**As a painting** (the Player's +0x5B0 not 1.0) only the second target answers, and otherwise only the first. So a thing has to look in list 14 to hit a painting. The two clips that watch for Link look in both (docs/stages.md).

**Quirks kept**: `body`'s place is all of his own and none of his head joint's (times 1 and times 0), so a head joint that is no number would make it none too. Each frame asks whether his hearts are low (`0x0052EEA4`) and drops the answer. When he is made, `head` stands at his feet until the first frame. `around` starts 0.5 up and moves to 1.0.

**Whether his hearts are low** goes by how many he can have, in quarters: 4 of 12 (one heart of three), 6 of 16 or 20, 8 of 24 or 28, 10 of 32 or 36, and 12, three hearts, of anything else.

**Left as stops**: what four of the five delegates do with what its shape found (`0x00361B04`, `0x00361FA4`, `0x00361BEC`, `0x00362198`; the fifth, `around`'s `0x003623E8`, only notes that there was something, and is ported). How a target finds whether it is touched, and what these are told, is in docs/collision.md, "Who is hit".

**Test**: `link_hit_shapes` (`tests/differential/test_link_hit_shapes.py`, `tests/objects/hit_run.py`) makes it for a made-up Player on both sides, beside actors and other targets, and moves it through all 178 states, free and as a painting, with his place, his way and his two joints drawn anew each time, numbers that do not compare among them. The whole object
and the collision's lists are compared after each step.

**Not checked**: which enemies and hazards look in which list; whether he still finds hits by himself (`0x003617B0`) while others can't touch him in DashBreak; what `around` is asked about.

## How Link moves

What plays his drawn model (docs/link-models.md, "His body") each step of 1/60 s: `src/game/player/link_motion.cpp`, and the turning of his joints in `player_model.cpp`. Decompiled by hand from the
machine code. His actor calls `LinkModel::step` (`0x0028C068`) once a step, from `0x001DC9C8` ("What is shown of him").

### Choosing a motion

His motions are numbered 0 to 0xAF; the table at `0x0070FC30` has each one's name, whether it goes round, its speed, its first frame and its last (all are -1: the animation's own). 103 play once and 73 go
round. Nearly all move on by a frame a step; ten stand still, two go at half speed, one at three quarters, one backward.

His upper and his lower body each have a motion of their own (`LinkModel::Motion`). The code of his states asks each for a number (`ask`, `0x0028D580`), and the next step starts it.

- **What he holds changes the number.** Ten motions have a version with the shield (the names end in S): waiting, walking slowly, walking, dashing, the sword stroke and going from it to holding the sword out, holding it out, crossing
  swords, and the two spins. It is asked for in their place
  - when he has a shield (item 1), +0xC3 of his state machine is 0, he is no part of a wall, and no item is in use (`0x0054000C`);
  - or when he has item 0x24 and no sword, carries nothing, and is in a state without flag 0x200, or in one of talking (`0x0053F164`).

  If neither, and the lamp is on one of his three buttons, three motions have a version with the lamp (the names end in K): waiting, walking and dashing (`0x0052E8B4`). Not while he lights something with it.
- **-2** asks for nothing, and **-1** for no motion at all.
- **One that goes round and plays already goes on.** Asked for again, it is not started anew, and what was asked for before it in the same step is dropped. One that plays once and is asked for again while it plays is noted,
  but starts anew only when the caller says so (+0x05).

`LinkModel::standing` (`0x0053F7CC`) answers which motion he stands about in. The first that is so counts:

| When | Motion |
|---|---|
| +0xC5 of his state machine | 0x87 AppleBite |
| his +0x604's +0x328 has 0x80 and its +0x33C is 0xC: he is in deep water | 0x63 SwimWait |
| he carries something (+0x620), and isn't in a state of getting a thing (kind 19) | 0x59 GrabWait |
| his hearts are low (`0x0052EEA4`) and no event runs | 0x4F WaitAtoB, and once that has ended 0x50 WaitB |
| his +0x6BD is 0, and the place is not of the kinds 7 and 0x25 | 0 Wait |
| otherwise | 4 WaitFight; from Wait, with +0xC4 of his state machine, first 3 WaitAtoFight |

While a motion that leads over to another plays it answers -2, no change.

### Playing it

`Motion::step` (`0x0028D820`), for the upper body and then the lower:

1. What was asked for, when it is another than plays or is to start anew, is handed to the animator (`0x001692F8`; docs/animations.md, "Making one play"). It fades in over the frames the caller gave, or not at all. The first and last frames
   of the table are taken only when they are 0 or more; a NaN is not.
2. The effects and sounds of that name are called for: the motion's own for the upper body, "btm_" and the name for the lower. So a step on the ground can belong to the legs alone.
3. The animator moves on by a frame's worth, unless +0xC8 of his model holds both still.
4. His effects are told the frame, so that what belongs to a later frame starts then (`0x00352210`): list 0 for the upper body, 1 for the lower.
5. The joints are written into the model. The two animators leave out each other's joints, so the halves don't mix; a fade mixes the old motion and the new by their shares (docs/animations.md).

While the first float of the wall's part (+0x5B0) is 0, each step after the first sets the speed to 0 and to twice itself in turn, but only while the joints are written, and nothing reads it there. It may have been
meant to show every second picture of a Link in a wall. It is kept, with its count (+0x18), and changes nothing.

`ended` (`0x0053EDBC`) is so for a motion that plays once and is at its last frame; one that runs backward, at its first or before it. `endFade` (`0x0028D7B4`) shows the new motion alone from then on.

### His joints

Once the motion is in the joints, his model places them one after another and asks about four (`LinkModel::JointCall::placed`, `0x003790A0`). A joint's place is a matrix: its three columns are the ways its axes point.

- **The left shoulder and the left hand** are held level with the ground he stands on. In the sword's strokes and spins and with the net the shoulder's y axis is brought toward the way at +0xBC; while he holds the sword out, crosses swords or has the hookshot
  out, the hand's z axis toward the opposite of it. +0xBC is his +0x604's +0x32C, the way up from the ground, and +0x128 how steep that is (`0x0055B350`); from 45 degrees on the arm is left alone. Each step takes a tenth of what is left, 0.05 at least.
  What the joint kept of its other two axes is made square to that.
- **The head** turns toward what he looks at (+0xD0) while +0xCA is set:
  - no more than 45 degrees to either side of the way he faces, and straight ahead for what is behind him;
  - for what is nearly straight above or below, ahead and half as far up;
  - up or down by a limit: the way's height above 0.8, or 0.6 when he faces within a quarter turn of -z, up the screen, or below -0.6. Past that the height is made 0.4 of itself, and below 0.16 of itself;
  - as a spring turns it: +0x11C of the way left is added to its speed, and +0x120 of the speed is kept (0.1 and 0.6 at first). With +0xCD it is there at once.

  With +0xCA clear the same spring takes it back to its motion, until the speed left is below 0.01. Its size is kept.
- **The chest** is turned by +0x114 and +0x118.

### His flashing

It works on two colors of every material of his (words 1 and 2 past +0x24 of its state), with a color laid over him (bit 0x400 of the state, bit 16 of the instance's flags). Both waves go from half to full strength and back in 16 frames.

- **Red**, after some hits (`flash`, `0x0028C1B0`): 41 steps by the count at +0xF8, the first five without it.
- **A light** while +0xCC is set (`0x0028C5D0`): a green that comes and goes, and violet for the other color. `0x0028FE68` sets it while he can't be hurt.

### The step

`0x0028C068`: his size (+0xFC) and place (+0xB0 added) and the way he faces put in the instance; both motions; the two flashings; the versions of his six parts; and how much of him is to be seen, brought a tenth of the way
to +0x100 times +0x104.

### NaN frames

A clip played from a NaN frame never ends in the original: the loop at `0x003E1F98` takes a full turn from an angle for as long as its bits are those of 65536.0 or more, which a NaN's always are. Nothing here starts one so. The first frame
is the table's when it is 0 or more, and a NaN isn't; the table's own are all -1, and its speeds are plain numbers. Only a NaN given to `0x0028D700` or `0x0028D7A4`, which set a frame and a speed, could. Ours reads such an angle
as 0 (docs/fixes.md, `game_sin_cos`).

### How it was compared

`link_motion_choice`, `link_motion_play`, `link_motion_joints` and `link_motion_whole` run the machine code and ours on the model the player's files make: every number and those past the ends; each of the motions 0 to 0x96 started, and whole ones at several
speeds, held, stopped, changed and faded into one another; the joints on drawn places over many steps; the flashing from start to end; and the whole step over many. Every joint, frame, flag and color is compared, with what is called for of the effects and sounds.

**Not checked**: motions 0x97 to 0xAF, which are read with a stage, played; what +0xC3 to +0xC5, his +0x6BD and item 0x24 are for; what picks the numbers his states ask for (docs/link.md, "The 25 kinds").

## What is shown of him

`Player::ready` (`0x001DC9C8`, `src/game/player/link_shown.cpp`) is the end of each of his steps, and of his being put at a door. After it everything that is drawn of him is decided. Decompiled by hand
from the machine code.

### The order

1. **What he wears.** Each part's version ("One model, and six animations that never play", docs/link-models.md), from the levels of his items. The sheath and the bracelet are left out in three places
   (kind 0, numbers 0x28, 0x2A and 0x2B) and while the engine's +0x25 is 3. The bracelet's picture goes by the save's flag 0xFA.
2. **How he stands**: the ground's way up and how steep that is (`0x0055B350`), the way he faces, and whether the way he looks is more than 20 degrees from it. His joints use them ("His joints").
3. **His pose** (`0x0028C068`), at his place raised by the machine's +0xAC and his +0x724; then his action's own part of it (slot +0x1C); then his joints are placed.
4. **Each of his 25 things** takes its own step (its slot +0x10), if it is there.
5. **All of it is hidden**: his models, his painting, every thing.
6. **What is to be seen is shown again** (`0x001DD530`), below.
7. **His shadow.** Not while he is flat, on his way in (PreWallIn), in the water (SwimWait, SwimAccel, SwimDive; not SwimLand) or not there at all (+0x6BC). It lies between his feet and the middle of his body, by the
   machine's +0xB4: 1 is the feet, 0 the body. Unless that is 0, its height is his feet's.
8. The hint glasses are taken off (the machine's +0xC0) when no button has them any more.

### Which thing for what

First the glasses' picture over the screen: it fades in while they are on and out while they are not, but in states of kind 14, where it is left as it is. Then nothing more is shown when he is not there (+0x6BC), or in the
steps he blinks out: after a hit the machine's +0x7F counts, and he is gone for 10 of every 18 (but not while an event runs, nor with +0x80 set).

**Flat on a wall** he is his painting and its bodies (docs/link-models.md, "The painting"), and the view that takes his picture is put among the views to be drawn. **Otherwise** that view is taken out, and shown are his model, the second one
if +0xC9 asks for it, and:

| What | When |
|---|---|
| his shield (+0x658) | he has it in hand (`0x0054000C`) |
| +0x680 | `0x0053F164` |
| +0x684 or +0x688 | the machine's +0xC5; which one, by +0xC6 |
| the bell (+0x68C) | in BellWait; in WaitBottleMessage when its action's +0x168 is 11; and during motion 0x8A |
| the lamp (+0x65C), at his hip | a button has it, and he is not swinging it (Ignite) |
| the glasses (+0x66C) | they are on |
| the flippers (+0x678, +0x67C) | he has them, and swims (states 0x3F to 0x42) or plays motion 0x63 |

Then what he uses, the machine's +0x84: each number has its thing, and -1, 1, 2, 5, 0xE and anything past 0x17 have none.

| +0x84 | Thing | +0x84 | Thing |
|---|---|---|---|
| 0 | +0x630, the sword, unless +0xC5 is set | 0xB | +0x650 |
| 3 | +0x654, the boomerang: in its states of kind 10, up to step 4 of the throw | 0xC | +0x65C, the lamp |
| 4 | +0x640, the bow, and in BowWait +0x644 | 0xD | +0x660 |
| 6 | +0x648 | 0xF | +0x668 |
| 7 | +0x638 | 0x10 | +0x670, a fruit, until it is eaten |
| 8 | +0x634 | 0x11 | +0x674, a fruit, until it is eaten |
| 9 | +0x63C | 0x12 to 0x16 | +0x664, the bottle |
| 0xA | +0x64C | 0x17 | +0x690 |

**The second model** (docs/link-models.md) is drawn only where `0x001DC928` says so: his states ask for it as he goes in and out of a place, and it says no in the kinds 0 to 5, 8, 0x18 to 0x1A and 0x26, but for number 0xB of kind 2.

### How it was compared

`tests/differential/test_link_shown.py`, with `tests/objects/link_shown_read.py` for the original's side: `link_shown`, on a Link made whole from the player's files ("How he is made in our code"). Every value of +0x84 with each flag, alone
and all together; every state; every motion; every count of the blinking; each part's versions; the places; the shadow; the filter in every way it can stand; no thing in each of the 25 places; what is not there. After a step are compared all there is of him,
both his models, his animators, each thing's own, and what was asked in order, with what was already shown at each. His things are given their models as a stage does (each one's slot +0x08), what he uses in its first version. His painting is the real one, but the four bodies its picture is taken of are the test's own, as what reads them is not ported.

## Making Link

Written 2026-12-23, at d6df9cc9 (ALBW-420), as a survey: nothing in this section is ported unless it says so. H1 to H10 and H12 have been since; how
our code makes him is in "How he is made in our code" below. It follows Link from the call that makes him to
the first moment he can be drawn, and to the end of the scene. docs/world-frame.md has the world around him.

"Ran" means seen in the original, in the test harness. "Read" means read in the code and never seen running. Sizes are bytes of the original's code.
A function is **open** when neither the main branch nor a branch already accepted for it has it. "Shared" means that other actors use it too.

### In short

- **Link is made once, with the scene, and then only moved.** The scene's prepare makes him (`0x005182D0`). Each stage puts him at a door (`0x001DB8D8`).
  He is taken out at the scene's end only (`0x00518488`), not when he leaves a stage or a dungeon.
- **He is an actor like the others**: made through the same queue, on the same base class. What is his own is eleven objects hung on him.
- **72,062 bytes in 287 functions are open under the three moments.** 56,396 of them, in 221 functions, are the twelve stories below. The rest has a name in another survey.
- **Six stories can start at once** (H1 to H6), and touch different files but for three small meeting points ("What can start at once").
- **Taking him out is nearly free**: his own part of it is 124 bytes. The rest lets go of links every actor has.

### The order he is made in

**1. The call** (`0x005182D0`, called once, from `0x004EE6C8` in the scene's prepare). It fills an empty placement record (`0x002DFF7C`), finds the profile of kind
0x20 (`0x0019B04C`; the kind is the word at `0x006930E0`), and hands both to the actors' queue (`0x004C4AF4`, ported). That gives him a number and a heap and calls his factory.
What comes back is asked for its class (`0x0052ED54`) and kept at +0x14 of the object at `0x00711010`, the one that also holds his models.

**2. The factory** (`0x0060456C`): 0x728 bytes, then the constructor. The only word that holds its address is his kind's entry at `0x005B8AC0`.

**3. The constructor** (`0x001DEA54`, 2,536 bytes, ran). In this order:

| at | what the code shows it to be | made by | size | table | its code | story |
|---|---|---|---|---|---|---|
| +0x000 | the actor all others are built on, with place, effects and sounds. The object at +0x408 is the one his effects' links are followed by (`0x002978FC`, `ActorSounds`) | `0x00150E40` | 0x40C | `0x006D1A88`; `0x006D1AE4` at +0x320 | ported (`Actor006F64F4`) | H1 |
| +0x40C | the player's data: a number for each item (2 for most until a save is read), 999, and two lists of 0x40 bytes | `0x00255D48` | 0x18C | none | ported (`PlayerItems`) | H1 |
| +0x5F4 | his body against the ground and walls: two lists of 0x30 contacts of 0x9C bytes. Shared: four other callers | `0x001FE6C8` | 0x3DC8 | none | ported (`PlayerContacts`) | H1 |
| +0x5F8 | the energy gauge | `0x002D40FC` | 0x3C | `0x006DD688` | ported (`PlayerPart5F8`) | |
| +0x5FC | the buttons and the stick | `0x0031E4DC` | 0x38 | `0x006E0744` | ported (`PlayerPart5FC`) | |
| +0x600 | **his drawn model**: Link_model, a second one (Link_model_sl), six animations that choose his version (Link_Change, SheathChange, BraceletChange, GloveChange, BootsChange, FaceChange), two that move him, the picture of him drawn beforehand (+0x30, `0x0030022C`), ten joints by name | `0x0028C954` | 0x144 | `0x006DA424` | ported (`LinkModel`; docs/link-models.md, "His body") | H2 |
| +0x604 | **how he stands and moves**: his last good place and four older ones, what he touches this step and the step before | `0x003441F0` | 0x53C | `0x006E2FFC`; `0x006E3018` at +0x10 | ported (`PlayerPart604`, "How he stands and moves") | H3 |
| +0x604's +0x28 | the flat Link: FrescoBase.bch with a normal map, FlatLightBow.bch and its arrow | `0x002D34B4` | 0x104 | none | ported (`FlatLink`; docs/link-models.md, "The painting") | H3 |
| +0x608 | **what can hit him**: six shapes, put into the collision (`0x004A9948`, ported) under his number | `0x003623F8` | 0x5D4 | `0x006E492C` | ported (`HitReceiver`, "What can hit Link") | |
| +0x610 | what he looks at | `0x0038F174` | 0x20 | `0x006E6DA8` | ported (`PlayerPart610`) | |
| +0x614 | **the state machine**, with seven events at +0x60 to +0x78 | `0x002933AC` | 0x17C | `0x006DA494` | ported (`StateMachine`), and its seven events are made (ALBW-431) | H5 (ported) |
| +0x618 | the wall merge | `0x002D1348` | 0x34 | `0x006DD678` | ported (`PlayerPart618`) | |
| +0x61C | the slit image | `0x002D4C30` | 0x3C | none | ported (`SlitImage`) | |
| +0x630 to +0x690 | the 25 things he can hold or wear, one of them made twice | see "The effect slots" | | | ported (`EffectSlots`) | |
| +0x694 | three button slots of 12 bytes: item 0, none, item 8 | `0x002D4404` | 0x24 | none | ported (`ButtonSlot`) | H1 |
| +0x6E4 | the path he follows when a talk moves him | `0x001E6898` | 0x28 | none | ported (`PlayerRail`) | H1 |
| +0x2E4 | he listens to the events (`0x004ECF6C`). Shared: 58 callers | | | | ported | H1 |
| `0x0070FB60` | the one object the rest of the game asks about Link (`0x003614CC`), told where his things are (`0x003613F0`) | | | `0x006EF7DC` | ported (`Object0070FB60`) | H1 |
| +0x60C | his shadow, one of eight kinds, by his profile. Shared: two other callers | `0x0054D8B0` | 0x20 | none | ported (`ActorShadow`) | H1 |

Last the sound object at `0x00711F50` is told of him (`0x0014A0E8`), which keeps him at its +0x58 and hands him on; what it does with him is not traced here.

**4. Set up** (`0x0014E5FC`, ported, calls his slot +0x3C, `0x001DBEE4`). His effects get two numbers, 352 and 178. He has 178 states; that this is why, and what 352 is, is not checked.
They are given his model's joints, and the name "PlayerObject" to look their links up by (`0x003525AC`). The first name called out, `onInitialize` (`0x003528F0`), starts its effects (docs/effects.md, "An effect by its name") and the sounds of that name (`0x0010F9AC`).

### How he is made in our code

`src/game/player/player.*`: one class, `Player`, on `Actor006F64F4`, its fields in the original's order with their offsets. Everything ported before it that reads him (his states,
slots, model and shapes, the camera, the title, the places' data) reads this class; until then there were two made-up views of him. `Object00711010::makeLink` and `leaveLink` are
`0x005182D0` and `0x00518488`, which the scene's prepare and end call.

**What is answered from outside.** `gPlayerParts` has a frame of his machine (`stepMachine`, as he is taken out and in his own frame) and what his own frame calls that isn't ported ("His frame, as ported"). In the game the machine's
are the real `StateMachine::update` and `updateCE`, and the others stop at their address; the tests answer them.

**His machine and his slots call through two hosts** (`player_host.*`). `gameSlotHost` is the ports themselves. `gameHost` answers what his state machine
and its actions ask with every function that is ported (148 questions); the 40 functions left stop at their address ("What still stops him"). What isn't there
(an actor, the sound system, a singleton) stops at the address it would be read at (`there`, FIX (A)), but where the original looks for null itself.

- **Three small functions are ported with it**: the count of steps without hearts (`0x00377308`; not counted while an event has him; from 150 on he is put back, "Back to safe ground"), and a
  motion's frame and its last one (`0x0053EE30`, `0x0053EDAC`). So are ten kinds' own ways of saying what the camera looks at (`StateMachine::lookedAt`): each gives his place and a
  number, 4, 5, 8 or 0, the sword's by its state and how long he is in it (`0x0054D130`), the shield's by the kind of room (`0x005538D4`). The five that read an action
  that isn't ported stop.
- **What an actor is** is asked of its class. Of the twelve classes he asks about none has a ported actor but Link's own and the clips; the made-up ones of the tests
  say yes and no where the original's do. What only such an actor answers (its slots +0x4C, +0x50, +0x60 and +0x6C) is called on it, and there is nothing to compare that with
  until the first is ported.

**Tests**: `link_asks_*` (`tests/differential/test_link_asks.py`, `tests/objects/link_asks_read.py`). Link stands in his own house, on its own floor and between its walls, and
his whole frame runs with everything the game gives him, on both sides: `link_asks_walks` (standing, walking, turning, stopping, along and against walls, a fall), `link_asks_states` (each state of the ported
kinds, asked for) and `link_asks_items` (each item and button), every byte of him and of his parts compared, and where he stops. Over half of the 148 questions are asked there. The others are asked by themselves, with what their callers give them:
in `link_asks_each`, and where another test has the scene for it, in that one through `gameHost` (the filters over the picture, `startup_area` and `link_shown`; the camera, `play_camera_look`; the room's music, `startup_room_music`;
the covers, `startup_h_slots`; his models' file, `link_models`; an actor by its number, `room_fill`; lines and what stands in the way, `collision_line_world` and `collision_lists`).

**His frame** (`0x001DE420`, slot +0x1C) is ported ("Link's own frame"). **His other calls stop**: being told to go (`0x001DB544`), the events he is told of (`0x001DD334`) and `0x001DC804`.

**With no room**, a part is null and he goes on without it, as in the original, until something reads it: `0x0070FB60` (`0x003613FC`), or the shadow (`0x0054D914`, `0x00151364`).
In the game his heap is 0x24000 bytes, made for him alone, and he fits.

**His shadow's size.** The four shadow rows of an actor's kind start with a size of 0, not 1: the kinds' table is filled before the vector it copies is. ActorProfile.szs then gives the real ones.

**Test**: `link_made` (`tests/differential/test_link_made.py`, `tests/objects/link_made_read.py`). He is made after main and the player's own model, effect and sound files, his effects
started, stood still and taken out, and every byte of him and of his parts compared, with the calls that were answered, in order. Not compared there: the instances and
animations of his model and of the slit image, of which `link_body` has the model's; the tables of his events' states, which `link_events_build` has; and the first of the two slots made for +0x680, which the original loses.

### How he stands and moves

`src/game/player/player_move.cpp`: `PlayerPart604`, 0x53C bytes at his +0x604, made by `0x003441F0`. It works nothing out by itself: what does, each step, is `0x00342C24` ("His step, as ported"). It keeps:

| at | what |
|---|---|
| +0x10 | what the shapes he walks among tell when they touch him: a listener with a delegate, answered by `0x003427F8` ("What each thing he meets is to him") |
| +0x28 | him as a painting (docs/link-models.md, "The painting") |
| +0x2C | the picture of him that his model has (its +0x30). It is given half a turn (`0x80000000`) as this is made |
| +0x34 to +0x60 | where things of his are: his buttons, model, place, last place, speed, way, wall and contacts |
| +0x68, +0x90, +0x130 | **six places he can be put back at**: the last good one, four older ones, and one for when none of those will do (`0x003425C4`). Each has the place twice (the newest has the one before it as the second), and its room |
| +0x184 to +0x1D3 | five questions put about each thing in his way: whether it counts. `0x003417D0` always says yes, `0x003418B8` to three kinds of thing (3 to 5), and `0x003427A0`, while +0x16D is set, only to one that faces the way at +0x1E8; the other two (`0x003417D8`, `0x00342764`) are under "What each thing he meets is to him" |
| +0x1F4 | the actors he touched, by number, 64 at most |
| +0x324, +0x300 | what he stands on, and what he stood on the step before: flags, the way up from it, the actor it is of, and its kind (9 with flag 2 is ice, 0xC with 0x80 deep water) |
| +0x348, +0x400 | what he touches, and touched the step before: ten ways at most, a byte for each, and the numbers of ten actors |
| +0x4B8 on | whether he falls, his speeds, turns and pushes, and what his states ask of him |

Three functions set it back:

- **`0x003402A8`, a new step**: what he stands on and touches becomes the step before's, and this step's is empty.
- **`0x00341328`, standing still**: the speeds, turns and pushes. What is at +0x4D8 goes to +0x4E4, which the camera reads, and is cleared.
- **`0x00340704`, in at a door**: where he is, with the world's room, becomes all six places, unless he is flat on a wall: then they stay as they were. Then both of the above, with nothing
  under him, and +0x504 half a unit above him.

The constructor leaves some of it as the heap had it: docs/fixes.md names each, and what reads it.

**Test**: `link_move` (`tests/differential/test_link_move.py`, `tests/objects/link_move_read.py`) makes it with the flat Link from the player's files and compares both by every byte; then the three on drawn numbers in every
field, flat and not; then other files, no room, and what is not there. `link_made` has it as part of him.

### What each thing he meets is to him

`src/game/player/link_touch.cpp`. A contact says what was met: a way out of it (+0x04), a place (+0x10), a number (+0x1C), a halfword (+0x20: the kind of thing in its low five bits, the kind of its surface
in the six above), flags (+0x24) and the number of its actor (+0x28). On the 3DS it is the answer of the collision's lines and balls itself, and in ours too (`LineAnswer`, `line.h`): what is asked holds his listener, a
delegate to one of his functions (`LineDelegate`). "The balls that hold him" has who asks.

**`0x003427F8`, told of each** (`0x003427F0` for the shapes' delegate). Its actor's number is noted once, 64 at most. Then the first that fits:

| the contact | what happens | counts |
|---|---|---|
| kind 10, or surface 0x10 | he falls (+0x4B8) | no |
| +0x164 set, and flags bit 1, surface 0x11 or the actor at +0x538 | nothing | no |
| kind 7 (water) of another surface than 6, 0xB or 0xC; kind 6 of another than 0x18 | nothing | no |
| kind 7, up less than 0.95 | with his wall part's +0x04 exactly 1.0, the surface noted at +0x534 | no |
| up more than 0.001, +0x164 clear, and not of kind 3 to 5 with up 0.95 or less | **he stands on it** (`0x0038ADC0`); his speed down is dropped unless +0x324 has bit 2 without bit 4 | yes, but water of surface 6 |
| surface 0x13, kind not 2 | the way kept at +0x4C0, the one most against his speed, and +0x4CC 1.0. Not while he is in the state Jump or HookShotHooked, nor with the Sand Rod's sand near (`0x0052EA80`), nor in DamageBoyoyon while an actor of the kind 0x11 is there | yes |
| anything else | a wall (`0x00340470`) | yes |

"Up" is the way's y. The compares against 0.95, 0.001 and -0.95 are of the float's bits, so no number counts as above all of them (the 3DS's has no sign).

A floor whose way's x and z are within 0.001 of 0 sets +0x324's bits 4 and 8 and keeps no way; any other sets bit 1 and bit 2 (kinds 3 to 6) or 4, and keeps the way. Of two floors in a step the one
with the greater +0x1C stays. Of kind 4, surface 0xB sets +0x16B and keeps the way at +0x170; one facing down more than 0.95 sets +0x165, and while +0x164 is set and nothing is under him it is
noted as above him (bits 1 and 8 of +0x324 clear and +0x168 zero).

**`0x00340470`, a wall.** A way whose dot with one already kept is above 0.95 (by its bits), or is no number, adds nothing, its actor neither. Else the way is kept (ten at most) with a byte that is 1 for
the kinds 3 to 5 unless the flags have 0x02000000, then the actor's number once (ten at most). +0xB4 is set by the flags' 0x4000 or the kind 5.

**The floor's height ahead** (`0x003417D8`): every floor counts but water (only surface 0xC, and only with the flippers), kind 1 of surface 0x16, kinds 3, 4 and 6, and an actor of the kind 0x19; the
highest place is kept at +0x1D4. `0x00342764` takes the place of water of surface 0xC and nothing else.

**The Sand Rod's sand** (`0x0052EA80`): the points a step before him and behind him, 1.5 down, each asked of the sand whose number is at the Player's +0x624 (`0x00145B68`): a patch (an actor of the type at
`0x00725B28`: a count at +0x49C, up to 16 numbers at +0x4AC) of pieces (of the type at `0x00726388`), each with a box (`0x005373A0`: +0x48E set, the box at +0x460, or +0x464 with +0x492 set). Neither
actor is ported: our code stops at the type's address if there ever is one to ask.

**Tests**: `link_touch`, `link_touch_kept` and `link_touch_sand` (`tests/differential/test_link_touch.py`, `tests/objects/link_touch_read.py`), on a Link made whole.

### Put at his door

Ported by hand (`src/game/player/player_door.cpp`): `Object00711010::putLink`, which runs on into `Player::putAtDoor`.

`0x001DB8D8` runs on into `0x001DB8E0`. It has one caller, a stage made ready (`0x004EE8DC`, W4), which gives it the place and the way of the entrance. In order:

1. When his items' models were read again (+0x6BE), all 25 things are made again in their heap (`0x001E1ECC`, W16).
2. His hearts, at +0x598 in quarters. In two kinds of place (7 and 0x25) they are filled. Elsewhere, when he has none left and +0x6C8 is set, he gets half of what he can
   have in whole hearts, three at least. `0x0036164C` sets that byte, called by the machine's event for going down (`0x00502B40`), which then asks for the next place.
3. Each of the three button slots is checked (`0x002D4434`).
4. The place and the way are taken. Only in state 0x28, DamageSceneChange, does he keep the last good place his movement noted.
5. Everything is set back: his body, the gauge, the stick, his movement (`0x00340704`), the shapes (`0x00361C34`), the state machine and the wall merge.
6. **The state he arrives in** (`0x0028F370`): StageIn, unless what he was doing asks for another (the table below). In stage 0x2A of Hyrule's field he is healed whole.
7. Model, painting and things are hidden, and **`0x001DC9C8` makes him ready to draw**: the version of each part, his pose (`0x0028C068`), each thing's own step, what is shown (`0x001DD530`), the shadow ("What is shown of him").
8. In the game itself he is shown. Behind the file select and in the demos' kinds (8 and 0x26) he goes to state 0x90, DemoNoMainGame, and the machine is run once. That hides him again.

It ran at calc 183 of every run, for the first room, and again at each change of place, a room or a dungeon: the same functions each time. Only step 8's second half ran, since no run reached the game itself.

**The state he arrives in**, by the one he was in. The last row that fits counts:

| he was in, or is in | he arrives in |
|---|---|
| anything else | 0x58, StageIn |
| 0x5E StageOutTornade, 0x63 StairUpOut, 0x64 StairDownOut | 0x5B StageInTornadeJump, 0x65 StairUpIn, 0x66 StairDownIn |
| 0x83 WarpHoleOut, 0x85 WarpFloorOut, 0x87 WarpSagesOut | 0x84, 0x86, 0x88: the same warp's way in |
| the machine's +0x164 is 5 and its +0x168 is 9 | 0x84 WarpHoleIn |
| 0x5D StageOutFalling, 0x62 UraOmoteOut, 0x8B BroomTransferOut or 0x89 BroomRide | 0x59 StageInFalling, 0x61 UraOmoteIn, 0x8C BroomTransferIn, whatever +0x164 says |
| 0x5C StageOut, its action's +0x89 set: he swam out | 0x5A |
| 0x22 DamageGrab, with nothing within one unit under him (`0x0052E454`) | 0x59 StageInFalling |
| in place 0x11 of kind 4, its +0x08 being 7 | 0x66 StairDownIn |
| in place 0xA of kind 2, its +0x08 being 0 | 0x58 StageIn |
| in place 3 of kind 0x2F or 0x25 of kind 1 (`0x0052EE58`) | 0xAD RSStart; +0x160 is the third button's item when that is 7 to 10, else 0x17 |

One who was still in StageIn asks for nothing and stays in it. Before he asks, +0xD4 and the marks from +0xBC to +0xD0 are set back, but not +0xBD, +0xBF, +0xC0, +0xC3, +0xC5, +0xC6, +0xC8, +0xCA and +0xCB; after it his two motions' fades end and the light of
being invincible is put out. Coming out of a wall by a fissure (states 0x61 and 0x62) leaves the wall as it was: his way on it, his body's contacts and +0x5A8.

**His hearts** (`Player::giveHearts`, `0x001DD48C`) change only when he has some and his +0x6C1 is clear. They stay between none and what he can have. Nothing tells the hearts' display: it reads them. In the two kinds of place 7 and 0x25 what he
loses is added up for StreetPass (`0x004C69DC`), and mark 0x2D is set there.

**The light of being invincible** (`StateMachine::stepShine`, `0x0028FE68`) is a step of the machine's own frame. While +0xB0 is set he glows and `SE_PL_INVINCIBILITY` sounds. The gauge at 0 ends it, and so does +0x6C1. The same step brings a spring at
+0x9C to 1, counts +0xA4 and +0xA8, lowers him a quarter unit in water of kind 0xC (+0xAC), and lets his shadow's share (+0xB4) near 0.5, or 0 for seven motions and in place 0 of kind 2 until the save's flag 9 is set.

**How it was compared**: `tests/differential/test_link_door.py`, with `tests/objects/link_door_read.py` for the original's side, on a Link made whole from the player's files. Every number of his that is only kept is given a drawn one first; then all there is of him
is compared, byte by byte, and what was asked in order. `link_door` puts him at the door from each of the 178 states and from none; `link_door_places` in each place that asks for something, behind the file select and in the demos, and with his hearts, his things and his
buttons in every way they can stand; `link_door_parts` compares his hearts, his light and the small ones alone; `link_door_missing` what is not there. Answered, not run: the states' own beginnings and ends of the kinds with no port, a line through the
collision (`0x004A8030`), his place given anew by a state (`0x001DE378`), and the one frame of the machine.

**A shared piece.** `0x001DC9C8` is also the end of his own frame (`0x001DE420`). So H7 and H8 are not only for the door: they are how he is drawn at every step.

### Taken out

`0x00518488` jumps to `0x00292770`: he is asked for state 0 and the machine is run once, so whatever state he was in is left by its own end. Its one caller
is the world's end (`0x004EFCA0`). Then everything alive goes, him with it (`0x001DF43C`): the sound object forgets him, and the base class (`0x001510A4`, ported) lets go of his
effects. His parts have no end of their own here: they go with the heap. The untouched title ran it, at calc 3726.

### What really runs

| moment | open | functions | ran | what did not run |
|---|---|---|---|---|
| made | 38,130 | 136 | 26,814 | an effect's emitters and the starting of sounds (K8, K15), and small halves of H2 and H6 |
| put at his door | 50,168 | 201 | 25,220 | the same, back to safe ground (H11), the rooms' change (most of H12), and hearts taken |
| taken out | 29,612 | 135 | 5,016 | the same: no effect or sound was going |
| **all three** | **72,062** | **287** | **46,322** | a function two of them need is counted once |

By part of him, what ran is in the stories' table: all of H3 and H4, and nearly all of H1, H2, H5 and H8.

### The stories proposed

In the order the game reaches them. Where "ran" is less than "bytes", the rest is reached only by code that was read.

| story | what it is | bytes | fns | ran | for players | the test that reaches it | needs |
|---|---|---|---|---|---|---|---|
| H1 (ported, ALBW-423) | Link himself: the actor, his smaller parts and his shadow; and taken out | 5,216 | 28 | 5,056 | there is a Link in the game | `0x005182D0` with the big parts answered: the object, its lists and its calls in order compared; then `0x00518488` and `0x001DF43C` | nothing |
| H2 (ported) | His drawn model and its two motions | 5,728 | 14 | 5,648 | his body, with sheath, bracelet, glove, boots and face in the right version | `0x0028C954` alone, on the player's files (as `link_models` reads them): the instances, animations and joint numbers compared | W16's two helpers (280 bytes), or takes them |
| H3 (ported) | How he stands and moves, and the flat Link | 3,984 | 7 | 3,984 | the state his walking and falling is worked out in, and his painting | `0x003441F0` on the player's files, then `0x00340704` on a drawn state | the same two helpers |
| H4 | **Ported** ("What can hit Link"). What can hit him: six shapes in the collision | 2,456 | 10 | 2,456 | enemies and hazards can touch him | `0x003623F8`, then `0x00361C34` for the states and joints it tells apart; the shapes compared | nothing |
| H5 | The seven events his state machine holds (ported, ALBW-431) | 4,892 | 17 | 4,876 | going down, warps, the bell and camera moves can take over | `link_machine_build` with the seven made for real, every byte compared | W7's event class (at work) |
| H6 (ported, ALBW-425) | An actor's links to sounds and effects, made and let go; every actor's | 3,448 | 25 | 3,148 | his steps, sword and voice find their sounds; so do everyone's | `effect_links`, and an actor's end; `0x003525AC`'s third argument is the object its sounds are made for. `0x002978FC` came with H1. Left: an effect's emitters (K8) and the sounds (K15) | nothing |
| H7 (ported, ALBW-441; "How Link moves") | His pose: which motion plays, his joints, his flashing | 7,336 | 24 | 6,532 | he moves instead of standing stiff | `0x0028D580` for every number, `0x0028D820` through a motion, `0x003790A0` on drawn joints; then `0x0028C068` whole | H2 |
| H8 (ported) | What of him is shown this step: model, painting, things in his hands, shadow | 4,648 | 37 | 4,376 | you see him, with the right things in his hands | `0x001DC9C8` for each value of the machine's +0x84 and each flag, his calls compared | H2; H7 for the whole |
| H9 (ported, "Put at his door") | Put at his door | 3,796 | 18 | 3,212 | he stands where he came in, reset, in the state his way in asks for | `0x001DB8D8` for each old state `0x0028F370` tells apart; then behind the file select | H1, H3, H4, H8; W16's `0x001E1ECC`; W13's ray for one case |
| H10 (ported, "What a scene does with him") | The states a scene puts him in (kind 20): built, entered, left | 6,884 | 19 | 4,708 | he waits hidden behind the file select; warps, whirlwinds and scenes can start | `link_machine_change` with kind 20 real, one case for each of its states | H7, H8; its sounds need K15 |
| H11 (ported) | Back to safe ground | 5,456 | 13 | 76 | after a hit or a fall that left him nowhere, he comes back where he last stood well | `0x001DC4C8` with made-up ground in the collision | H3, W13's ray (`0x004A8030`) |
| H12 (ported, ALBW-432) | The way in is over: the other rooms change with him | 2,552 | 9 | 432 | the walk in ends, and the rooms around him change over | `0x002FD11C` for each of the event's five kinds, on a stage with rooms | W7 |
| **all** | | **56,396** | **221** | **44,504** | | | |

**What each is made of:**

- **H1** (ported): the steps 1 to 4 above but for the parts that have their own story. Its shadow part, his body's contacts (`0x001FE6C8`), `0x004ECF6C` and `0x002978FC` are shared.
- **H2**: `0x0028C954` and `0x0028DD64`, one motion's set-up for 0xB0 motions, used twice. Shared: `0x0016898C`, `0x00564A78`, `0x00169608`, `0x00522E7C`, `0x001692F8` and `0x002C2C9C`,
  which serve every animated model. Ported, with `0x002C11E8` and `0x00584C14`. Making it places the joints, so `0x003790A0` (H7) is reached here for the head, the left hand and the left shoulder: its
  plain ways were ported with it, and the turning by hand with H7.
- **H3** (ported): "How he stands and moves", and docs/link-models.md, "The painting".
- **H4** (ported): at every step `0x00361C34` puts the shapes round him, by joint and by state. `0x00432F48` and `0x00433694` are two slots of the shapes' classes. `0x004EDEA0` and `0x004D8054` are shared.
- **H5**: a plain camera event; a wait of some frames (`0x002FCDA0`); going down (`0x00502E5C`); one that owns a heap,
  GetMdlHeap, for the model of a thing he got (`0x001B687C`); the way in (`0x002FDFE8`); the bell and its warp (`0x00230174`: Wait, UI, SwingBell, Warp, TakeOff and two more); and talks of his own by a number (`0x002FCFC8`).
  Going down and `0x002FCFC8` are built on `0x00230DD0`, with the states Normal, CameraMove, Wait and Pop.
  The event bases under them (`0x00502768`, `0x00230740`, `0x001663BC`, `0x00230DD0`) are shared: other actors' events are built on them.
- **H6**: nothing of it is Link's alone. It is here because he is the first actor that links sounds.
- **H7**: `0x003790A0` is called for each joint as the model is posed, and turns four of the ten by hand, by the motion that plays and by his way: the head, the chest, the left hand and the left shoulder. Its two
  helpers, `0x0014D7F4` and `0x0014D8A4`, never ran. `0x0053F7CC` and `0x0028D580` choose a motion. Ported, on his model (`link_motion.cpp`); the state machine still asks its host for both.
- **H8** (ported): "What is shown of him". What is shown goes by the machine's +0x84, the item in use, and by flags. `0x002C34A4` and `0x00151148` to `0x001512B4` are the shadow's, shared by nearly every actor (189 callers).
- **H9** (ported): the resets, the arrival's state, `0x001DD48C` (hearts given and taken), and the invincible Link's light and sound (`0x0028FE68`), which the machine runs at every step.
- **H10** (ported): `0x002D7168` alone is 4,084 bytes. Only what state 0x90, DemoNoMainGame, takes of it ran: it hides him. Its frame (`0x002D8484`, 7,968) is not in here, and is a stop. `0x004EA104` and
  `0x00150A84`, a sound started at an actor, are shared by hundreds of callers.
- **H11**: `0x00377308` counts to 150 while he has no hearts, then calls `0x001DC4C8`. So does kind 1, the states of taking a hit. It puts him
  on the newest of five noted places where he fits, or on the ground under the newest, and has him swim when it was water. None of it ran but the counter being cleared. `0x004A7620` and
  `0x004A8930`, a body pushed through the collision, are shared.
- **H12**: `0x002FD11C` lets the event of the way in end (its +0x7D) and the camera start back (+0x7E); `0x00276ED4` puts each of the stage's other rooms in one of two states (3, fading out, or 4, gone at once). `0x00468030`
  covers on the dungeon's map the rooms he has not been in (docs/world-frame.md, "The map of a dungeon").

**20 of these functions, 6,308 bytes, also stand in docs/file-select.md's tables**, under M1, M2, M3 and T3: the title's 3D logo and Link meet the same model and link code. None of those stories
was filed when this was written. Whoever comes first ports them. `0x003790A0` stands there as a curve; it is Link's own.

### What can start at once

| | files it writes | meets |
|---|---|---|
| H1 (ported) | `player/player.*`, `player/player_host.*`, `actor/actor_shadow.*`; `common/world_objects.*`, `common/world_start.cpp` | H6 |
| H2 | a new `player/player_model.*`; `graphics/model_animator.*` | H3 in W16's two helpers |
| H3 | new `player/player_move.*` and `player/flat_link.*` | H2, as said |
| H4 (ported) | `player/hit_receiver.*`; `collision/shape.*`, `collision/collision_mgr.*` | |
| H5 | a new `player/player_events.*`, and the event bases | W7 in the event bases |
| H6 | `effect/effect_links.*`, a new file for the sounds' links; `actor/actor.cpp` | H1 |

**First H1, H2 and H6, or H1, H2 and H4**: those touch nothing in common but one function of `actor.cpp` in the first set, and nothing in the second. Then H7 before H8, as both write `player_model.*`; H9 when H1, H3, H4
and H8 are in; H10 after it. All of these, H11 and H12 are in.

**Where they meet the stories already planned.** W4 calls H9, and can be tested with it answered. W7's event is one of H5's seven, and in (ALBW-419): `0x002FDFE8` and `0x00502768` were ported there.
W16 reads the files H3's flat Link is made of, and has the two helpers `0x002C11E8` and `0x00584C14` (ported with H2). W17 and W19 only move him. The camera that follows Link (ALBW-330, W10 to W13)
needs his place, way and speed, so H1 and H3; W13's line `0x004A8030` is needed by H9 and H11 (docs/collision.md, C2 to C6).

### Left out, with why

15,666 bytes in 66 functions, reached under the three moments and named elsewhere:

| name | bytes | fns | ran | why it stays there | functions |
|---|---|---|---|---|---|
| K7 (ported) | 3,260 | 16 | 932 | an effect starts and stops by its link; reached here only in its first look for one: docs/effects.md, "An effect by its name" | 0010DBB4, 0010F958, 0010F970, 0010FD9C, 001102AC, 001107D8, 00110848, 00110DF0, 00111008, 00111188, 001112A8, 0011130C, 001113A0, 00111C58, 003F7FA0, 003F7FB0 |
| K8 (ported) | 6,624 | 17 | 0 | an effect's emitters; reached once an effect starts, which none did: docs/effects.md, "An effect started" | 00111AA0, 00111F1C, 00112394, 00112448, 001124C8, 00112D2C, 00112EA0, 00112F38, 00112F68, 00112F74, 0011300C, 0011307C, 001130F4, 001132C0, 001132CC, 00113A34, 00113F2C |
| K15 | 4,356 | 23 | 520 | a sound starts and stops by its link; the same | 0010F9AC, 00110080, 001100CC, 00110118, 001101DC, 00110244, 00110318, 001108B0, 00110988, 00110AC0, 00110AEC, 00110EE8, 00110FA0, 001118B8, 0014F0F8, 0019A020, 0019A6DC, 001DF624, 001E02B4, 004A6DE0, 00527794, 00569834, 005881C8 |
| W13 | 1,060 | 2 | 0 | the ray through the collision; for H9 and H11 | 004A8030, 004A97F8 |
| W16 | 296 | 3 | 296 | the flat Link's files; the two helpers H2 and H3 need, and the heap H9 asks for (all three ported) | 001E1ECC, 002C11E8, 00584C14 |
| the harness's side | 70 | 5 | 70 | the C++ runtime, taken as it is met | 001002F4, 0010032E, 0010051C, 00100542, 00300E40 |

Not counted, as nothing under the three moments calls them, in a run or in the code:

- **His frame** (`0x001DE420`) and what only it calls: how he walks (`0x00342C24`), his items, his death. See "Link's own frame".
- **The states with no port** (kinds 1, 2, 6 to 9, 11, 15 to 17, 19, 22 to 24): a door could only reach them through the machine's tables, and none was.
- **The parts' own ends**, which a scene's heap makes needless.

### How it was measured

The kept recordings of docs/world-frame.md: five of its runs of the original from the start of the program, every call with its caller (the title left alone; the file select with two changes of
room; one into a dungeon; one over a field's edge; and a short one with every step kept apart). A function is counted when it is open and is called from one of the three moments' functions, in a run or by a direct branch
in the code, or when it is the one a counted function runs on into (`shared/falls_into.tsv`). A script counts these and the tables' rows apart and compares: 287 functions and 72,062 bytes both ways, none
without a name and none in two. What a recorded function runs on into counts as ran, though the recording has no call of it. "Nothing calls it" rests on a search of all branches and words of the binary.

### Not checked

- The game itself: in every run he was behind the title or the file select. That he is shown there, step 8's first half, was read only.
- What each number of the player's data at +0x40C stands for, and which save field fills it.
- What the seven events do beyond their names. Which place stage 0x2A of Hyrule's field is.
- A door that asks for anything but StageIn or DemoNoMainGame, in play: every one is compared with the original in the tests, none was seen in a run. Which places kind 4's 0x11, kind 2's 0xA and the two of `0x0052EE58` are.
- What sets the machine's +0xB0, +0x164 and +0x168. In our own program he is put at the door and StageIn runs; what stops him from there on is in "What still stops him".
- Whether a real console ever fails one of the allocations the constructor is careful about.

### The functions

"Ran" says in which moment it was seen: `made`, `door`, `out`; `other` when only elsewhere in the runs, `-` never. "From" is one function that calls it.

| story | address | bytes | ran | from |
|---|---|---|---|---|
| H1 | 0014A0E8 | 12 | made+out | `0x001DEA54` |
| H1 | 0014A0F4 | 8 | made+out | `0x0014A0E8` |
| H1 | 00151358 | 36 | made | `0x0054D8B0` |
| H1 | 0015137C | 328 | made | `0x0054D8B0` |
| H1 | 001DBEE4 | 112 | made | `0x0014E5FC` |
| H1 | 001DEA54 | 2536 | made | `0x0060456C` |
| H1 | 001DF43C | 60 | out | `0x004C4674` |
| H1 | 001E6898 | 84 | made | `0x001DEA54` |
| H1 | 001FE4E0 | 52 | made | `0x00100118` |
| H1 | 001FE6C8 | 340 | made | `0x001DEA54` |
| H1 | 00255D48 | 292 | made | `0x001DEA54` |
| H1 | 0028BF6C | 84 | made | `0x001DBEE4` |
| H1 | 0028F7B0 | 8 | door+out | `0x001DB8D8` |
| H1 | 00292770 | 48 | out | `0x00518488` |
| H1 | 002978FC | 56 | made | `0x00150E40` |
| H1 | 002C3524 | 8 | - | `0x0054D8B0` |
| H1 | 002C352C | 120 | - | `0x002C3524` |
| H1 | 002D4404 | 48 | made | `0x001DEA54` |
| H1 | 003613F0 | 68 | made | `0x001DEA54` |
| H1 | 003614CC | 136 | made | `0x001DEA54` |
| H1 | 00388008 | 32 | - | `0x0015137C` |
| H1 | 004ECF6C | 20 | made | `0x001DEA54` |
| H1 | 005182D0 | 212 | made | `0x004EE6C8` |
| H1 | 00518488 | 8 | out | `0x004EFCA0` |
| H1 | 0052ED54 | 260 | made | `0x005182D0` |
| H1 | 0054D8B0 | 180 | made | `0x001DEA54` |
| H1 | 0060456C | 44 | made | `0x004C4884` |
| H1 | 006874EC | 24 | made | `0x00100118` |
| H2 | 0011F6B4 | 48 | made | `0x00584D1C` |
| H2 | 00133870 | 28 | made | `0x0028C954` |
| H2 | 0016898C | 980 | made+door | `0x0028C954` |
| H2 | 001692F8 | 76 | door | `0x0028D820` |
| H2 | 00169608 | 112 | made+door | `0x0028C954` |
| H2 | 00169688 | 112 | door | `0x003A5B4C` |
| H2 | 0028C954 | 3100 | made | `0x001DEA54` |
| H2 | 0028DD64 | 576 | made | `0x0028C954` |
| H2 | 002C2C9C | 100 | door | `0x00363978` |
| H2 | 003B59C8 | 80 | - | `0x001DD530` |
| H2 | 00522E7C | 200 | made+door | `0x002C2D00` |
| H2 | 0055326C | 28 | made | `0x0028C954` |
| H2 | 00564A78 | 68 | made+door | `0x0028C954` |
| H2 | 00584D1C | 220 | made | `0x0028DD64` |
| H3 | 002D34B4 | 1620 | made | `0x003441F0` |
| H3 | 003402A8 | 456 | made+door | `0x003441F0` |
| H3 | 00340704 | 416 | door | `0x001DB8D8` |
| H3 | 00341328 | 180 | made+door | `0x003441F0` |
| H3 | 003441D8 | 24 | made | `0x00100118` |
| H3 | 003441F0 | 1216 | made | `0x001DEA54` |
| H3 | 0038AF14 | 72 | made+door | `0x003402A8` |
| H4 | 00361C34 | 880 | door | `0x001DB8D8` |
| H4 | 003623F8 | 1040 | made | `0x001DEA54` |
| H4 | 00432F48 | 44 | made+door | `0x004356B4` |
| H4 | 00433694 | 56 | made+door | `0x004356B4` |
| H4 | 004D8054 | 80 | door | `0x00361C34` |
| H4 | 004EDEA0 | 60 | made | `0x003623F8` |
| H4 | 0052E860 | 64 | door | `0x00361C34` |
| H4 | 0052EEA4 | 96 | door+out | `0x00361C34` |
| H4 | 0053ECB4 | 28 | door | `0x00361C34` |
| H4 | 0054012C | 108 | door | `0x00361C34` |
| H5 | 0010BEB4 | 16 | other | `0x0065EB40` |
| H5 | 001663BC | 164 | made | `0x001B687C` |
| H5 | 001B687C | 136 | made | `0x002933AC` |
| H5 | 00230174 | 1124 | made | `0x002933AC` |
| H5 | 00230740 | 152 | made | `0x001663BC` |
| H5 | 00230DD0 | 1316 | made | `0x002BE9D4` |
| H5 | 002BE9D4 | 40 | made | `0x002FCFC8` |
| H5 | 002FCDA0 | 60 | made | `0x002933AC` |
| H5 | 002FCFC8 | 172 | made | `0x002933AC` |
| H5 | 002FDFE8 | 148 | made | `0x002933AC` |
| H5 | 0030CE3C | 460 | made | `0x003A55A0` |
| H5 | 00377354 | 16 | made | `0x002933AC` |
| H5 | 003A55A0 | 48 | made | `0x00230174` |
| H5 | 00502768 | 88 | made | `0x00230740` |
| H5 | 00502E5C | 304 | made | `0x002933AC` |
| H5 | 0065EB40 | 324 | made | `0x00230174` |
| H5 | 0065EC84 | 324 | made | `0x00230DD0` |
| H6 | 004A19EC | 232 | made | `0x004A1BFC` |
| H6 | 004A1AD4 | 12 | out | `0x004A1B00` |
| H6 | 004A1B00 | 156 | out | `0x00352A28` |
| H6 | 004A1B9C | 96 | other | `0x002D7168` |
| H6 | 004A1FCC | 232 | out | `0x00352A28` |
| H6 | 004A3700 | 52 | - | `0x004A19EC` |
| H6 | 004A3954 | 20 | made | `0x004A21F8` |
| H6 | 004A3AC4 | 80 | out | `0x004A1FCC` |
| H6 | 004A3C5C | 108 | - | `0x004A3954` |
| H6 | 004A6528 | 64 | made | `0x003525AC` |
| H6 | 004A6568 | 300 | made | `0x004A6528` |
| H6 | 004A6848 | 32 | made | `0x003525AC` |
| H6 | 004A6868 | 212 | made | `0x004A72F4` |
| H6 | 004A693C | 548 | made | `0x004A6C10` |
| H6 | 004A6B60 | 44 | - | `0x004A6568` |
| H6 | 004A6B8C | 132 | made | `0x004A6528` |
| H6 | 004A6C10 | 40 | made | `0x004A6528` |
| H6 | 004A6C38 | 24 | made | `0x004A6D68` |
| H6 | 004A6D68 | 120 | made | `0x004A72F4` |
| H6 | 004A72F4 | 396 | made | `0x003525AC` |
| H6 | 004A7480 | 88 | out | `0x00352A28` |
| H6 | 004A74D8 | 80 | out | `0x004A7480` |
| H6 | 00544010 | 120 | made | `0x004A1D58` |
| H6 | 005817F0 | 96 | made | `0x004A693C` |
| H6 | 00581924 | 164 | made | `0x004A693C` |
| H7 | 0014D7F4 | 176 | - | `0x003790A0` |
| H7 | 0014D8A4 | 240 | - | `0x003790A0` |
| H7 | 0028C068 | 328 | door | `0x001DC9C8` |
| H7 | 0028C1B0 | 360 | door | `0x0028C068` |
| H7 | 0028C4F8 | 216 | door+out | `0x0028FE68` |
| H7 | 0028C5D0 | 368 | door | `0x0028C068` |
| H7 | 0028C76C | 28 | door | `0x003A5EA4` |
| H7 | 0028C788 | 140 | - | `0x0028C1B0` |
| H7 | 0028C8A0 | 76 | - | `0x001DE330` |
| H7 | 0028C8EC | 52 | door+out | `0x002908B8` |
| H7 | 0028D580 | 384 | door+out | `0x002908B8` |
| H7 | 0028D7B4 | 40 | door | `0x0028F370` |
| H7 | 0028D820 | 1348 | door | `0x0028C068` |
| H7 | 003790A0 | 2576 | made+door | `0x006776F8` |
| H7 | 004CF5DC | 36 | other | `0x0028C1B0` |
| H7 | 004D7EB0 | 192 | door | `0x0028C068` |
| H7 | 0052E8B4 | 8 | door | `0x0028D580` |
| H7 | 0052E8BC | 100 | door | `0x0052E8B4` |
| H7 | 0052E920 | 44 | door+out | `0x002908B8` |
| H7 | 0053EDBC | 100 | - | `0x0053F7CC` |
| H7 | 0053F164 | 104 | door | `0x001DD530` |
| H7 | 0053F7CC | 324 | door+out | `0x002908B8` |
| H7 | 0053FF0C | 36 | - | `0x0052E920` |
| H7 | 0054000C | 60 | door+out | `0x001DD530` |
| H8 | 00151148 | 8 | door+out | `0x001DC844` |
| H8 | 00151150 | 28 | door | `0x001DC9C8` |
| H8 | 001512B4 | 52 | door | `0x001DC9C8` |
| H8 | 00169A40 | 64 | door | `0x001DC9C8` |
| H8 | 001DC928 | 160 | door+out | `0x001DC844` |
| H8 | 001DC9C8 | 920 | door | `0x001DB8D8` |
| H8 | 001DD530 | 1304 | door | `0x001DC9C8` |
| H8 | 00270878 | 168 | - | `0x001DD530` |
| H8 | 0028C010 | 28 | door | `0x001DC9C8` |
| H8 | 0028C02C | 60 | door+out | `0x001DB8D8` |
| H8 | 0028C318 | 16 | door+out | `0x001DC844` |
| H8 | 0028C40C | 80 | door | `0x001DC9C8` |
| H8 | 0028C45C | 112 | door | `0x001DC9C8` |
| H8 | 0028C4CC | 44 | door | `0x001DC9C8` |
| H8 | 0028F968 | 220 | door | `0x001DC9C8` |
| H8 | 0028FE4C | 28 | door | `0x001DC9C8` |
| H8 | 002C34A4 | 128 | door+out | `0x00151148` |
| H8 | 002D16D0 | 8 | door+out | `0x001DB8D8` |
| H8 | 002D16D8 | 76 | door+out | `0x002D16D0` |
| H8 | 002D4188 | 12 | door+out | `0x001DB8D8` |
| H8 | 00300218 | 20 | door | `0x001DD530` |
| H8 | 004CE9C4 | 84 | door | `0x001DC9C8` |
| H8 | 004CEA18 | 168 | door | `0x0028C45C` |
| H8 | 00521380 | 12 | door | `0x001DC9C8` |
| H8 | 0052EE94 | 16 | door | `0x0053F9C8` |
| H8 | 00537C3C | 20 | door | `0x001DC9C8` |
| H8 | 0053ED14 | 28 | door | `0x003C0228` |
| H8 | 0053ED3C | 28 | door | `0x003773BC` |
| H8 | 0053ED58 | 28 | door | `0x003C0228` |
| H8 | 0053ED74 | 28 | door | `0x003639D0` |
| H8 | 0053F418 | 104 | door | `0x001DD530` |
| H8 | 0053F5E0 | 20 | door | `0x001DD530` |
| H8 | 0053F768 | 64 | - | `0x001DD530` |
| H8 | 0053F9C8 | 80 | door | `0x001DD530` |
| H8 | 00540230 | 64 | door | `0x001DD530` |
| H8 | 0055B350 | 328 | door | `0x001DC9C8` |
| H8 | 0055B76C | 40 | - | `0x0053F768` |
| H9 | 001DB8D8 | 8 | door | `0x004EE8DC` |
| H9 | 001DB8E0 | 948 | door | `0x001DB8D8` |
| H9 | 001DD48C | 164 | - | `0x0028F370` |
| H9 | 0028F370 | 1088 | door | `0x001DB8D8` |
| H9 | 0028FE68 | 644 | door+out | `0x002927A0` |
| H9 | 002D12B4 | 68 | door | `0x001DB8D8` |
| H9 | 002D3C74 | 96 | door | `0x001DB8D8` |
| H9 | 002D4434 | 44 | door | `0x001DB8D8` |
| H9 | 002E2074 | 44 | - | `0x004C69DC` |
| H9 | 0031E2D0 | 48 | door | `0x001DB8D8` |
| H9 | 004C69DC | 44 | - | `0x001DD48C` |
| H9 | 004E9BEC | 20 | - | `0x0028FE68` |
| H9 | 0052E454 | 312 | - | `0x0028F370` |
| H9 | 0052EE58 | 60 | door+out | `0x0028F370` |
| H9 | 00537B18 | 32 | door | `0x002D4434` |
| H9 | 0053F758 | 16 | door | `0x002D12B4` |
| H9 | 005467C0 | 36 | door | `0x0055E648` |
| H9 | 0055E648 | 124 | door | `0x0053F758` |
| H10 | 0014E670 | 252 | - | `0x00150A84` |
| H10 | 00150A84 | 508 | - | `0x004EA104` |
| H10 | 0019A014 | 12 | - | `0x00150A84` |
| H10 | 0019C330 | 44 | - | `0x002D7168` |
| H10 | 001DC3C4 | 260 | - | `0x002D7168` |
| H10 | 001DC844 | 228 | door+out | `0x002D7168` |
| H10 | 001DE2B0 | 56 | - | `0x002D7168` |
| H10 | 001DE330 | 64 | - | `0x002D7168` |
| H10 | 001E48E4 | 16 | - | `0x001DC3C4` |
| H10 | 002D4210 | 140 | - | `0x001DE2B0` |
| H10 | 002D7168 | 4084 | door | `0x002908B8` |
| H10 | 002DA3A4 | 276 | door | `0x00654214` |
| H10 | 002DA4B8 | 120 | door+out | `0x002908B8` |
| H10 | 004EA104 | 20 | - | `0x002D7168` |
| H10 | 004EB178 | 28 | - | `0x002D7168` |
| H10 | 0053EE20 | 16 | - | `0x002D7168` |
| H10 | 005469FC | 708 | - | `0x002D7168` |
| H10 | 00581B9C | 36 | - | `0x002D7168` |
| H10 | 00582250 | 16 | - | `0x002D7168` |
| H11 | 001DC4C8 | 828 | - | `0x00377308` |
| H11 | 001DE378 | 168 | - | `0x001DC4C8` |
| H11 | 002760A4 | 8 | - | `0x003425C4` |
| H11 | 002760AC | 244 | - | `0x002760A4` |
| H11 | 00341240 | 80 | - | `0x001DE378` |
| H11, ported with L4 | 003418E0 | 340 | - | `0x003425C4` |
| H11 | 003425C4 | 288 | - | `0x001DC4C8` |
| H11 | 00377308 | 76 | door+out | `0x002927A0` |
| H11 | 00432F74 | 164 | other | `0x004A7620` |
| H11 | 004A7620 | 2272 | - | `0x003418E0` |
| H11 | 004A8930 | 716 | other | `0x004A7620` |
| H11 | 005373A0 | 196 | - | `0x001DC4C8` |
| H11 | 0068B2DC | 76 | other | `0x004A8030` |
| H12 | 00276ED4 | 736 | - | `0x002FD11C` |
| H12 | 0027B078 | 48 | - | `0x00276ED4` |
| H12 | 002FD11C | 432 | door | `0x003A9CAC` |
| H12 | 0043D874 | 36 | - | `0x0051B20C` |
| H12 | 00467704 | 104 | - | `0x0043D874` |
| H12 | 00468030 | 924 | - | `0x00467704` |
| H12 | 0051B20C | 20 | - | `0x00276ED4` |
| H12 | 0052A378 | 192 | - | `0x00582178` |
| H12 | 00582178 | 60 | - | `0x00467704` |

## Link's own frame

Written 2026-12-23, at bd2e0d71, as a survey: nothing in this section is ported unless it says so. The frame itself, story L1, is ported since ("His frame, as ported", below), and the rows it corrects are put right here. The section follows `0x001DE420`, which runs for Link at every step of the
game, and shorter the four other calls of his own (`0x001DB544`, `0x001DD334`, `0x001DC804`, `0x001DC9C8`).

"Seen" means it ran in the original's code under the test harness, with a Link the original made ("How it was measured"). "Read" means read in the code and never seen running.
Sizes are bytes of the original's code. A function is **open** when no row of docs/ported.tsv has it. "Flat" is Link as a painting on a wall, "free" is any other time.

### In short

- **260,052 bytes in 205 functions are open or upstream's under his frame.** 182,316 of them, in 18 functions, look for walls and make the painting on them. 49,788, in 98 functions, stand in docs/collision.md, in
  "Making Link" or with the effects and sounds. 676, in 10 small ones, are upstream's matched code. **What is Link's own is 27,272 bytes in 79 functions.**
- **10,052 more, in 43 functions, are reached only through tables or from the other calls**: who listens to his balls, what his state machine asks as he stands and walks, and the way out of a room.
- **The great wall function runs when he merely stands.** `0x001EA96C` (80,724 bytes) is called at every step on the ground, free or flat. With no wall near, 1,536 bytes of it run and it gives up. Near a wall it goes on.
- **Nothing found uses that answer before he has the bracelet.** Whether it may wait until then is the one choice that decides how soon he walks ("The wall he can't enter yet").
- **To walk around his house: 80,372 bytes** in the stories "Making Link" and docs/collision.md already have (55,812) and in five new ones (24,560). A sixth (3,600) keeps him from catching on corners.

### What it does, in order

Read from the machine code of `0x001DE420`, 1,336 bytes. S, W and F mark what was seen while he stood, walked and fell; "-" never ran, and "read" is a piece of the frame itself, not told apart in the run.

| | what | function | bytes | seen | story |
|---|---|---|---|---|---|
| 1 | while +0x6BB is set only his state machine runs, and nothing below | `0x002927A0` | | - | L1; ported |
| 2 | his way (+0x3E8) is kept at +0x71C | | | read | L1 |
| 3 | what he carries (+0x620) is let go of when the actor is gone or no longer carried | | | read | L1 |
| 4 | the item asked for on each of three buttons is put there when no other has it, but for the states 0x4D to 0x50 and 0x52 | `0x00540048`, `0x002D4460` | 312 | SWF | L1 |
| 5 | how free of the wall he is (+0x5B0: 1 free, anything else flat) goes toward what is asked (+0x5A8), 0.5 at a time: two steps in or out | | | read | L1 |
| 6 | the gauge fills, or is used while he is flat, with its warning sounds; empty, it throws him out of the wall | `0x002D3CD4`, `0x001DCE44` | 1,116 | SWF, - | L1 |
| 7 | the stick: its way turned by the camera's, how hard, and what it was | `0x0031E324`, `0x0054D04C` | 628 | SWF | L1 |
| 8 | his weight, up to a fastest fall | `0x003426E4` | 128 | SWF | L1 |
| 9 | where he looks: ahead (+0x6BF clear), or at a place (+0x70C) with his head turned to it | `0x001DD1D8`; `0x004D891C` | 348; 1,468 | SWF; - | L1; L6 |
| 10 | **his state machine** ("Each frame, as ported") | `0x002927A0` | | SWF | ported; what it asks: L5 |
| 11 | **his step** (below) | `0x00342C24` | 5,556 | SWF | ported ("His step, as ported") |
| 12 | what can hit him | `0x00361C34` | | SWF | ported |
| 13 | what of him is shown | `0x001DC9C8` | 920 | SWF | ported |
| 14 | the place his action could be used on (+0x618) kept, and a new one asked for (`0x0053F758`, H9) | `0x002D12F8` | 80 | SWF | L1 |
| 15 | the low-hearts sound, `SE_S_HART_WARNING` | `0x00587B50` | 44 | - | L1 |
| 16 | an effect named `Run` at his feet, kept or let go | `0x001DCF58` | 360 | SWF | L1; starting it: K7 (ported) |
| 17 | whether an event has him; if one has just taken him his speed is 0, but for a few states of going down | `0x002904F8` | | SWF | ported |
| 18 | five rooms set a flag in his machine: +0x7C in (0, 0x2A), (5, 9), (4, 0xE) and, with the event flag 0xF2, (2, 0); +0xCD is cleared in (0x16, 2) | | | read | L1 |

**His step** (`0x00342C24`), in order:

1. His speed goes toward the way the state asks for (part +0x604's +0x60). Two pushes are added. What carries him turns him.
2. The place: speed and a push, laid along the slope he stands on; he slides down what is too steep. Below the world's bottom he falls (+0x4B8), and that is all.
3. **The balls** (`0x00341D28`): two at his head, then his main one from the last place to the new. It is tried up to three times more while there is a wall and no floor. All go through the collision's moved
   ball, `0x004A7620` (C9): three times a step while he stands or walks.
4. **Where he last stood well** (`0x0034097C`): if he is on good ground, eight lines round him move the place in from an edge. The newest place and four older ones, more than 1.5 apart, are kept (`0x00341A34`).
   H11 takes him back to one of them ("Back to safe ground").
5. **Can he go into a wall here?** `0x0053F608` says whether to look, and `0x001EA96C` looks. It ran at every step on the ground, and not once while he fell.
6. Slower by the ground: sand, water. **Round a corner** (`0x00341458`): when only one side of him is stopped he is moved past it.
7. The ground is told to his model and things (`0x001DE0E8`), to the sound (`0x004EAA74`) and to his effects (`0x0035227C`); splashes (`0x001DDB70`); this step's requests are cleared.

On stairs (states 0x63 to 0x66) and wherever a state says so, 3 to 5 are one line down to the floor instead (`0x004A8030`, `0x0038ADC0`).

**The balls' listeners are reached through tables only**, so no count of calls shows them. They run whenever a ball or line meets something, and are his whole sense of the ground.
`0x003427F8` (1,068) is told of every face or actor met: floor, slope, wall, water, burning ground, a hole. `0x003417D8` (224) takes the floor's height ahead; `0x00342764` (60) knows water only. The same goes for
`0x005896AC` (C9), `0x00589A8C` (C6) and C7's two: **C7 is needed though no call to it shows**.

### His frame, as ported

`src/game/player/player_frame.cpp` (`Player::calc` and the parts' own steps). What it needs of others is called through `gPlayerParts`; what of it is not ported stops at its address in the game:

| what it needs | function | story | how his frame uses it |
|---|---|---|---|
| his step | `0x00342C24` | L2 (ported) | given +0x604, whether his state has flag 2, and whether his machine's +0x20 is 8, which it never reads |
| what is shown of him | `0x001DC9C8` | H8 (ported) | given him |
| a place his action could be used on | `0x0053F758` | H9 | his action's slot +0x24, given the place to write (+0x618's +0x14); the byte it answers is kept at +0x2C |
| something in the way there | `0x0052E454` | H9 | given a place, how near (1 round him; 0.1 before the wall, or 0.15 when he stands on kind 0xC with flag 2) and 1 |
| his kind of state | `0x0053F5E0` | H8 (ported) | 8 lets go of "Run" |
| a way kept within an angle of another | `0x004D891C` | L6 (ported; "His head") | given the way he looks, as long as it is to the place; the way to the place; 1.0; 50 degrees; 0. Only with +0x6BF set |

**What his step finds done, and what it must leave.** Three things the frame sets before his machine runs, so the machine's states can change them for his step:

- **How much he weighs off the ground** (+0x604's +0x15C) is 1 again. His weight itself was taken from his speed before that, with what the last frame's state had left there. On the ground (+0x324 bit 1, without bit 2 or with bit 4) it is always 1.
- **Where the state wants him to go** (+0x59C, three numbers; the part's +0x60 points at it) is 0.
- **The stick** is read: how far (+0x24), which way with the camera (+0x2C), and on a wall how far to the right (+0x28, below 0 to the left).

His step's own answer is needed one frame later: +0x3BAE of the contacts, 1 when it found a wall, is what `0x0052E620` asks for. It needs +0x324, +0x328 and +0x33C of what he stands on, too.

**The gauge** (+0x5F8). It holds 600, or 900 with +0x38 set, and what is left is at +0x10.

- Free, it fills by 1 a frame, once the frames at +0x1C are over: ten or fifteen seconds of 60 frames from empty to full. With +0x39 set it is used instead, by +0x14.
- Flat, +0x14 (1) is taken each frame, but while +0x5AD is set. At three tenths `SE_S_MAGIC_WARNING` sounds every 16 frames, at one tenth `SE_S_MAGIC_WARNING_FAST` every 8.
- When there isn't more left than a frame takes, it is 0 and he is put out of the wall (`0x001DCE44`), in the states with flag 0x80.
- While it is being filled (+0x20 above 0) it goes a tenth of the way to +0x28 each frame, 1 at least, with `SE_S_MAGIC_RECOVER` held and `SE_S_MAGIC_RECOVER_FIN` at the end. Only what it goes on by is added to +0x10; +0x2C counts it.
- In an event, or in a state with flag 0x40, nothing of it moves.

**In and out of a wall** (`0x001DCE44`). With a wall ahead (`0x0052E620`) his machine is asked for the state 0x67 with the wall's way, place and number. Else, when he is flat, it is asked for 0x68, or 0x69 when the gauge put him out; not in the middle of being
asked for 0x5F. The wall ahead needs the bracelet's flag 0xFA, him free, ground under him (or not falling), nothing within 1 of him, no deep water, the step's answer 1, and room before the wall.

**Which rows are skipped.** With +0x6BB set only his machine runs. In an event the gauge and the low-hearts sound stand still, and nothing else is skipped: his step, what is shown of him and the stick go on, and the machine is told that one runs.

**Tests**: `link_frame`, `link_frame_gauge`, `link_frame_stick`, `link_frame_wall`, `link_frame_sound` (`tests/differential/test_link_frame.py`, `tests/objects/link_frame_read.py`). On the Link of `link_made`, with the six above and his machine's two answered: every call in order with
what it is given, and every byte of him and of his parts, over drawn sticks, gauges, hearts, ground, events and rooms.

### His step, as ported

`src/game/player/player_step.cpp`: `PlayerPart604::step`, in pieces by what they do, in the original's order. It is given how he moves: 0 by the balls, 1 taken along by his state, 2 neither (only the machine's state decides).

- **His speed** goes a share of the way asked for (+0x60): all of it on the ground and in state flag 2, 0.015 in deep water, 0.05 on ice, none otherwise in the air. "All" is +0x158 and a 64th of what that leaves of 1. The two pushes (+0x510, +0x51C) come after it, then +0x530
  times all. As a painting he has the way asked for as it is, without the height.
- **His place** is his speed and what carries him (+0x4D8). On the ground both are shortened by the slope's cosine, and he goes up by its sine; downhill twice that, so he doesn't leave the ground. The slope pulls him 0.025 times its sine and cosine; where it is too steep +0x15C times that.
- **20 below or lower** +0x4B8 is set and the step ends: nothing is told to anyone, and the requests stay.
- **Taken along**, he stands on what he stood on the step before, made level. The floor under him lifts him when it is less than half a unit up. In states 0x63 to 0x66 he then stands on level ground of the kind 5 whatever is there.
- **He slows** by half of +0x4D0 each step on the ground, by 0.02 times +0x500 in deep water, by 0.05 times +0x4FC on ice (0.02 when nothing is asked of him), by a tenth when pushed. In the air it is a 64th. On the ground he stops at once below 0.0125 of what he slows by, when nothing is asked of him.

**What it calls through `gStepParts`** (`player_step.h`), which the tests answer. In the game those not ported stop at their address: only what he does flat on a wall, and the search for a wall to go into:

| function | story | what for | what the step takes from it |
|---|---|---|---|
| `0x004A8564` | ported (docs/collision.md, "The faces gathered") | the faces near him gathered, each step he is free | nothing itself. The list is read by the balls (`0x004A7620`, each question's +0x28) and by the line down |
| `0x004A7620` | ported (docs/collision.md, "A ball") | a ball moved through the world, for `0x00341D28` ("The balls that hold him") | what it met, how far it pushes him, and what his listener is told |
| `0x0034097C` | L4, ported | the balls and the edges, when he moves by himself ("Where he last stood well") | the same |
| `0x00341458` | L6, ported | round a corner, in states with flag 0x8000 on the ground | nothing |
| `0x004EAA74` | L6, ported | the kind of ground told to the sound, last of all | nothing |
| `0x001EA96C` | L7, L10 to L15 | the wall before him | "The wall he can't enter yet" |
| `0x003408B4`, `0x00341C30`, `0x001E44C4`, `0x002D3194`, `0x002D18BC` | L8 | as a painting | his place; the way he is turned; his size on the wall |
| `0x001E9098` | C13, ported but for the two ways along the walls (docs/collision.md, "The walls round him") | what is out of the wall a little ahead | the way out of the wall he goes by |

The line down when he is taken along (`0x004A8030`, from 1 over him to 20 under) goes through the collision (`CollisionMgr::line`): whether it met something, and the height at +0x1D8, which his listener `0x003417D8` writes.

**What L3 and L4 find done.** The step has moved him already: +0x3C's place is the new one, +0x40's the last. What he stood on is at +0x300 on (`groundBefore`) and +0x324 is empty, as are what he touches, both pushes, +0x4B8, +0x4B9, +0x534 and +0x168 to +0x16A but for which way the slope went (+0x169 up, +0x16A down);
+0x16C is 1 when he is free. **What they must leave**: +0x324 on of what he stands on now, as how he slows, the corner, the light on him and the sounds go by it in the same step; +0x534 when he splashes; each touch counted at +0x3CC with its way at +0x348 on, which the step then makes level.
The step reads his place and speed through +0x3C and +0x44 again after them.

**Tests**: `link_step_*` (`tests/differential/test_link_step.py`, `tests/objects/link_step_read.py`), on the Link of `link_made` with his things' models: every call above in order with what it is given and his place and speed then, and every byte of him and of his parts after it.
For the stand-in the original's search runs itself up to where it asks for the first face, and is answered there: none, or a wall. Where a wall is answered, the bytes listed below are cleared on both sides then; where none is, only those ours has nothing of.

### The balls that hold him

`src/game/player/player_balls.cpp`: `PlayerPart604::hold` (`0x00341D28`). Given whether his listener is told what they meet, and whether they push him: 1 and 0 from his step when he is taken along; `0x0034097C` has its own. Nothing while he falls (state 0x11).
Each ball is a question to `0x004A7620`: a way, a radius (0.4 times a size), what it sees (a mask), and how long the way may be in radii (4 at most here). It pushes the place it is given, which is a push from 0, and his place moves by that push afterwards.

| ball | when | from, to | size | sees | told | |
|---|---|---|---|---|---|---|
| at his head | +0x166 | from 0.2 under where it goes | 1; 1.3 in states 8, 0x3B, 0x3C, 0x3E | 0x18 | his listener, with +0x164 set | its push up counts only in those four states |
| over his head | the same, and he is told | the same | a fifth more | 0x18 | nobody | moves nothing |
| at his feet | always | from his last place, with what carried him (+0x4D8), to his place | 1; 1.25 in states 0x45, 0x49; 0.8 with +0x52D | 0x5BF; 0x5FF in 0x46, 0x4E | his listener | 0.2 lower when he isn't pushed |
| the last | +0x167, and he is told | the same way, at the height +0x17C | +0x180 | 0x39 | nobody | its push up doesn't count |

- **Where the head's ball goes**: 0.2 over his place and 0.2 back; right over his place when his head's joint (with +0x160 ahead of him) is more than half a unit aside, or he is in states 0x2A, 0x34 and 0x38.
  In the four states above it is 1 higher. (The code takes that back for a state of the kind 8, and none of the four is.)
- **Something met there** shows less of him (his model's +0x104 is 0.5), by either of the first two, unless an event has him (kind 0x14, `0x0052EB7C`).
- **A wall and no floor**: the feet's ball is asked again, up to three times, from the same place to where the push has put him. Pushed, and in most states (`0x0053F6D8`: not 2, 0x41, 0x4E, 0x51, 0x68, 0x69, 0x89, nor the kind 0x16), he is let down 0.05 first, so he slides
  down along what he can't stand on. What he stood on is forgotten each time, unless +0x344 keeps it.
- **After it**: +0x4B9 a wall at his head or feet, +0x4BB the floor, +0x4BC the wall at his feet alone, +0x168 when he left too steep a slope (+0x169) with nothing under him, +0x16E whether any ball pushed him along the ground.

**Tests**: `link_balls` and `link_balls_told` (`tests/differential/test_link_balls.py`): every ball in order with what it is given and where he is, and every byte of him after it. `0x004A7620` is answered there: whether it met something, the push, and what his listener, which runs itself, is told.
Then his step taken along in a made-up room, with the balls in it and its line down through the real collision.

**Run whole**: his step, `link_rooms`, `link_rooms_edge`, `link_rooms_water` and `link_rooms_ice` (`tests/differential/test_link_rooms.py`): dozens of his steps on end in rooms of two dungeons, each from where the last left him, with nothing of the collision answered: the faces gathered round him,
each ball at the walls and floors of the player's files, what his listener makes of them, the lines round him that look for an edge, and the places kept. He stands, walks into a wall and stops, goes along it into a corner, up and down a slope, off an edge, falls onto the floor.

His frame, `link_walks_house`, `link_walks_field`, `link_walks_pool`, and each with `_drawn` (`tests/differential/test_link_walks.py`): in his house, before it, and in the water dungeon's first room, a frame at a time as the world runs an actor's (`0x0014DDEC`, and `0x001DE420` when it says so), with the stick held.
Every byte of him and of his parts is compared after each frame. His machine's frame is his own, with all it asks of the game and what is shown of him. Answered are only what isn't ported and he goes on after (a footstep's sound), and the
search for a wall to go into, which finds none. A walk ends where he does what isn't ported: he is hurt by a fall (`0x00365C84`).

**His last place has to be kept up** (+0x368): the feet's ball starts there, and a way cut into steps ends at the first that touches, the floor too. When it is left where it was, he gets a step or two away from it and is put back (seen in both). In play every actor's step does it before the actor's own (`src/game/actor/actor.cpp`, where the actor may move).

**What holds him in a pool is the water, not the floor.** The bottom of the water dungeon's first pool, 2.5 under the floor, is made of faces of the kind 10, which his listener (`0x003427F8`) answers with +0x4B8, he falls, and with "not met" in every state; his feet go through it.
The water's surface is a file of its own (`dgn_WaterSurfaceEnt`, two faces of the kind 7 and the surface 0xC), which the stage places on a rail from 20 under to 0.5 under. With it there he stops at 0.5 under and stands in deep water. (The actor that moves it was not looked at.)

### Where he last stood well

`src/game/player/player_good_place.cpp`: `PlayerPart604::ballsAndEdge` (`0x0034097C`), `keepPlace` (`0x00341A34`), `ballMeets` (`0x003418E0`), and what his machine says of it, `keepsNoPlace` (`0x0053FC7C`) and `staysPut` (`0x0053FF58`,
with `0x00556F8C` written into it). His step calls it whenever he moves by himself. In order:

1. **The balls** (`0x00341D28`), told and pushed.
2. **Standing still, he stands still**: on a floor that isn't too steep, in this step and the last, not rising, with nothing asked of him (+0x60), he is put back at the last step's place, and so doesn't creep down a slope. What carries him (+0x4D8) moves him,
   and then the balls are asked again, not told. What he stands on is the last step's. Nothing is kept then. Not in the states of being hurt, some of pushing and pulling (0x43, 0x45, 0x46, 0x4E, 0x74, 0x75, 0x77), nor while +0x160 of a sword's action or +0x144 of the
   hammer's is set.
3. **Whether this is a place to keep.** All of these: he stands, not on too steep a slope; he is above -20; no ball pushed him along the ground (+0x16E) and +0x1E0 is 0; his state has flag 0x20000, for two frames at least, with no other asked for;
   he is not in deep water, unless he swims; his machine's +0xCD and +0xD0 are set; he moves along the ground or is carried; and everything he has touched is part of the map.
4. **Part of the map** is one of 12 kinds of actor: `MapField`, `MapDungeon`, `MapFixed`, `MapPartsFixed`, `MapBlock`, `MapSurfaceFixed`, `MapSurfaceFloor`, `MapSurfaceRoom`, `AreaLoad`, `MassBlockColorRed`, `MassBlockColorBlue`, `MojWaterModel1`. `MapFloatRoom` is one only in the
   place 10, 2, in its room 0. One actor that is of no such kind, or is gone, and the place isn't kept. The number 0 is passed over.
5. **The edge.** Eight lines round him, 0.4 away, an eighth of a turn apart, from a quarter over his height to a quarter under it. A way whose floor isn't within a quarter of his height is open. The place is moved away from all open ways together, by 0.15 for
   each, five at most; so up to 0.75. There must be a floor there too. It is no place to keep when all eight are open (a post), or when open and not open change more than twice round him (a bridge, a gap). The lines ask only the first of the
   collision's lists, but in the place 10, 2 above all of them. When he is carried straight up there are no lines.
6. **No wall between**: one more line, on all lists, from him to the moved place; of what it meets the kinds 3, 4 and 5 count.
7. **He fits there** (`0x003418E0`): a ball of 0.4 let down from 2 above (3.5 in the room 13 of the places of kind 0x14, 1.8 in those of kind 9) meets nothing.

`0x00341A34` then keeps it as the newest, at every step. It goes on the list of the four older ones only when it is more than 1.5 along the ground from each of the last two of them. With its third argument set the place is every one of the five, and with its fourth it isn't
asked whether he fits: that is what `ZeldaScroll` does. Whether he stood in deep water is kept with each.

A distance between two places that is no number counts as far. A floor's height that is none counts as his own: its sign is turned before its bits are compared.

**Tests**: `link_good_place`, `link_good_place_kept`, `link_good_place_room` (`tests/differential/test_link_good_place.py`, `tests/objects/link_good_place_read.py`), on the Link of `link_made`: every ball and line in order with what it is given, what his listeners say of what they
are told, and every byte of him and of his parts. The lines and balls are answered; in the last test the lines go through the collision, over a made-up room with a floor, two steps, a bridge, a post and walls. The balls are answered there too. With nothing answered, in the player's rooms: "Run whole", above.

### Back to safe ground

`src/game/player/link_safe_ground.cpp`: `Player::backToSafeGround` (`0x001DC4C8`), given the way he is then to face. Who asks: his machine's count while he has no hearts, at the 150th step (`0x00377308`, `StateMachine::countHeartsGone`), and two
places of the states of taking a hit (`0x00364DDC`, `0x00364F28`, not ported). The room he is in is noted first.

1. **The sand.** Every actor of the kind 0x19 that is a piece of the Sand Rod's sand is asked whether it has the place a tenth over the newest kept one (`0x005373A0`). If one has, a line is let down from 6 over that place to it,
   on the second of the collision's lists. Only a piece of the sand counts (`0x001DDA48`, which keeps its height at the Player's +0x720). If the line meets one, he is put there, at the place's own x and z. With no hearts and
   that in another room, the state 0x29 is asked. Nothing here asks about water.
2. **Else the places** (`0x003425C4`, `PlayerPart604::safePlace`): the newest where a ball his size meets nothing (`0x003418E0`, "Where he last stood well"), else the first of the four older ones where it meets nothing.
   If it meets something at all five, the newest is copied to a sixth place (+0x130) and set on the floor found under a point 2.25 over it: a line from 1 over that point to 20 under it, on every list
   (`0x002760AC`, the stage's own listener `0x002771B4` keeping the highest met). With no floor it stays at the newest's height. That place never counts as water.
3. **The state.** When the place was in deep water, 0x3F is asked. With no hearts and the place in another room, 0x29 is asked after it, and so instead of it.
4. **He is put there** (`0x001DE378`, `Player::putAt`): that is his place now and his last (+0x3D0, +0x368), turned as asked; +0x504 is half a unit above him (`0x00341240`); what of him is shown is made ready
   (`0x001DC9C8`); and the lights that follow him are told (`0x003879AC`).

The count (`0x00377308`) is the machine's +0x5C: cleared at every step with a heart left, one more at each without, and from 150 on he is put back at every step. It is asked at the end of the machine's step, and only when
that step's flag is 0.

The game's host passes both `0x00377308` and `0x001DE378` on to these. The states that take a hit are still a stand-in.

**Tests**: `link_safe_ground` (`tests/differential/test_link_safe_ground.py`, `tests/objects/link_safe_ground_read.py`), on the Link of `link_made` in a made-up room with a floor, a block over part of it, a piece of
sand and nothing: every line and ball in order with what it is given, the stage's highest place, the lights' places, and every byte of him and of his parts.

### What runs when

- **Standing free**: all of the table but 1 and what is marked "-"; steps 1 to 5 and 7 of his step. 216 functions, ported ones included.
- **Walking**: the same, and `0x00341458`, `0x0053FC7C`, and seven more that his state machine asks for (`0x002D5350`, `0x002D57FC`, `0x0053EE40`, `0x002900EC`, `0x0028D7A4`, `0x0028F1FC`, `0x004EB78C`).
- **Falling**: the state changes to 7. The wall isn't looked for, and a line round him is (`0x0052E454`, ported with H9).
- **Only near a wall** (read): the rest of `0x001EA96C` but its last part, which makes what is drawn. **Only at a corner** (read): the lines of `0x00341458`, `0x003405D8`.
- **Only flat** (read): `0x003408B4`, `0x00341C30`, `0x001E44C4`, `0x002D3194`, `0x002D18BC`, `0x001E9098` (C13), the last part of `0x001EA96C`, and C14.
- **Only with something to look at** (read): `0x004D891C`. **Only in a case**: letting go of what he carries, the empty gauge, the low hearts.
- Hurt, dying, items in use and events are states: his frame does the same, and what differs is asked by the machine. Those states are not in this survey.

### The wall he can't enter yet

`0x001EA96C` writes how it went to the contacts' +0x3BAE: 0 none, 1 found, 2 kept. A search of all functions for reads of that byte finds seven: `0x00342C24` itself, `0x0052E620` (may he go in now?), `0x001E9098` (flat), and four
other actors with contacts of their own. `0x0052E620` asks for save flag 0xFA first (`0x00537C3C`), and does not look at the byte while it is off. The bracelet's picture on Link's arm goes by the same flag
("What is shown of him"). So until he has it, the answer seems to change nothing. That was read, not tried.

Three ways there were: all of it before he can stand by a wall (205,460 bytes); the start of it with a stop where a wall is taken, which is right in the open and useless in a house; or not to look while flag 0xFA is off. **The third is what the game does now**, until L15 is in (`searchStandIn`,
`player_step.cpp`). It is a stand-in for what isn't ported, not a change of ours:

- **With the flag on it stops** at `0x001EA96C`.
- **With it off** nothing is looked for, and what the original writes when it finds none is written, as far as ours has it: +0x3BAE, +0x3BA4 and the count at +0x3BB4 are 0, +0x3BA8 is -1; and where it would have looked: its place (+0x30) and axis (+0x54), and a box with its middle and half its longest side (+0x7C to +0xA3).
- **Not written**, as only the search and what goes by a found wall read it: +0x00, +0x04, +0x28, +0x48 to +0x53, +0x60 to +0x73, +0x78, +0x3BB0, and +0x3DC2 to +0x3DC4 of his contacts (+0x5F4).
- **By a real wall our memory differs.** The original then finds it, and keeps where it is: +0x3B40 to +0x3BAF of the contacts, himself +0x5AE, +0x5AF, +0x5B4 to +0x5BF and +0x5C4 to +0x5F3, and his moves' +0x58. No reader of these was found that runs while he is free and the flag is off:
  they are read when he is flat, in state 0x67, or after `0x0052E620` has said yes. The action button (`0x00348558`) reads +0x3B64 behind a check of its own that he may go in.

### The other four calls

| call | when | what | open under it |
|---|---|---|---|
| `0x001DB544` | he is told to go | in two kinds of place (7 and 0x25) his hearts are filled; the machine is told; the place is kept in it (`0x00293388`) | 148: L9 |
| `0x001DD334` | he is told of the events | not while +0x6BB is set. `0x00290EA8` then does the first thing it finds waiting: a warp, going down, a walk in, another room, **a door or stairs he touched** (`0x005416A0`, which asks for the next stage), a talk (`0x0029218C`). With none, the state's own slot +0x18 is called | 3,336: L9 2,828, W19 508 |
| `0x001DC804` | drawing | the ground and side told to his model and the 25 things: what `0x001DE0E8` does | 284: L9 64, L2 220 |
| `0x001DC9C8` | also step 13 | what of him is shown | ported |

### The stories proposed

In the order: standing, walking, walls, the rest. L3 and L4 can be written before L2. "+" in the functions' table marks what no direct call from his frame reaches.

| story | bytes | fns | seen | what it is | for players | the test that tells | needs | for Sonnet |
|---|---|---|---|---|---|---|---|---|
| L1, **ported** | 5,000 | 18 | 4,716 | His frame, the stick, the gauge, his fall | he answers the stick; the purple gauge fills and warns; the low-hearts sound | `0x001DE420` with the machine, his step and H8 answered: every call in order with what it is given, for drawn sticks, gauges, hearts and flags | H8 and H9 for the whole; can be written with both as stops | yes |
| L2, **ported** | 6,832 | 15 | 6,628 | His step | he goes where he looks, down slopes and slower in sand and water, with his splash | `0x00342C24` with the balls answered by hand: place, speed and every byte of +0x604, standing, walking, on slopes, in water, below the world | H3, L1; stops for L3, L4, L6 to L8 | no: 5,556 bytes of floats in one function |
| L3, **ported** | 4,656 | 12 | 2,240 | The balls that hold him, and who listens to them | he stands on the floor, stops at walls, falls off edges | `0x00341D28` on the player's stages with drawn moves; the listeners alone with drawn faces and actors of each kind | C2 to C9, H3 | the listeners yes; `0x00341D28` with a careful review |
| L4, **ported** | 3,364 | 6 | 2,492 | Where he last stood well | after a fall he comes back to a sensible place | `0x0034097C` in a made-up room with a floor, an edge and a pit: the five kept places compared | L3, C6; `0x003418E0` of H11 | no |
| L5, **ported** | 4,708 | 27 | 3,736 | What his machine asks as he stands and walks | he turns, starts, stops, and his feet are heard | kind 0's own test with these no longer answered | H9 for `0x005467C0`; ALBW-457 joins it | yes |
| L6 | 3,600 | 16 | 912 | Slipping round a corner, turning his head, and the ground told to the sound | he doesn't catch on corners; he looks at people; steps sound like the ground | `0x00341458` at a made-up corner; `0x001DD1D8` with drawn places to look at; the sound's command compared | L2, C6 | yes |
| L7 | 3,600 of 80,724 | part of 1 | 1,536 | Looking for a wall to slip into, and finding none: the start of `0x001EA96C`, `0x001EA96C` to `0x001EB72C`, and its end from `0x001FE470` | nothing to see | the same calls with no face near, and with faces that are turned down; a loud stop where a wall is taken | C10, C12, `0x004AAF44` of C13 | no |
| L8 | 6,124 | 20 | 0 | Link as a painting: his step on the wall and what is drawn of him | he walks along walls, blinks and stretches | the flat ways of `0x00342C24` on a hand-made wall; `0x002D3194` for each number of motion | L2, H3, H8, C13 | no |
| L9 | 3,040 | 8 | 0 | The other four calls: told to go, the way out, his draw | a door, stairs or a hole take him where they lead | `0x00290EA8` with each thing it can find in the machine | H5, W19; not needed until he leaves the house | yes |
| L10 | 7,596 | 8 | 0 | The small ones the walls share | nothing alone | each alone, on faces of the player's files | C13 | no |
| L11 | 11,536 | 2 | 0 | The sides of a face, left and right: one body written once for both | the painting bends round a side | both on the same faces, mirrored | L10 | no |
| L12 | 16,124 | 2 | 0 | A face joined to the next, left and right: `0x0064CB28`, `0x0064E9F4` | the same | the same | L10, L11 | no |
| L13 | 5,040 | 3 | 0 | What is drawn of it: `0x00570D00` and two small ones | the painting is seen on the wall | the triangles compared | C14 | no |
| L14 | 61,296 | 2 | 0 | Round the corner, left and right: `0x0063AEA8`, `0x0064268C`. **Four stories**: 30,692 bytes of reading, cut into four | he goes round corners | each piece with what comes before it done | L10 to L12 | no |
| L15 | 77,124 | rest of 1 | 0 | The rest of `0x001EA96C`. **Ten stories** of about 7.7 KB | he can go into a wall | from the start of L7 to each cut, at walls of the player's stages | L7, L10 to L14, C14 | no |
| **all** | | **219,640** | **140** | | | | | |

- **"Seen" counts a function whole** once any of it ran, but for L7. Of `0x00342C24` 2,472 of the 5,556 bytes ran.
- **209,588 bytes in 97 functions are under his frame; 10,052 in 43 are not**: L3's listeners 2,304, L5 4,708, L9 3,040.
- **L7 and L10 to L15 are one piece of work cut into nineteen**, 182,316 bytes. Three functions are over 8 KB each, `0x0063AEA8`, `0x0064268C` and `0x001EA96C`, and can only be cut inside: a stop at each cut, its address
  chosen by whoever has read that far. `0x0064E9F4` is 48 bytes over.
- **Left and right are twins**, so the reading is less than the bytes: `0x00649E18` and `0x0064B4A0` are the same code but for a direction (99.8% of the instructions), `0x0064CB28` and `0x0064E9F4` about 93%, `0x0063AEA8` and `0x0064268C`
  about 95%. What differs still has to be read.
- **Shared**: `0x001EA96C` serves four other actors, and `0x001E9098` (C13) calls `0x00649E18`, `0x0064B4A0` and `0x001FE680`. `0x004D0194` and `0x004D0268` serve 16 and 17 functions, `0x00588C14` 91, the sound's command `0x00412A3C` 32.
  `0x005416A0` is also asked by three others. L5's `0x002D55E8`, `0x002D5350` and `0x0028D7A4` serve most kinds of state.

### The shortest way to "Link walks around his house"

1. **H3, H8, H9** (12,428): what his step keeps, what is shown, put at his door.
2. **C2 to C9** (43,384): the ball, and the line.
3. **L1, L3, L4, L2, L5** (24,560): his frame, the balls, the kept places, his step, what his states ask. `0x003418E0` (340, H11) comes with L4.
4. **L6** (3,600) for corners.

That is 80,372 bytes, 83,972 with L6. It supposes that no wall is looked for while flag 0xFA is off. To look and stop where one is taken, add L7, C10, C12 and `0x004AAF44`: 17,584.
Not in it: the effects and sounds of K7 and K15 (his dust and steps; both were asked for while he walked), the camera, other actors in the house, and going out by the door (L9, W19).

### What still stops him

What of the running program is not ported, in the order he meets it from the door of his house on. Measured on the original (ALBW-457), and gone through again when his balls, his kept places, who is hit and the way back were ported: Link on the floor of his house, its own collision round him, each thing done to
him by the stick and the buttons, and every call of a function that isn't ported noted. Sizes in bytes.

| | when | what | bytes | for what |
|---|---|---|---|---|
| 1 | he is made, and at each change of state | `0x0010F9AC` | 412 | the sounds of his motions, by name (from `0x0028DA64`) |
| | walking, turning, stopping, slow steps, standing for long; along a wall, against it, in a corner | nothing more | | |
| 2 | something before him that can be used (a pot) | `0x00361FA4` | 352 | at every step: his receiver's note of it. Then the thing's own slot +0x4C, `0x0052F888` for a pot's class, and +0x50, `0x001E4694`, once he does it |
| 3 | the action button | kind 16, Grab | 3,444 | with nothing before him too: `0x002DCA80` (96), `0x002DBC50` (2,092), `0x002DC598` (1,256); then `0x004D80EC` (340), the way to what he takes |
| 4 | he falls off | kind 1, DamageFall | 8,200 | `0x00363A0C` (3,512), `0x00364A34` (4,688) |

**His items**, each on the first button:

| item | stops at |
|---|---|
| 1, 5, 0xF, 0x17 | nothing more |
| 3, the boomerang | `0x001DD3A0` (176) |
| 4, the bow | `0x004E2880` (216), the arrow |
| 6, the hammer; 0xA, the Tornado Rod; 0xB, the hookshot | their kinds, 6, 7 and 11 |
| 7, the Sand Rod | `0x00148724` (404), the sand |
| 8, the Fire Rod | `0x0018B874` (304), then the making of the fire's actor (`0x004C4A70`: its kind isn't ported) |
| 9, the Ice Rod | the same for the ice's |
| 0x10 | `0x0052E2B8` (116) |
| 2, 0xC to 0xE, 0x11 to 0x16 | kind 23: `0x0038B670` (2,244), `0x0038C3F8` (6,808) |

**The states of the ported kinds**, asked for with nothing told: 0x63 and 0x64 (stairs) stop at `0x004D80EC`.
The kinds that aren't ported are 1, 6, 7, 8, 9, 11, 15, 16, 17, 19, 22, 23 and 24 ("The 25 kinds" has their sizes). Of kind 20 the frame, `0x002D8484` (7,968), stops.

**All that `gameHost` still stops at**, with its size:

| what of | functions |
|---|---|
| the world, and where he goes | `0x004D80EC` 340, `0x0053F2D4` 300, `0x001E6778` 244, `0x001E5FC4` 1,312, `0x002C1658` 200 |
| himself | `0x0052E7D8` 100 (what a hit takes), `0x0029218C` 496, `0x001DD3A0` 176, `0x0052E2B8` 116, `0x00556068` 148 |
| his items' things | `0x0018B874` 304, `0x004E2880` 216, `0x00147DBC` 1,416, `0x00148354` 8, `0x00510288` 256, `0x00510388` 844, `0x00148724` 404 |
| stairs | `0x005416A0` 740 |

Past it: what the query tells his receiver, `0x00361FA4` 352, `0x00361B04`, `0x00361BEC` and `0x00362198`.

### What his sword touches

The shape the sword cuts with has a target of its own in the collision (the action's +0xE4), and whoever asks that target and is touching it
is told to the action first (docs/collision.md, "Who is hit"): `0x0031EBA0`, `SwordAction::touches`, in `src/game/player/sword_hit.cpp`. What it
answers says whether the touch counts at all. Nobody is hurt or pushed here: that is for the one who asked.

In this order:

1. **What he stands on doesn't count** when its shape's mark (the answer's +0x24) has bit 23. "Stands on" is the actor of his ground (his +0x604's
   +0x338); with neither an actor there nor of the shape, 0 equals 0, so a wall with that mark doesn't count either.
2. **Behind him doesn't count**, in the states CutRF, SwordBrace, SwordWalk and SwordCompete (0x2A to 0x2D): the way from him to the place
   touched against the way he looks, flat; below 0 is behind. Just beside him, at his own place, or a number that is none: it counts. In the
   spins it counts all round.
3. **The surface is noted** in his +0x393, for his sounds.
4. **The actor whose shape it is rings** (below), unless the surface is 0 or 4.
5. **By his state.** In a swing (0x2A) the action's +0x156 becomes whether bit 0 of the mark is clear. With the sword held (0x2B, 0x2C) the same,
   and unless bit 2 of the mark is set he is stopped: SwordCompete (0x2D) is asked for, and with bit 0 clear both effects of the held sword (+0x19C,
   +0x1A4) are told to end, their emitters fading. In any other state nothing more.

It then answers that it counts. The original also looks up the actor and its class first and uses neither.

**The ring** (`0x0014FF9C`, `0x0014E9A0`): not with bit 4 of the mark, nor with no actor of that number, so a wall that is no one's makes no sound
here. The actor is the one that answers, once in 22 of its own frames (its +0x395, counted down by `0x0014E138`):

| the surface | the sound, at the place touched | light |
|---|---|---|
| 5, 7, 9 | SE_OBJ_REFLECT_SWORD | "rebound_swordA" or "rebound_swordB", by the sword |
| 3 | SE_OBJ_REFLECT_SWORD_WOOD | none |
| others | none | none |

The sword is told by bits 26 and 27 of the target's word at +0x38: 0 is A, 1 is B, 2 and 3 give no light. Last, on every surface, the effect
"ReactInvalid" there, one of the common ones with the surface as its ground (docs/effects.md).

**Tests**: `sword_hit` (`tests/differential/test_sword_hit.py`) tells both sides' action of touches on every kind of surface, with each bit of the
mark, in each state, before, behind and beside him, with numbers that are none, and lets a ball ask the target itself. It compares his bytes, the
action's fields, the sound's calls, the light with its copy, and the effects started and ended. The original's action is made by its own constructor.

**Not checked**: which swords the four values stand for; what sets the bits of the mark in the game's data.

### Small things his states ask for (ALBW-517)

What each does that its name doesn't say:

- **His voice** (`0x004EAF8C`): a sound NAME whose NAME_1 is in the archive has three versions, one after another, and is said in one of them by chance, never the one before (the sound system's +0x6C, his steps' being +0x70). One
  without is said as it is. Either follows him (`0x0014E500`). The names are cut at 31 letters.
- **His steps with something in hand** (`0x002D56A8`): his feet go where the stick points, a twentieth of its way times the scale a step, and his body stays as it faced. Within an eighth of a turn of straight ahead or straight back they are
  motion 0xD, else 0xE, sideways.
- **The music as he goes through a crack** (`0x002964B8`), n frames after it began: its pitch is 1 + w sin(a), with w = n² / 100,000 (4 at most) and a = n² x 250,000 of the 2^32 parts of a turn, so it swings faster and wider all the time;
  below its own it is 1 - (w sin²(a)) / 2, and always from 0.5 to 4. From frame 120 on it grows quiet, a 200th a frame. The music of the machines' list 3 only has the pitch.
- **The sounds stopped as the world scrolls** (`0x002DEFD8`): over 30 frames, all of those the pool's second list holds but the ones of the sound players 2, 3, 5, 6, 7 and 10.
- **A picture filter that waits** (`0x002706E0`, the holder's +0x20) becomes the one that shows (+0x1C). Its color comes in over the frames given, 30 for a number below 0, but not under the holder's own filter while that covers the screen.
- **One track of an animation** (`0x00568068`) is read with no slots, so nothing is kept from one frame to the next: the slit's own path (`0x0013346C`).

### The sword

Kind 2 (`src/game/player/action_sword.cpp`), 7,656 bytes with what it asks for besides. Its button is held or pressed as the pad's bit 1 says. How good his sword is goes
from 0 to 3 here (`0x00537B48`), for the levels 2 to 5 of the item 0, and is 4 for any other.

| state | what he does | ends |
|---|---|---|
| 0x2A, CutRF | a swing: his motion's 12 frames | as the motion is over, or two frames before it with the stick pushed; then SwordBrace with the button held, else standing or walking. The button pressed again starts the next from any frame past the first |
| 0x2B, SwordBrace | draws the sword back, 8 frames | in SwordWalk |
| 0x2C, SwordWalk | holds it before him and walks, turned to the nearest eighth of a turn | as the button is let go of: a spin when it was held for 45 frames, else standing or walking |
| 0x2D, SwordCompete | what he holds has met something | with its motion, in SwordWalk; or in a swing, the button pressed |
| 0x2E, SwordRolling | a spin, 49 frames | as a swing does, from 24 frames before its end |
| 0x2F, SwordSpecialRolling | the great spin, 66 frames, when his things' +0x4E4 is 3 | the same, from 34 frames before its end |
| 0x30, SwordDrinkPurple | drinks the purple potion; at frame 45 its blast goes off | with its motion |

- **What it cuts with** is a cylinder, put anew at each step it cuts: for a swing and for the sword held, a little before his hand toward the sword's point (0.4 ahead with a sword that is 1 to 3 good, 0.275 with any other) and a quarter lower; for a
  spin round the sword's point, 3 wide; for the great spin round himself, and it grows from step to step. A swing cuts from its first frame to 65 hundredths of it and 12 frames on, a spin from a tenth to seven tenths and 6 frames on.
- **How hard it hits** is 4 times one more than how good the sword is. A spin hits twice as hard, the great spin four times; in rooms of the kinds 7 and 0x25 everything hits half as hard.
- **At a wall** the sword shrinks: a line is drawn 1 ahead of his head, and while something hard stands there the model's scale goes, three tenths of the way a step, toward three tenths of its own. What it cuts with and the effect of the
  swing shrink with it. The kinds of ground 0x11 and 0x13 don't count, nor what has bit 7 of the answer's +0x24.
- **The beam** (`0x001DB784`) is asked for in a swing's first frame while his hearts are full: an actor of the kind 0x34, told how good the sword is, when that is not 0 and 31 steps are gone since the last.
- **The blast** (`0x004CD1D8`) tells every enemy how strong it is and how far it reaches (40), and what they do about it is theirs (`0x004FAF00`, not ported). It is four times what a swing of his sword is, the item's level taken from 2 to 5;
  half in those two kinds of room. Another caller, `0x00397D48`, gives it a strength and someone it is of: then Link within 40 of that one is hurt (`0x002920E8`), but while he is flat, or in a state nothing hurts him in. The great
  spin is such a state for anything else, and not for this.
- **What others do to him while it is out**, not ported: an enemy can push him back for 20 steps (`0x0031EDC4`, 512 bytes, through `0x002917AC` and `0x002917DC`; asked at 46 places). It gives him a speed (+0x180), and lets him fall
  from an edge until the action is over (+0x155); in a spin he goes on turning if it says so (+0x158). `0x0031EFC4` (44, through `0x00291918`) asks for SwordCompete while the sword is held, and `0x0031EFF0` (16, through `0x00291F28`) sets
  +0x157, which no state reads. The states here do all of their own part of it.

How it was compared: `link_sword` runs each state from its start to its end on Link's own machine, in his house, with his effects made from a made-up file that has their names; `link_sword_blast` and `link_sword_told` run the blast. `link_sword_shown`, `link_sword_tilted` and, in the water, `link_swim_left` look at what those leave out: where a running effect is and whether it is ending, how he leans when the picture is tilted, and which face he shows. Not
checked: how it looks and sounds.

### Swimming

Kind 8 (`src/game/player/action_swim.cpp`), 2,508 bytes, and the ball that looks for an edge (`0x00377288`, 116). Walking into deep water asks for SwimWait when he has the flippers, and for DamageDrown without them
(`0x002D55E8`). "Deep water" here is ground with 0x80 in the flags at his +0x604's +0x328 and the kind 0xC at +0x33C.

| state | what he does | ends |
|---|---|---|
| 0x3F, SwimWait | floats, or goes as the stick says, 0.075 a step at most; the faster he goes, the faster he paddles | a stroke with the pad's bit 1 (value 2), a dive with bit 0 (value 1); on ground that is no deep water, after 15 frames, standing or walking |
| 0x40, SwimAccel | a stroke: for 15 steps 0.0125 is added to his speed the way he faces; only then does the stick turn him again | in SwimWait from frame 29 on; a dive at any time |
| 0x41, SwimLand | out of the water: turned to the floor he leaves by, up for 11 frames, up and forward for 10 more | from frame 21 on, once he stands: standing or walking, or SwimWait when it is deep water again |
| 0x42, SwimDive | under the water, steered as before for its first 200 frames | with its motion, in SwimWait; out of deep water at once |
| 0x43, SwimFlowing | a current has him: he is turned the way it goes (+0x51C), a fiftieth of what is left a step | 6 steps after the last in which one had him (+0x529) |

- **Out of the water.** A ball 0.4 wide is sent half a unit ahead of him, and from there a tenth down. Where water meets a floor he can climb onto, the wall between them is marked: ground 0x13 ("Jump"), kind 2. In SwimWait the stick must be
  pushed further than 0.8, and the ball must meet something for ten steps: such a wall in the first, anything in the others (+0x70 counts, and is not set back by a step that meets nothing). A stroke's first 5 frames take him out at once.
  Unlike the ball of a leap ("Off a ledge") this one passes over a marked wall that faces the way he goes.
- **After a dash** (from DashShot, 0x45) a stroke pushes him 1.4 times as hard, and the stick does not turn him in it at all.
- **The current** (`0x002915C0`, 264 bytes, not ported) is one thing's doing (`0x001C9098`, 1,284, at `0x001C9584`; what it is, not looked at). It asks for SwimFlowing in most states, but not in a dive nor without hearts, and gives him the
  way it goes at every step from then on.

How it was compared: `link_swim` has him walk into the pool of the water dungeon's first room, swim, dive and leave it on both sides, and runs each state's frame alone with every number it looks at put: also against the room's walls, which are no way out, and at a ledge of
the field before Link's house, marked as the walls round the water are but of kind 4. Not checked: how it looks and sounds.

### What stands elsewhere

| where | bytes | fns | seen | what | functions |
|---|---|---|---|---|---|
| C3 | 7,468 | 3 | 0 | faces near a point | 0042E990, 0043081C, 004317D4 |
| C4 | 4,872 | 1 | 0 | faces near a box | 0042EFB0 |
| C5 | 76 | 1 | 76 | a line against faces | 0068B2DC |
| C6 | 3,676 | 6 | 1,060 | the line, and lines against plain shapes | 0042BD5C, 0042D8F4, 0042DA98, 004363B4, 004A8030, 004A97F8 |
| C8 | 5,696 | 7 | 0 | a ball against plain shapes | 0042A260, 0042AD18, 0042B5DC, 0042B9C8, 0042C2DC, 0042D668, 0042DD38 |
| C9 | 3,152 | 3 | 3,152 | the moved ball; `0x004A7620` is ported (docs/collision.md, "A ball") | 00432F74, 004A7620, 004A8930 |
| C10 | 6,992 | 11 | 0 | the other pairs | 0042A9F0, 0042ADDC, 0042B128, 0042B834, 0042BB2C, 0042C7B8, 0042CBE4, 0042D064, 0042D784, 0042E170, 0042E2E8 |
| C12 | 3,420 | 10 | 1,236 | faces one by one | 0042E7F4, 0042E8C8, 004342CC, 00434418, 004A8334, 004A8564, 004A9178, 004AAD4C, 004ED9F4, 005706B0 |
| C13, ported | 2,884 | 2 | 1,028 | the walls round someone flat | 001E9098, 004AAF44 |
| C14 | 2,636 | 4 | 0 | corners joined | 0042D5B0, 004324A4, 0043285C, 00432DF0 |
| H3 | 708 | 3 | 708 | what his step keeps from one step to the next | 003402A8, 00341328, 0038AF14 |
| H8 | 4,360 | 31 | 4,088 | ported: all of `0x001DC9C8` | 00151148, 00151150, 001512B4, 00169A40, 001DC9C8, 001DD530, 00270878, 0028C010, 0028C02C, 0028C40C, 0028C45C, 0028C4CC, 0028F968, 0028FE4C, 002C34A4, 002D16D0, 002D16D8, 002D4188, 00300218, 004CE9C4, 004CEA18, 00521380, 0052EE94, 00537C3C, 0053F418, 0053F5E0, 0053F768, 0053F9C8, 00540230, 0055B350, 0055B76C |
| H9 | 328 | 2 | 328 | a line round him; the painting | 0052E454, 0053F758 |
| H10 | 772 | 3 | 0 | ported: a sound started at an actor | 0014E670, 00150A84, 0019A014 |
| H11 | 340 | 1 | 0 | does he fit there | 003418E0 |
| K7 (ported) | 104 | 1 | 0 | an effect's link | 00110848 |
| K15 | 2,172 | 8 | 0 | a sound's link | 0014F0F8, 0019A020, 0019A6DC, 001DF624, 001E02B4, 00527794, 00569834, 005881C8 |
| W16 | 132 | 1 | 0 | the painting's file | 002FF74C |
| upstream's matched code | 676 | 10 | 192 | built as it is; nothing to do | 001151CC, 001151EC, 001FE4C0, 001FE514, 0028C920, 002FF73C, 00436384, 0053F7B8, 00552FC0, 0068906C |
| **all** | **50,464** | **108** | | | |

209,588 + 49,788 + 676 = 260,052 bytes; 97 + 98 + 10 = 205 functions. K7, K15, C11, H9 and H11 are also met by his state machine as he walks (`0x0010F958`, `0x00110DF0`, `0x00111008`, `0x0010F9AC`, `0x004A9640`, `0x0028FE68`, `0x0052EE58`, `0x005467C0`,
`0x00377308`). They are theirs, and not counted here.

### How it was measured

**Counted**: a script follows direct branches and run-ons from `0x001DE420` through every function without a full row in docs/ported.tsv, reading the instructions from each function's start so that data between them isn't taken for calls. It stops at ported ones. It
gives the 260,052 the older count had. Another assigns each function to one story or to the page that has it, and fails if one is missing or named twice.

**Seen**: the original made a Link as the test `link_made` has him made. `0x001DE420` was then called for 48 steps: standing, walking, turning, stopping, standing, and with no ground. The floor was given by hand each time his main ball was moved; the camera, the
events' object, the effects and the rooms' lists of actors were empty stand-ins; his 25 things had no models; one sound call was answered. There was no wall and no file of faces.
So the listeners, and all that a face leads to, were read only.

### Not checked

- The game itself. That he stands and walks here is in a made-up empty place.
- That nothing reads what is not written of a wall while flag 0xFA is off was read in the code, not seen in play.
- What `0x001EA96C` and its helpers do inside: their shape and calls were read, not their arithmetic. How near a wall has to be for it to go on.
- Which of the listeners' tables serves which ball or line: read from their code, not from the constructor.
- Which places of the game row 18's rooms are, and the states' numbers in `0x00341D28` and `0x0053F608` by name.
- What his states ask for beyond kind 0's standing and walking. Turning on the spot, being pushed, and standing on something that moves weren't tried.

### The functions of his frame

"Seen": S standing, W walking or turning or stopping, F falling, - never. "From" is one place that calls it.

| story | address | bytes | seen | from |
|---|---|---|---|---|
| L1, ported | 001DCE44 | 228 | - | `0x001DE420` |
| L1, ported | 001DCF58 | 360 | SWF | `0x001DE420` |
| L1, ported | 001DD1D8 | 348 | SWF | `0x001DE420` |
| L1, ported | 001DDAF0 | 72 | SWF | `0x002D4460` |
| L1, ported | 001DE420 | 1336 | SWF | his table, +0x1C |
| L1, ported | 002D12F8 | 80 | SWF | `0x001DE420` |
| L1, ported | 002D3CD4 | 888 | SWF | `0x001DE420` |
| L1, ported | 002D4460 | 252 | SWF | `0x001DE420` |
| L1, ported | 0031E324 | 440 | SWF | `0x001DE420` |
| L1, ported | 003426E4 | 128 | SWF | `0x001DE420` |
| L1, ported | 0052E620 | 440 | SWF | `0x001DCE44` |
| L1, ported | 0053F4BC | 60 | SWF | `0x001DE420` |
| L1, ported | 0053F910 | 32 | SWF | `0x001DE420` |
| L1, ported | 0053F98C | 12 | - | `0x001DCE44` |
| L1, ported | 0053F998 | 32 | SWF | `0x001DE420` |
| L1, ported | 00540048 | 60 | SWF | `0x001DE420` |
| L1, ported | 0054D04C | 188 | SWF | `0x0031E324` |
| L1, ported | 00587B50 | 44 | - | `0x001DE420` |
| L2, ported | 001DDB70 | 340 | SWF | `0x00342C24` |
| L2, ported | 001DE0E8 | 64 | SWF | `0x00342C24` |
| L2, ported | 0028C3E8 | 36 | SWF | `0x001DC804` |
| L2, ported | 002D2A74 | 120 | SW | `0x00341C30` |
| L2, ported | 002D3428 | 140 | - | `0x002D18BC` |
| L2, ported | 002D41B0 | 36 | SWF | `0x001DC804` |
| L2, ported | 00342C24 | 5556 | SWF | `0x001DE420` |
| L2, ported | 0035227C | 32 | SWF | `0x00342C24` |
| L2, ported | 004D0194 | 76 | SWF | `0x0028C3E8` |
| L2, ported | 004D0268 | 72 | SWF | `0x0028C3E8` |
| L2, ported | 0053ECEC | 12 | SW | `0x00342C24` |
| L2, ported | 0053F608 | 208 | SWF | `0x00342C24` |
| L2, ported | 0053F72C | 44 | SWF | `0x00342C24` |
| L2, ported | 0053FB04 | 32 | SWF | `0x00342C24` |
| L2, ported | 00540084 | 64 | - | `0x00342C24` |
| L3, ported | 00145B68 | 384 | - | `0x0052EA80` |
| L3, ported | 00340470 | 360 | - | `0x003427F8` |
| L3 + | 003417D0 | 8 | - | table `0x006A3208` |
| L3, ported | 003417D8 | 224 | - | table `0x006E2FFC` |
| L3, ported | 00341D28 | 2204 | SWF | `0x0034097C` |
| L3, ported | 00342764 | 60 | - | table `0x006E2FFC` |
| L3, ported | 003427F0 | 8 | - | table `0x006E3018` |
| L3, ported | 003427F8 | 1068 | - | table `0x006E2FFC` |
| L3, ported | 0052EA80 | 192 | - | `0x003427F8` |
| L3, ported | 0052EB7C | 28 | - | `0x00341D28` |
| L3, ported | 0053F6D8 | 84 | - | `0x00341D28` |
| L3, ported | 0053FD00 | 36 | SWF | `0x00341D28` |
| L4, ported | 0034097C | 2180 | SWF | `0x00342C24` |
| L4, ported | 00341A34 | 508 | - | `0x0034097C` |
| L4, ported | 0038ADC0 | 340 | - | `0x003427F8` |
| L4, ported | 0053FC7C | 132 | W | `0x0034097C` |
| L4, ported | 0053FF58 | 180 | SW | `0x0034097C` |
| L4, ported | 00556F8C | 24 | - | `0x0053FF58` |
| L5 +, ported | 001DCD60 | 60 | SWF | `0x00349214` |
| L5 +, ported | 0028D7A4 | 16 | W | `0x002D5350` |
| L5 +, ported | 0028F1FC | 28 | W | `0x002D5350` |
| L5 +, ported | 002900EC | 228 | W | `0x002D5ADC` |
| L5 +, ported | 002D5350 | 628 | W | `0x00349214` |
| L5 +, ported | 002D55E8 | 192 | SWF | `0x00349214` |
| L5 +, ported | 002D57FC | 568 | W | `0x002D5350` |
| L5 +, ported | 002D5A38 | 120 | SWF | `0x00349214` |
| L5 +, ported | 002D5AB0 | 40 | SWF | `0x00349214` |
| L5 +, ported | 00352198 | 16 | - | `0x002D55E8` |
| L5 +, ported | 003617B0 | 352 | SWF | `0x002927A0` |
| L5 +, ported | 00361910 | 228 | SWF | `0x002927A0` |
| L5 +, ported | 004EB78C | 284 | W | `0x002D57FC` |
| L5 +, ported | 004EBC10 | 252 | - | `0x004EB78C` |
| L5 +, ported | 005299E4 | 228 | - | `0x005530A4` |
| L5 +, ported | 0052E58C | 88 | SWF | `0x00361910` |
| L5 +, ported | 0053EE40 | 172 | W | `0x002D57FC` |
| L5 +, ported | 0053F5F4 | 20 | - | `0x0052E58C` |
| L5 +, ported | 005466E8 | 72 | SWF | `0x00349214` |
| L5 +, ported | 0054682C | 100 | - | `0x0055365C` |
| L5 +, ported | 00552FDC | 124 | SWF | `0x001DCD60` |
| L5 +, ported | 005530A4 | 340 | SWF | `0x002927A0` |
| L5 +, ported | 005531F8 | 116 | - | `0x001DCD60` |
| L5 +, ported | 0055365C | 196 | SWF | table `0x006E30BC` |
| L5 +, ported | 005569EC | 12 | - | `0x004EBC10` |
| L5 +, ported | 00589A74 | 24 | - | `0x005299E4` |
| L5 +, ported | 00688F58 | 204 | - | `0x004EB78C` |
| L6, ported | 00100974 | 8 | - | `0x00601AA0` |
| L6, ported | 003405D8 | 224 | - | `0x00341458` |
| L6, ported | 00341458 | 888 | W | `0x00342C24` |
| L6, the platform's | 004102BC | 68 | - | `0x004EAA74` |
| L6, the platform's | 00412A3C | 376 | - | `0x004102BC` |
| L6, the platform's | 00412BB4 | 88 | - | `0x004102BC` |
| L6, the platform's | 00412C68 | 36 | - | `0x004102BC` |
| L6, the platform's | 00412C8C | 188 | - | `0x00412A3C` |
| L6, the platform's | 00412D94 | 152 | - | `0x00412A3C` |
| L6, the platform's | 00412FD4 | 88 | - | `0x00412BB4` |
| L6, ported | 004D8650 | 716 | - | `0x004D891C` |
| L6, ported | 004D891C | 156 | - | `0x001DD1D8` |
| L6, ported | 004D89B8 | 208 | - | `0x004D891C` |
| L6, ported | 004EAA74 | 24 | SWF | `0x00342C24` |
| L6, ported | 00590570 | 300 | - | `0x004D8650` |
| L6, ported | 00601AA0 | 80 | - | `0x00590570` |
| L8 | 00168D60 | 160 | - | `0x002D2648` |
| L8, ported | 001E05E8 | 64 | - | `0x0025B824` |
| L8 | 001E44C4 | 284 | - | `0x00342C24` |
| L8, ported | 0025B7D8 | 56 | - | `0x004EA868` |
| L8, ported | 0025B824 | 20 | - | `0x004EA868` |
| L8 | 002C1540 | 140 | - | `0x002D3194` |
| L8 | 002C15CC | 140 | - | `0x002D3194` |
| L8 | 002D1724 | 56 | - | `0x00341C30` |
| L8 | 002D18BC | 764 | - | `0x00342C24` |
| L8 | 002D2648 | 648 | - | `0x002D3194` |
| L8 | 002D28D0 | 420 | - | `0x002D3194` |
| L8 | 002D2AEC | 404 | - | `0x002D2648` |
| L8 | 002D2C80 | 960 | - | `0x002D3194` |
| L8 | 002D3194 | 660 | - | `0x00342C24` |
| L8 | 003408B4 | 200 | - | `0x00342C24` |
| L8 | 00341C30 | 248 | - | `0x00342C24` |
| L8, ported | 0048BD10 | 20 | - | `0x001E05E8` |
| L8, ported | 004EA868 | 380 | - | `0x004EB78C` |
| L8 | 004EBD0C | 420 | - | `0x002D2AEC` |
| L8 | 00520F54 | 80 | - | `0x001E44C4` |
| L9 + | 001DB544 | 112 | - | his table |
| L9 + | 001DC804 | 64 | - | his table |
| L9 + | 001DD334 | 24 | - | his table |
| L9 + | 00290EA8 | 1528 | - | `0x001DD334` |
| L9 + | 0029218C | 496 | - | `0x00290EA8` |
| L9 + | 00293388 | 36 | - | `0x001DB544` |
| L9 + | 005416A0 | 740 | - | `0x00290EA8` |
| L9 + | 00588C14 | 40 | - | `0x005416A0` |
| L10, ported | 00115B68 | 172 | - | `0x00650A24` |
| L10 | 001EA738 | 564 | - | `0x00649E18` |
| L10, ported | 001FE680 | 72 | - | `0x001E9098` |
| L10 | 004A17A4 | 64 | - | `0x001EA96C` |
| L10 | 004A17E4 | 68 | - | `0x001EA96C` |
| L10 | 0063ADF4 | 180 | - | `0x0064CB28` |
| L10 | 00650A24 | 6352 | - | `0x001EA96C` |
| L10 | 00688AB0 | 124 | - | `0x00649E18` |
| L11 | 00649E18 | 5768 | - | `0x001E9098` |
| L11 | 0064B4A0 | 5768 | - | `0x001E9098` |
| L12 | 0064CB28 | 7884 | - | `0x001EA96C` |
| L12 | 0064E9F4 | 8240 | - | `0x001EA96C` |
| L13 | 002C1658 | 200 | - | `0x001EA96C` |
| L13 | 002C1720 | 52 | - | `0x001EA96C` |
| L13 | 00570D00 | 4788 | - | `0x001EA96C` |
| L14 | 0063AEA8 | 30692 | - | `0x001EA96C` |
| L14 | 0064268C | 30604 | - | `0x001EA96C` |
| L7, L15 | 001EA96C | 80724 | SW | `0x00342C24` |
