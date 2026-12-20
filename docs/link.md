# Link

Link's code: the Player object (made by 0x001DEA54, 0x748 bytes) and what hangs off it. This page holds the harness
that every Link story tests with, then the parts ported so far.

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
    set Player m3D4 f:2.25           @NAME or @NAME.I for a pointer to a block, or 0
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
| `Player` | the Player itself. Fields so far: `m3D4` (a float, a height), `m3E8` (an angle), `model` (+0x600), `m614` |
| `PlayerState` | the Player's object at +0x40C, every effect slot's owner. `m28` is the value 0x00537B48 maps from 2..5 to 0..3 (else 4); `m2C` picks the +0x658 slot's set |
| `Player614` | the object at Player +0x614 (`m9C`) |
| `Model` | Link's model, opaque: only passed on to stubs |
| `Mtx34`, `Word` | a 3x4 matrix; a single word |

A story adds its own types and fields as it needs them, on both sides.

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

## The effect slots (ALBW-214)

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

The eleven slots at +0x630 to +0x658, by vtable:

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

The Player constructor gives two of them starting values: -1 at the arrow's +0x20 and at the hookshot's +0x1C. It also
gives the arrow slot the bow slot, but only when that slot's type check passes for 0x006E495C. The harness's `slot`
command does the same.

The tests are `link_slots_joint`, `link_slots_levels`, `link_slots_arrow`, `link_slots_anim`, `link_slots_hook` and
`link_slots_two_sets`.
