# Native objects: how the game's classes are written for the PC

The owner chose native objects on 2026-12-16 (Dispatch decision #847, answering #692; `docs/64bit.md` has the options that were
weighed). The game becomes natural C++ for each platform, not laid out like the 3DS's memory. The original's behavior stays the
spec, its memory limits included. The port is also written to outlive today's machines (#848, "Built to last" below). This
page is the rules every port follows from now on. They were proven on a small real slice of the game, the demo system's
command queue ("The prototype").

In short:

- A game class is a C++ class. It has named members, each with its 3DS offset in a comment, and C++ virtual functions in the
  original's slot order. It declares only the members ported code uses.
- Pointers are real pointers. An address the game kept in a plain word becomes a pointer type.
- Allocations are charged at the original's 3DS size, against the original heap's capacity, by the original heap's own
  algorithm. The memory itself comes from the host. Arrays and pools keep the original's counts.
- Tables of code addresses (vtables, handler tables) become native C++. Numbers and other data stay in the player's
  `code.bin` and are read from it at run time.
- Every class has a hand-written converter between its 3DS layout and its native object. The differential tests run the
  original on 3DS-layout objects in Unicorn and ours on native ones, and compare every byte.
- Upstream's matched code is the reference for what each function does. The code that reaches objects is rewritten by hand
  (#837); the code that doesn't stays as it is.

## Classes

### Where a class comes from

The binary has no C++ run-time type information: no typeinfo objects and no mangled names. Its read-only data holds only
3,450 printable strings (counted in `code.bin` from 0x693000), and few are class names (`sead::MainThread`, `MsgMgr::Boot`).
A class is put together from:

- **Its vtable.** Each vtable in the read-only data is two zero words, then the slots: the code addresses of its virtual
  functions. A constructor stores the vtable's address at +0 of the object. 1,376 vtable addresses are stored that way by
  some function. They were found by decoding every function (literal-pool loads of a read-only word that has two zero
  words before it and a function start at it, stored at offset 0). A derived class's constructor stores its base's vtable
  first, then its own, so the order of stores gives the hierarchy. Some vtables have zero words between slots (sead's
  `ExpHeap`, 0x006F7584, at +0x04 to +0x0C); what they stand for is not checked.
- **sead's own type information.** sead classes declare `SEAD_RTTI`. Each such class has a `checkDerivedRuntimeTypeInfo`
  virtual (for example 0x0057E708) whose code compares against the static type objects of the class and of each of its
  ancestors, so it also gives the hierarchy. Ours keeps the hierarchy the original's and asks C++'s `dynamic_cast` at
  the call site; the check gets no function of its own (0x00543D14, type 2's model instances: docs/bch.md, "Type 2").
- **The allocation.** `mov r0, #size; bl operator new` gives the 3DS size (`0x004B4914`: `mov r0, #0xC`).
- **Upstream's sources.** Their names, and their padded structs as evidence of offsets and types. They are never copied as
  a layout: they are byte offsets on the 3DS.
- **Debug strings.** Heap names, for example ("DemoCommandHeap", 0x004B0A0C).

`tools/field_atlas.py` (ALBW-109) gathers this evidence per class: fields from every padded struct and every machine-code
access, grouped by vtable and constructor. It presents evidence and never writes game code (#837).

### Naming

- **A name the game or sead gives is used as it is:** `sead::PtrArrayImpl`, `sead::HeapMgr`, `insert`.
- **Otherwise, a name from evidence, said in a comment.** For example, `Demo` is named after its heaps ("DemoCommandHeap",
  "DemoWaitCommandHeap"). `DemoCommandType34` is named after the type number the game stores in it (+0x08).
- **A member nothing names yet is `m` plus its 3DS offset** (`m23F8`), as upstream's sources do. It is renamed once its
  meaning is known. A name carries no layout, so renaming is free.
- **No name is a guess written as fact.** A name that only describes what the ported code does says so in its comment.

### Members

- Each member has a name and a type from the code that uses it, and its 3DS offset in a comment (`float time; // +0x04`).
- A class declares only the members ported code uses, and gains the others as more of its functions are ported.
- There are no padding arrays and no checks of `sizeof` against the 3DS size. The native layout is the compiler's.
- The 3DS size is a separate constant, `k3dsSize`, for the heap charge (below).
- Integer members have the width and signedness of the game's own arithmetic on them: `int32_t ptrNum` (compared signed),
  `uint8_t m2403` (`strb`). Floats are `float` (see "Built to last").

### Functions

- **A function whose first argument is `this` becomes a member function**, with its address in a comment:
  `// 0x004B086C`. A function that reached an object only by offsets becomes a member of that object's class.
- **A function that never reads its `this` becomes `static`.** `sead::HeapMgr::setCurrentHeap_` (0x0010983C) is called with
  the HeapMgr instance in r0 and never reads it, so a null instance works on the 3DS. Calling a member function on null is
  undefined in C++, so it is static.
- **A function the compiler inlined everywhere** has no address of its own. It is written once as an inline member of its
  class: `PtrArrayImpl::popBack`, inlined in 0x004B086C.

### Virtual functions

- Virtual functions are C++ virtuals, declared in the original's slot order. Each carries its slot offset in a comment, and
  the class comment gives its vtable address: `virtual void run(Demo&) = 0; // slot 0 (+0x00)` under
  `DemoCommandType34 (vtable 0x006E8AFC)`.
- The compiler builds the native vtables. Nothing reads or compares a vtable word: code that did so on the 3DS (a check of
  an object's class by its vtable address) becomes a virtual function or sead's type check.
- A class gets a virtual destructor only when the original's vtable has one. The demo commands' vtables have a single slot,
  their `run`. They are never deleted one by one: their heap is freed as a whole.

## Pointers and handles

- **Pointers are real host pointers**, for members, globals, parameters and locals alike.
- **A word that held an address becomes a pointer type.** This covers the casts class (932 functions, 113.9 KB,
  `docs/64bit.md`) and the 219 stores of a global's address into memory (`docs/64bit-evidence.md`, section 1).
- **A global holding a pointer becomes a typed pointer** with its address in a comment, usually a static member of its
  class: `Demo* Demo::sInstance; // 0x0070A210`. Scalar globals stay plain C globals in `src/game/globals` (#846).
- **A 3DS address that came from the allocator's bookkeeping never becomes a host pointer** ("Memory").

Arithmetic on addresses is a case to handle wherever it appears. The kinds seen so far:

| Kind | Example (address) | Native form |
|---|---|---|
| An intrusive list node to its object, by subtracting the node's offset (sead `OffsetList`, `TList`) | `subs r4, r0, #4` in 0x005036A0; the heap tree's lists in 0x0010EF18 (offset at +0x34) | sead's list templates with a pointer back to the object, or the node as a member found by name; the order of the walk kept |
| A range test: is this pointer inside that block? | `Heap::isInclude` (ExpHeap slot +0x40, 0x0058073C), `findContainHeap` (0x0010EF18) | the owner a block records (`sead::Heap::owner`), or the range test run on 3DS addresses in the allocator's bookkeeping |
| An array index from a pointer difference divided by the 3DS element size | not counted | typed pointer subtraction (the native element size differs) |
| An address aligned by masking (`p & ~3`) | heap internals (not counted) | done on the 3DS addresses inside the allocator; host pointers are aligned by the host |
| An index that wraps back into the object through 32-bit address arithmetic | 20 functions with the note `free*: wraps` (`docs/upstream-linked.md`) | each read with its intent; a FIX marker where the wrap is a bug |
| A fixed 3DS address used as a number | 0x08040000 for "RootHeapMemory", VRAM and the shared pages (`docs/64bit.md`) | the platform layer's own objects |
| A local's address stored in memory | 155 casts in 91 files, 1 stored into memory (0x004A693C) | a pointer to the local; checked that it does not outlive the frame |
| String literals stored as addresses | 37 casts, 18 stored into memory (sound effect names) | `const char*` to the literal |

Sorting, hashing or comparing objects by their address would order things differently on the PC. Whether the game does
any of this is not checked. A port that finds it writes it down here.

## Memory

### The heap model

The game allocates from sead heaps: `operator new` takes the current heap of the calling thread and calls slot +0x18 of
its vtable, `tryAlloc(size, alignment)`. There are five entry points: 0x0010BAB4 `operator new(u32)` (1,653 call sites),
0x0010BA78 `new[]` (770), 0x0010CF28 `operator new(u32, Heap*, s32)` (135), 0x0010CEE0 `new[]` of the same (600), and
0x0058FAAC `operator new(u32, s32)` (14), counted from `bl` instructions. Each returns null when the heap has no room, and
the callers test for it. Our objects are bigger than the 3DS's, so the native heap keeps two things apart:

- **The charge.** Each allocation is charged at its 3DS size against the original heap's capacity, by the original heap's
  own algorithm (`sead::Heap::reserve`), which runs on 3DS addresses. So an allocation fails exactly when the original's
  would, and each block keeps the 3DS address the original would have given it. **These 3DS addresses are numbers inside
  the allocator's bookkeeping only. They never become host pointers, nothing dereferences them, and no pointer is made from
  them (#848).** Besides the allocator itself, only the tests and logs read them (`sead::Heap::address3ds`): the tests to
  pair a new native object with the original's, a log to name an object as the original would.
- **The memory.** It comes from the host, sized for the native object, with a small record before it: the heap that owns
  it, its place in the heap's list of blocks, its 3DS address, and the allocator's own record of it (on the 3DS, the
  block's header in the heap's memory). `free` gives one block back; `freeAll` gives them all
  back without running a destructor, as on the 3DS.

```cpp
// src/game/sead/heap.h
void* tryAlloc(uint32_t size, int32_t alignment, std::size_t host_size);   // slot +0x18: null when the original's was full
template <class T, class... Args> T* game_new(Args&&... args);             // T::k3dsSize charged; no constructor on null
```

Game code writes `game_new<DemoCommandType34>(time)` where the original wrote `new DemoCommandType34(time)`. The 3DS size is
`T::k3dsSize`, taken from the size the original's code passes to `operator new`. An array is charged its count times the
3DS element size. Nothing overloads the global `operator new`. The host's own allocations (ours, SDL's) are never charged.

- **The current heap** belongs to each thread: sead keeps it in the thread object (`sead::Thread` +0x68), found through a TLS
  slot (0x0010E294). Here it is a `thread_local` holding the current `sead::Thread`. `sead::ScopedCurrentHeapSetter`
  replaces the 3DS's pattern of setting a heap and putting the old one back (0x004B4914 keeps "no heap was set" as the value
  1 in a register; the native class keeps a flag).
- **Each heap keeps the original's size and place.** A heap made in a parent (0x0010B954) takes its 3DS address from the
  parent's allocator; a root heap (0x0010CC7C) is made at the address the start-up gives it. Where the game makes its
  heaps is listed under "sead::ExpHeap" below.
- **Arrays and pools keep the original's counts.** `sead::PtrArray` keeps the capacity the original gave it
  (`ptrNumMax`), and a fixed pool keeps its count as a constant traced to its address. A count that limits play (how many
  actors fit) is never raised, except as an upgrade.
- **Memory the original never wrote.** On the 3DS a fresh block holds whatever was there before. Here it holds whatever the
  host gives. A port that reads a member before the original's code writes it cannot match. When a test finds one, it is
  written up in `docs/discoveries.md` and the port handles it with a FIX marker.

### sead::ExpHeap

The game's heap (vtable 0x006F7584), decompiled by hand in `src/game/sead/exp_heap.cpp` (ALBW-110; upstream never matched
it). Each block has a 16-byte header before its data, which the original keeps in the heap's memory: its list links, the
data's size, and the padding before the data (the offset). Ours keeps the same header as a host record
(`sead::ExpHeapMemBlock`) with the header's 3DS address as a number. On the 3DS the heap object itself takes 0x98 bytes of
the heap's memory (its first bytes when the heap is laid out from its start, its last when from its end), and the first
free block is the rest less a header: 0xA8 bytes less than the heap.

- **The free list** is kept in address order, and a block freed next to a free neighbor is joined to it, header and all.
  **The used list** is in the order the blocks were given out (adjust sorts it by address).
- **tryAlloc** counts at least 4 bytes, rounded up to 4. The alignment times the heap's direction picks the end: positive,
  from the heap's start (the data at the lowest address that fits); negative, from its end (the highest). An alignment of 4
  or less asks for nothing more; a larger one leaves padding before the data, which the block's offset records (from the
  start) or which stays in the block given out (from the end). An alignment that isn't a power of 2 fails, and so does a
  size not below the heap's.
- **Which free block** (allocMode, +0x74): 0, the first that fits, from the end the allocation is made from; 1, the smallest
  that fits; 2, the largest; any other value, the first found.
- **What's left of a free block** becomes a free block of its own when there is room for a header and more (over 0x10
  bytes); otherwise it stays in the block given out.
- **A failure** is told to the heap manager's callback (HeapMgr +0x04, `sead::AllocFailedCallback`) with the sizes and
  alignments asked and counted. Whether the game ever sets one: not checked.
- **The heap's lock** is taken only when the heap was made with one (flag bit 0). It is recursive: freeAll holds it and makes
  the new free block, which takes it again. The host's list of blocks has a mutex of its own.
- **Quirks kept:** resizeFront shrinking a block by less than 0x10 moves the data's start but keeps its size, so the block
  runs into the next header; resizeBack to a larger size wraps the count of spare bytes and makes a free block past the
  block's end. The original then writes headers over its neighbors'; ours keeps its records apart, so the two part ways
  from there (the tests stop at that point). Whether the game resizes a block other than through adjust, which only shrinks
  by more than a header: not checked. getMaxAllocatableSize gives the largest suitable free block's size without taking the
  alignment's padding off. adjust of a heap laid out from its end gives nothing back when it has no used block, where one
  laid out from its start gives back its free end.
- **freeAll** destroys everything registered with the heap first (its disposers, below), then gives every block back. On a
  heap shrunk by adjust below 0xA8 bytes (only its own object left), the original writes the new free block's header past
  the heap's end, over memory it gave back to its parent; ours keeps its records apart, so the two part ways there (the
  tests leave that case out). Whether the game empties a heap it has shrunk: not checked.
- **Left out:** two walks of the lists whose output was stripped from the build (0x00580204, 0x005802E8), which free calls
  only for a block at address 0. They do nothing and are not ported.

### sead::FrameHeap

A heap that takes nothing back but all of it at once (vtable 0x006F7D40), decompiled by hand in
`src/game/sead/frame_heap.cpp` (ALBW-256). It has no headers: its object
(0x7C bytes, at the heap's start or end as an ExpHeap's) keeps the first free byte (+0x74) and the end of the free
bytes (+0x78), and a block is the bytes between them it was cut from. The game makes one in 15 places (`bl`s to
0x004A107C counted in code.bin), all but two laid out from the start; the color set's (0x001B8114) is made from the end,
and 0x004C4974 picks either.

- **create** (0x004A107C) is ExpHeap's in a parent: a block of the size rounded up to 4 (0: all the parent can give at
  an alignment of 4), at the parent's start or end as the direction says, under the heap tree's lock. Under 0x7C bytes,
  no heap. Its ends are then the whole block less its object.
- **tryAlloc** counts at least 4 bytes, rounded up to 4. The alignment times the direction picks the end: positive, the
  first free byte rounded up to the alignment; negative, the end less the size rounded down. A size that runs past either
  end or wraps past the top of the address space fails, and so does an alignment that isn't a power of 2; a failure is
  told to the heap manager's callback as ExpHeap's is. **Quirk kept:** an alignment of 0 counts as a power of 2, and its
  mask (-1) rounds every address down to 0, so the block given is address 0 (read as a failure) and the first free byte
  moves to the size asked, outside the heap. Whether the game asks for alignment 0: not checked.
- **free and the resizes** do nothing (free leaves the block, the resizes answer 0); isFreeable says no, so a heap made in a
  frame heap keeps its block when destroyed. **freeAll** destroys the heap's disposers and resets both ends.
- **adjust** gives back the far end when nothing was taken from it: from the start, the free bytes at the end
  (resizeBack to the first free byte); from the end, the free bytes at the start (resizeFront to what the end holds).
  **Quirk:** the latter asks the parent for a block of the heap's own size less the free bytes, while an ExpHeap parent's
  block can be up to 0x10 bytes longer than the heap (a remainder too small to split off stays in the block), and its
  resizeFront keeps the block's end: the parent's new header is then written over the frame heap's object (its vtable and
  heap word), and the same happens when the free bytes are fewer than a header. Ours keeps its records apart and goes on
  working; the tests leave those cases out. Whether the game adjusts a frame heap laid out from its end: not checked.
- **Folded:** the start, end and size getters (0x00580EBC, 0x00580EAC, 0x00580F44) are read as fields.

### sead::UnitHeap

A heap of blocks that are all one size (vtable 0x006F79B0), decompiled by hand in `src/game/sead/unit_heap.cpp`: the actors'
heaps are the units of three of them (docs/stages.md). Its object (0x8C bytes, at the heap's start) keeps the unit's size (+0x74), the
first unit (+0x78), the bytes of all units (+0x7C), the free bytes (+0x80) and the first free unit (+0x84), and on the 3DS each free unit
holds the next one's address in its first word. Ours keeps those addresses in a list of its own.

- **create** (0x004A0038) rounds the unit up to the alignment (at least 4) and asks the parent for as many as it is told and
  the object, with room for the alignment.
- **tryAlloc** gives the first free unit to anything that fits in one, whatever its size; more than a unit, or none free, is
  told to the heap manager's callback as ExpHeap's is. **free** puts the unit first, so the last one freed is given next.
- **adjust** and the resizes do nothing. **freeAll** destroys the heap's disposers and frees every unit.

### The heap tree

Every heap and every disposer belongs to a heap, and destroying a heap destroys what belongs to it, as sead does (ALBW-112,
decompiled by hand in `src/game/sead/disposer.cpp` and `heap.cpp`):

- **A disposer** (`sead::IDisposer`, vtable 0x006F7DF0, 0x10 bytes on the 3DS: the heap at +0x04, a list node at +0x08)
  joins a heap's list of disposers when it is made (0x0010DA7C, 0x0010DEF0) and leaves it when it is destroyed (0x004A1520,
  0x0049AFE4), marking itself destroyed (the heap word becomes 1) so a second destruction does nothing. Which heap it joins:
  the one it is given; with none, by option, the heap whose memory holds it (0 and 1, found through the heap manager,
  0x0010E2A4), the current heap (3) or none (2). The default constructor (0x0010CE7C) takes the heap holding it. Each native
  disposer carries the 3DS address its object would have had (`objectAddress3ds`), a number for the range test below only.
- **A heap is a disposer** of the heap it was made in (0x0010DF58, with option 1, so a root heap made inside a block of
  another heap belongs to that one), and so is its lock (sead::CriticalSection, 0x0010EEE8, at heap +0x54). The heap joins
  its parent's list of children (+0x28) and keeps a list of its own disposers (+0x40); both are taken under the heap's
  lock and the parent's, when they have one.
- **Destroying disposers** (0x0049B044, `dispose_`): every disposer of the heap, or those whose 3DS address lies in a
  range, is destroyed, front first, the walk starting over from the front after each, since a destructor can take others
  with it. freeAll (0x0049CB68) and a heap's destruction (0x0049B0E4) destroy them all.
- **Destroying a heap** (0x0049CAF8, `destroy`, under the tree's lock 0x0079E064): its destructor (0x0049CE64, 0x0049B194)
  destroys its disposers, leaves its parent's children, and then the heap gives its own block back to its parent. A heap
  with no parent was made at an address (a root): its host memory is freed instead.
- **findContainHeap** (0x0010EF18) walks down the children to the deepest heap whose memory holds an address, the heap's
  own object excluded; the heap manager's (0x0010E2A4) starts from the current heap, then the root heaps, then the
  independent ones, under the tree's lock. Here it runs on the 3DS addresses kept as numbers.
- **What is kept in a native destructor:** the original's destructors run through each class's vtable slot 0; ours are
  C++ virtual destructors in the same order. A disposer destroyed twice is undefined in C++, so the original's guard
  (0x004A1540) is kept but never taken.

### The root heap

The start-up makes the first heap from the memory the system leaves the game, traced from the machine code:

1. **main** (0x00100F68, called at 0x00100D14) takes the application's memory (0x00102290, the kernel's APPMEMALLOC at
   0x1FF80040) less what is already used (0x001022A0, svc GetResourceLimitCurrentValues) less 0x60000, rounded down to
   0x1000, and asks for that much device memory (0x00102304, svc ControlMemory, linear); its address and size are kept at
   0x00714A30.
2. **sead's start-up** (0x0010B480, through 0x0010CDB8) makes the arena from the device memory (0x0010E0B8, flag at
   0x007166B0) and the root heap "RootHeap" over the whole of it (`HeapMgr::initialize`, 0x0010D978 with a size, 0x0010D8FC
   with an arena), pushed into the manager's four root places (0x0079E048; when the create fails, a null is pushed). The
   manager (0x00715218) becomes the instance (0x00715210).
3. In the root: "sead::ThreadMgr" (size 0, all it can give, then adjusted), then "sead::SystemManagers" (the root's largest
   block), holding "sead::ResourceMgr" and "sead::FileDeviceMgr", each adjusted.
4. Back in main: "RootHeapMemory", a second root made at the address 0x08040000 with 0x20000 bytes (the regular heap that
   0x00100DA4 set at 0x08000000), then "Framework" (size 0) in the first root, and "GraphicSystem".

On an old 3DS in the game's memory mode (64 MB, exheader system mode 0), with the code, data, stack and regular heap
already taken (0x750000 bytes, worked out from the exheader), the root heap comes to 0x3850000 bytes (about 56 MB). That
figure and the device memory's address (0x14000000 on our side) are not checked against a console. Ours makes the root at
start with that size, for the accounting (#848): `nn::os` in `src/game/sdk/os_memory.cpp` answers the system calls with
these figures.

The tests (`tests/differential/test_exp_heap.py`, through `tests/objects/heap_run.py`) run long drawn sequences of
operations on the original's heaps in Unicorn and on ours, and compare the answer after each operation with every heap's
start, size, free and used lists, children, disposers, own heap, lock's heap and flags, the heap manager's root and
independent heaps and arena, and the tests' own disposers: `exp_heap_alloc_free` (70 sequences), `exp_heap_resize` (60),
`exp_heap_create` (80) and `exp_heap_tree` (111: heaps in heaps and in blocks of others, disposers made every way,
destroyed alone, by range, by freeAll and with their heap, findContainHeap with and without a thread and current heap, and
root heaps made by the manager past its four places). What each operation destroys is worked out on both sides by one rule,
and the original's objects must carry the destroyed mark exactly where it says.
The demo's `native_objects_demo_queue34` runs on real heaps too, the original's made by its own create, and compares their
headers byte for byte with the rest of its memory.

Where the game makes its heaps, read from the machine code before each call: "?" for a size or direction that isn't a
constant there (a size worked out by the code before it is given in words); size 0 is all the parent can give; a name
where the code loads one just before the call. Three are made at an address: the two "RootHeap"s of the heap manager and
main's "RootHeapMemory".

| Call | Made | Size | From | Name |
|---|---|---|---|---|
| 0x00100FCC | at 0x08040000 | 0x20000 | - | RootHeapMemory |
| 0x0010102C | in parent | 0x0 | start | Framework |
| 0x00101160 | in parent | 0x0 | start | GraphicSystem |
| 0x00104070 | in parent | ? | start | ? |
| 0x0010B4E0 | in parent | the root's largest block | start | sead::SystemManagers |
| 0x0010B520 | in parent | SystemManagers' largest block | start | sead::ResourceMgr |
| 0x0010B5A0 | in parent | SystemManagers' largest block | start | sead::FileDeviceMgr |
| 0x0010CE20 | in parent | 0x0 | start | sead::ThreadMgr |
| 0x0010D934 | at the arena's start | the arena's size | - | RootHeap |
| 0x0010D9D0 | at the device memory | the size given | - | RootHeap |
| 0x0012F978 | in parent | ? | start | ? |
| 0x0014C064 | in parent | ? | start | ? |
| 0x00152BD0 | in parent | 0x28000 | start | CecHeap |
| 0x00152C58 | in parent | 0x5000 | start | CecHeap |
| 0x0016CC48 | in parent | 0x2800 | start | ? |
| 0x0016CFA4 | in parent | 0x0 | start | ? |
| 0x001B68D0 | in parent | 0x4000 | start | ? |
| 0x001E0924 | in parent | 0x0 | start | ? |
| 0x001E0A60 | in parent | 0x0 | start | ? |
| 0x001E0DB4 | in parent | 0x0 | start | ? |
| 0x001E17B0 | in parent | 0xF000 | start | ? |
| 0x001E17E4 | in parent | 0xB4000 | start | ? |
| 0x001E1818 | in parent | 0x18000 | start | ? |
| 0x001E1918 | in parent | 0x50000 | start | ? |
| 0x001E1984 | in parent | ? | start | ? |
| 0x001E1B14 | in parent | ? | start | ? |
| 0x001E1CFC | in parent | 0x0 | start | ? |
| 0x00231A74 | in parent | 0x0 | start | CaptureReal |
| 0x0025B364 | in parent | 0x34800 | start | ? |
| 0x002702C8 | in parent | 0x1E000 | start | PEFilter |
| 0x002CB0F4 | in parent | 0x800 | start | MsgFlowHeap |
| 0x002E2FB0 | in parent | 0xA0000 | start | ? |
| 0x00322D68 | in parent | ? | start | ? |
| 0x00463CB8 | in parent | 0x0 | end | UICollect |
| 0x0049CFB0 | in parent | ? | ? | ? |
| 0x0049D024 | in parent | ? | ? | ? |
| 0x0049E674 | in parent | 0x0 | start | ? |
| 0x004A132C | in parent | 0x0 | start | ? |
| 0x004B0A78 | in parent | 0x10800 | start | DemoCommandHeap |
| 0x004B0AAC | in parent | 0x460 | start | DemoWaitCommandHeap |
| 0x004C478C | in parent | 0xB0000 | start | ? |
| 0x004C59A4 | in parent | 0x0 | start | ? |
| 0x004EE994 | in parent | ? | start | ? |
| 0x004EEA20 | in parent | ? | start | ? |
| 0x005192C0 | in parent | ? | start | ? |
| 0x0051A418 | in parent | 0x23000 | start | ? |
| 0x0051A44C | in parent | ? | start | ? |

### The start-up

The game starts in main (0x00100F68). Ours runs it from its start to the framework's run (slot +0x10, called at
0x00101288), as `albw::runStartUp` (`src/game/app/app_framework.cpp`). The program (`albw_native`, `src/app/main.cpp`) runs
it headless, prints the heap tree it built and exits cleanly. In order:

1. **The device memory** is sized as in "The root heap" above (`nn::os`, `src/game/sdk/os_memory.cpp`).
2. **sead's start-up** runs. `GameFramework::initialize` (0x0010B480) is reached from main through 0x00105C5C and
   0x00105C60, which only pass the argument on (`InitializeArg`, 0x00103210: 48 MB, no arena; main sets the device
   memory's size in it). `Framework::initialize` (0x0010CDB8) then makes, in order:
   - the root heap;
   - "sead::ThreadMgr", holding the thread manager (0x0010DB24, 0x0010E250: 0x28 bytes, instance 0x00715430);
   - the main thread (0x0010E1C8 falls into 0x0010E1CC; `sead::MainThread`, 0x8C bytes, made by 0x0010EFDC). Its 32-message
     queue's buffer also lives in that heap (0x0010F8E8). It becomes the running thread, so the current heap works from
     here on;
   - in the root: the global random generator (0x0010D5C8: 0x20 bytes, instance 0x00715388, seeded from the system tick
     by 0x0010FD28).

   Then "sead::SystemManagers" is made, holding two heaps, each made current while its manager is made and then shrunk:
   - "sead::ResourceMgr": the resource manager (0x0010C894, 0x0010D3F0: three lists, and its default factory, a
     `DirectResourceFactory` registered for files with no extension);
   - "sead::FileDeviceMgr": the file-device manager (0x0010C930). It mounts the RomFS with work memory from its heap, then
     makes the main device "main" (0x0010D78C) and mounts it under the empty name (0x0010D638), as the default. The main
     device holds a device named "ctr" (0x0010CAE0).
3. **Back in main:** "RootHeapMemory" at 0x08040000 joins the root heaps. "Framework" takes all the first root's free
   space. With it current, the graphics allocator is made (below), and its address goes in the create argument (+0x3C).
   The framework is made in "Framework": 0x198 bytes, five constructors deep (0x00102070, 0x00105C64, 0x001097FC,
   0x0010B880, 0x0010CA4C, 0x0010DA3C). It holds a copy of main's 0x50-byte create argument, three system ticks and the
   screen block of 0x0010BF5C. "Framework" is then shrunk to it.
4. **The graphics side:** "GraphicSystem" takes the first root's free space and is stored in the allocator (+0x28). Main
   hands it to the framework's slot +0x98 (skipped, below), sets the top screen's display mode (0x00103198 with false, so
   0x700 through 0x001060C0: 400 columns), shrinks "GraphicSystem" and clears the allocator's +0x28.
5. **With the first root heap current** (main's own setter, put back after): the resource root (0x00101E6C), the
   singletons at 0x007125B0 (0x00101ED4) and 0x00712588 (0x00101FBC), whose address is copied to 0x00712470 (+8 of the
   struct at 0x00712468); then the sound system's start (0x00103230, given 0: docs/sound.md, "The singleton's start,
   ported").
6. **The run's arguments**, on main's stack: 0x001031B4 builds a 0x80-byte one from {2, 0x00103C10} (0x00103C10 makes the
   task manager's root task, "TaskRoot"), and 0x00103220 a {0, -1} pair. The run takes the framework, the first root
   heap and these two; it is ALBW-116's ("The framework's run" below).

**The graphics allocator** (`albw::GxAllocator`, `src/game/graphics/gx_allocator.h`; 0x2C bytes, instance 0x0070BB50, vtable
0x006CEEFC, its singleton disposer at +8 with vtable 0x006EF63C). Its constructor (0x00103D30) makes a 0x14-byte region over
each VRAM bank in the current heap ("Framework"): A from 0x1F000000, B from 0x1F300000, 0x300000 bytes each while the SDK's
VRAM flag (+1 of 0x00715918) is 0, as it is until the GPU starts (0x0010190C sets it through 0x00102A18). VRAM is kept as
bookkeeping only (#848): 3DS addresses and sizes, never host memory. The constructor never writes +0x28; main does, before
anything reads it. Its allocate and free slots (+0x08, 0x001B7C24; +0x0C, 0x001B79E8) are the GPU layer's, ported with it.

**The resource root** (`albw::ResourceRoot`, `src/game/app/resource_root.h`; 0x1FF4 bytes, instance 0x00712538, its disposer
at +0 with vtable 0x006EF65C). Its constructor (0x00103E9C), with its parts from the current heap (the first root):
- ten 0x328-byte slots, seven in use (0x001066DC: a heap, and an array of up to 196 pointers over a buffer of its own);
- a lock (+0x1FB4);
- a "ctr" device (`CtrFileDevice`, as the file-device manager's) inside an "any" device (`sead::AnyFileDevice`, 0x60 bytes,
  0x0010949C: an array of devices, here room for one, its buffer from the current heap; 0x00109470 adds one). With no room
  for the "any" device the original writes through null (0x00109470);
- the VRAM slots (`albw::VramSlots`, 0x74 bytes, 0x001063C0): seven slots of two empty regions each (0x0010A714). Slot 0
  takes the rest of each bank's region from its cursor rounded up to 128 (0x0010A574, 0x0010A644), and the allocator's
  current regions (+0x20, +0x24) become slot 0's. The rounding divides as signed 32-bit numbers (the runtime's 0x001104E4);
- "Res:Root", 0x1A60000 bytes (26.4 MB), which becomes slot 0's heap.

**The two singletons** (`src/game/app/main_singletons.h`) are named by their instance addresses: what either is for is not
known yet. 0x007125B0's (0x4C bytes) holds two empty lists whose elements' nodes are at +0x90 and +0x98, and a lock.
0x00712588's (0x40 bytes) holds a flag word, four bytes, an array of up to four pointers over a buffer of its own, 0xF, and
a pair of words 0x00104164 sets to -1 and 1 (`LightEvent`, perhaps one of nn::os's light synchronization objects: not
checked).

**Names:** `sead::AnyFileDevice`, `PtrArrayImpl::setBuffer` (0x0010B3EC) and `PtrArrayImpl::allocBuffer` (0x0010B380) are
names from sead's public decomp; not in this binary. `GxAllocator`, `VramRegion`, `VramSlot`, `VramSlots`, `ResourceRoot`,
`ResourceSlot`, `LightEvent`, `RunArg` and the singletons' names are ours.

The objects are native classes (`src/game/sead/thread.h`, `random.h`, `resource_mgr.h`, `file_device.h`, `framework.h`,
`src/game/app/app_framework.h`). Each is allocated at its 3DS size from the heap the original uses, by the original's
algorithm, so every object's 3DS address and every heap's lists come out as the original's. The binary has no type names:
sead's names are used where the layout matches sead's. The two framework classes between sead's and the game's are named
by their addresses, and the game's own is ours (`AppFramework`).

**The 3DS system calls** go through one table of host functions (`src/game/sdk/ctr_host.h`, FIX (A) rows in
`docs/fixes.md`). Game code calls `nn::os` and `nn::fs` as the original does. The table starts with fixed stand-ins, so the
tests and headless runs give the same answers every time. The platform layer installs the host's own
(`src/platform/ctr/ctr_host.cpp`). The seam exists because the leaf tests build all of `src/game` without the platform
layer, so game code can't link against `src/platform`. What each call does now:

| Call | Original | Ours |
|---|---|---|
| system tick | 0x0010DA24 (svc 0x28) | the game clock's tick (decision #812), from an origin taken from the host's monotonic clock at start-up, so the random seed differs each run as on a console; stand-in: 0x10000 more at each call |
| thread id | 0x0010EAE8 (svc 0x37) | stand-in 0x20 |
| thread priority | 0x0010F228 (svc 0x0B) | stand-in 0x30, the exheader's main thread priority |
| thread-local slot | 0x0010EDCC, 0x0010EDBC, 0x0010E294 (TLS through CP15) | a C++ `thread_local`; the manager keeps no slot index (+0x24) |
| blocking queue, light semaphore, critical section | 0x001103B0 and the rest (nn::os) | ported (`src/game/sdk/os_sync.h`; "Threads") |
| thread start | 0x00104248 (svc 0x08) | the host starts it (`startThread`, answering a handle, then `threadId` for its id) and the kernel runs it (`src/game/sdk/kernel.h`); stand-in handles 0xD001 on, ids 0x21 on |
| address arbiter, sleep, wait for a thread | svc 0x22, 0x0A, 0x24 | the kernel ("Threads") |
| nn::fs start, RomFS work size, mount | 0x00108010, 0x0010D0F4, 0x0010D150 | stand-ins: nothing, 0x1000 bytes, success. The player's RomFS is read by `src/platform/fs`, not through this mount. What size the original asks for is not checked (it is worked out from the RomFS, 0x0010DC6C) |
| panic | 0x0010A98C | `albw::sdk::panic`: stops with the result code. Not reached: no stand-in fails |

**What main skips**, on both sides of the test: the framework's slot +0x98 (0x00322CF4, sead's `DefaultGfxMemoryMgrCtr`,
the GPU's memory manager: docs/gfx-memory.md, ALBW-118), given the framework, "GraphicSystem", the screens' sizes
{400, 240} and {320, 240}, and 0. The test checks that the original calls it once with those arguments.

**What stops the program:** the destructors nothing runs before exit. Each one calls `albw::notPorted` with its address:
- the main thread's, 0x0048A2A0;
- the managers' singleton disposers past their check: 0x004A1568 to 0x004A15B8, 0x0048B9D0 and 0x0048E43C;
- the default factory's, 0x00689574;
- the devices', 0x0049048C and 0x0048A130;
- the framework's (the binary has none: its vtable's destructor slots are zero; the stop names the vtable's slot 0, 0x0054D2A8, sead's type check);
- the callback the framework keeps at +0x48 (0x0010D3D0);
- the graphics allocator's (0x001B7D38) and its disposer's (0x001B7BD4), the resource root's disposer's (0x001E1858), the
  singletons' disposers' (0x001E2618, 0x002DF418) and the "any" device's (0x0048C678);
- the run's root-task factory (0x00103C10), which only the run calls.

None of these is reached before the run. Each is preserved, never called, for the teardown story; operator delete
(0x0058FA08, 0x0058FA5C) is what each would free through.

The global random generator's disposer (0x0048BFF4) is ported. Where the original reads or writes through null (no room
for a manager, no thread manager or running thread when the current heap is asked for, no room for the graphics
allocator (0x0010DA88), for the "any" device (0x00109470), no allocator or bank region when the VRAM slots are made
(0x001063EC, 0x001063F0, 0x00106448), a slot without a region (0x0010A5C4, 0x0010A694)), ours stops at the same
instruction's address with `albw::originalFaults` (FIX (A)). The two in main itself (no allocator at 0x00101184, no
"GraphicSystem" at 0x001011BC) can't be reached: the allocator faults first, and "GraphicSystem" always finds room.

**The test** (`tests/differential/test_startup.py`, through `tests/objects/startup_run.py`) runs the original's main in
Unicorn to the run's call (0x00101288) and ours in `tests/objects/startup_cli.cpp`, with the system calls answered the same way on both
sides. After main and after each further operation it compares:
- every heap of the tree;
- the heap manager's globals and the device memory;
- the thread manager and main thread, the random generator, both managers with their factory and devices;
- the framework's members;
- the graphics allocator and its regions, the resource root (its slots, VRAM slots and devices), the two singletons and
  the word at 0x00712470, the display mode and the VRAM flag;
- what main hands the run (the framework, the first root heap and both arguments, read at the call);
- the system calls made, in order.

The further operations:
- each createInstance again;
- the random generator's disposer destroyed;
- `new` with no heap given;
- the main device mounted under other names (a long one, one past the 0x40000-character cap, an empty one at another
  address);
- the managers and the main thread made anew in heaps of every size around what they need, with and without a heap manager;
- the graphics allocator, the resource root and the singletons made anew likewise, the allocator with the VRAM flag set or
  missing, then the resource root over it; its regions' cursors moved to each side of the banks (at 0, below VRAM, past an
  end, below 0); every display mode;
- sead's start-up alone, over device memory and arenas of every size around what it needs. The fault cases check that ours
  stops at the original's faulting instruction.

The branches no case reaches are listed in the test with their reasons.

### The framework's run (ALBW-116)

Main's last call, slot +0x10 of the framework's vtable (0x004A12E0, `sead::Framework105C64::run`), is ported as far as
its call of slot +0x2C (0x00496678), where the port stops: `albw_native` exits 0 there. In order:
- slot +0x28 (0x004A13CC), which is empty;
- a heap "sead::MethodTreeMgr" in the first root heap from all its free space (0x0010B954), the manager made in it through
  slot +0x30 (0x0049AE90: 0x4D4 bytes aligned to 4, constructed by 0x0049546C, which runs 0x0049A188, which runs 0x0048E8AC): 15 method
  tree nodes (calc and draw passes of the top screen, the bottom screen and the right eye), each a `MethodTreeNode`
  (vtable 0x006F5930, 0x50 bytes) sharing the manager's lock; the three draw trees take their children in the order
  AppDraw, AppDrawFinal, SysDraw; the heap is then shrunk (`adjust`, slot +0x14);
- the task manager (`sead::TaskMgr`, 0x180 bytes, vtable 0x006F7610) from the first root heap through 0x0049CE98, built
  by 0x0049E510 from six words (the pool size 0x20, the Prepare Thread's stack size 0x8000 and priority, which the run's
  second argument overrides when it is not 0 and not -1, the first task's argument, the root heap, the framework);
  - six empty lists (+0x2C to +0x73), and a heap "sead::TaskMgr" in each root heap (+0x74), none shrunk;
  - a method tree node at +0x130 with no lock and no name (its empty text is 0x0049E724);
  - 0x0049E064, in the first of those heaps: the Prepare Thread (a 0x90-byte `DelegateThread` of vtable 0x006F5798 running
    a delegate of the manager's member 0x0049E3C8, a 32-message queue, its stack, an 8-byte OS thread object, joined to the
    thread manager's list), started through slot +0x14 (0x0049BD4C: see FIX (A) in `docs/fixes.md`); the first task, a
    0x1EC-byte `NullFaderTask` (vtable 0x006F5654; its name "NullFader" and state byte 4 set after its construction); and
    the pool of 0x20 requests of 0x9C bytes, chained as a free list;
  - the first task's argument (main's `RunArg`: 0x80 bytes) copied into the manager (+0x98) and into the first request of
    the pool (0x0049DC40, which takes it from the free list and puts it in the pool's list).

What is left of the original's memory that the port does not reproduce: the three padding bytes after the argument's first
byte, the byte after each of its four entries' three, and the three after its +0x78 byte, are what main's stack held;
a copy of the argument carries them, and the test leaves them out. Three words of the first task (+0x48 to +0x53) are the
creating function's own stack, which the original copies from its frame uninitialized: ours are zero, and the test zeroes
the frame in the original. The word at +0x124 of the manager is the address of the argument on main's stack: ours keeps a
host pointer and the test leaves that word out.

**The test** (`startup_tasks`, in `tests/differential/test_startup.py`) runs main in Unicorn to the run's call and then the
run to its call of slot +0x2C, and ours likewise (`tests/objects/startup_cli.cpp`, the operation `run`), compares the heap tree
as after main, the framework's three new words, the thread manager's list, and every block the run allocated, byte by byte
with a mark for each byte the original wrote (`tests/objects/block_image.h`, `tests/objects/block_compare.py`; each class
writes itself out in `tests/objects/tasks_image.cpp`). The system calls are compared too: the thread start (entry, argument,
stack top, priority, processor) and the thread id asked for it. The run's second argument is set to several stack sizes and
priorities. The branches no case reaches are listed in the test with their reasons.

**Next**, each a story. From main to the first frame was about 57 KB of unported code before this story (373 functions, traced from 0x00101140; not re-measured since):
- **ALBW-117:** slot +0x2C (0x00496678), which calls slot +0x58 (0x0048E7E4) and then the loop's door, slot +0x60
  (0x0049AD58: +0xA0 set from 0x005FF6E4(0x402) and two ticks), up to its first call of slot +0x64 (0x0049A944), which it
  calls forever: about 5 KB;
- **ALBW-118 and ALBW-119:** the GPU memory manager (about 25 KB) and the sound system, surveyed.

Also: the managers' teardown (the destructors listed above, 0x00102130 unmounting "rom", operator delete 0x0058FA08); the
RomFS work size worked out from the RomFS (0x0010DC6C). The Prepare Thread's body and the 3DS thread services are ported
("Threads", ALBW-127), up to the task root's prepare (0x004ECA48, ALBW-134).

### The wait for the first task and the main loop's door (ALBW-117)

The run's last call, slot +0x2C (0x00496678), calls slot +0x58 and then slot +0x60, which never returns. Ported in
`src/game/sead/framework.cpp` (`runLoop`, `waitForFirstTask`, `mainLoop`), with the pieces they call:
- **slot +0x58** (0x0048E7E4, sead's GameFramework's): each pass takes the display state's lock (the object at
  0x00715160: 0x0010E0E0, a lock counted per thread, slot +0x44 when first taken), runs the task manager's beforeCalc
  (0x0049D1E8, 0x0049D1EC) and afterCalc (0x0049D8E0, 0x0049D8E4), lets the lock go (0x0010E15C), and stops once the
  manager's +0x94 holds the first task or the framework's +0x28 is set; otherwise it sleeps 10 ms of the system tick
  (the rate at 0x00715458, which the static initializer 0x005B95F4 sets to 268,111,856, times 10 over 1000 through
  0x0011624C, then 0x0049BCF4, 0x00104338). After the loop the method trees' roots are unpaused (slot +0x18 with false:
  0x004953F8, 0x0049A02C, each root's flag 0 under the manager's lock) and +0x28 set;
- **beforeCalc** takes the manager's lock only if it is free (0x003CD8E0). The first request in the pool's list: with no
  task yet, its heaps and task are made (0x0049CEC8, 0x0049D3D8), each of its heaps below the root heaps' count named
  after the task, and the task moved to state 1, which wakes the Prepare Thread. Once the Prepare Thread has put it in
  state 2, the task goes to state 4, the request's result word (main's: the manager's +0x94) gets it, the slots
  listening to the request are told (0x0049D304; main's request has none, the first scene's does), the request leaves the list
  (0x0010F1F8, the count by hand), gets the vtable 0x006F550C at +0x84 again and goes back on the free list;
- **afterCalc** calls the manager's own method tree node (+0x130: 0x00490B60, with no lock and the empty delegate), then,
  with the lock free, walks list 2 (+0x44, the running tasks): a task asked to die (+0x30 bits 2 and 4) in state 4 whose
  first child may not die stays; with no child it goes to state 6 (list 5). Every task in list 5 is then detached
  (slots +0x44, +0x48), its tree node's children cleared (0x0049FCE8) and killed (0x0049D774). See the discoveries for
  0x0049D060, which never moves past a first child that may die;
- **slot +0x60** (0x0049AD58): +0xA0 is the vblank count 0x005FF6E4 gives for 0x402 (the smaller of the two screens'
  counts, with the wrap from 0x7FFFFFFE to 0 handled), +0xB0 and +0xB8 the system tick read twice, then slot +0x64 for
  ever. The game's framework (AppFramework, vtable 0x006E0850) has its own slot +0x64, 0x00322460, not sead's 0x0049A944
  ("The game's frame", below).

**Timing.** The tick the loop reads is the game clock's (`src/platform/clock`, decision #812, installed by
`albw_ctr::installHost`), and each clock step counts both screens' vblanks (0x006020AC, 0x006020F0, as the GPU's
interrupts do; `src/app/main.cpp` sets the hook). The frame's wait for the refresh, slot +0x7C (0x00322880), takes the steps, one
a frame ("The end of a frame", below; `docs/clock.md`, "The frame's wait").

**The game's frame (ALBW-277).** `AppFramework::frame` (0x00322460), once a frame, for ever:

| Step | What |
|---|---|
| under the display state's lock | this frame's command block made current (+0x128, picked by +0x148), then slots +0x6C, +0x68 and +0x78 |
| without it | +0x158 cleared, slot +0x7C |
| under it again | +0x158 set to 1 if still 0; the block made current; all of the device memory flushed from the CPU's cache (0x003E35DC); the block's records given to the GPU (0x00601390, `gpu::startList`); the other block picked and made current; +0x124 counted 0, 1, 2, 0 |
| after | on the third frame, once the wait has set +0x28 to 1, the LCDs shown (0x00104914: the GSP's SetLcdForceBlack with 0) and +0x28 set to 2; +0x14C counted up to 3 |

Slot +0x6C (0x00323164, over 0x00496734) is the calc: the task manager's beforeCalc, the calc tree (RootCalc, with every
task's calc under it), its afterCalc, then the threads waiting on the singleton at 0x007125B0 woken. Slot +0x68
(0x00323180) draws the screens (docs/startup-world.md, "The frame's drawing"). Slots
+0x78 and +0x7C are "The end of a frame", below. `startup_main_loop` runs the first 182 frames whole on both sides, with no save, and
then single ones with the three answered; `startup_frame_wait` has only the drawing answered.

**The end of a frame.** Slot +0x78 (0x0032259C, `AppFramework::showFrame`) does nothing before the second frame. From then on:

1. The other command block, the last frame's, is made current. If the GPU still has it (query 0x201), it is waited for
   (0x006017F0, `gpu::waitForList`: until the manager's +0x11 is 0, or for the time at +0x178 when one is set, which nothing found
   sets). It is then taken off the list (0x00601600: +0x12 cleared) and emptied (0x005FF760).
2. The buffers of the frame before, (+0x124 + 2) mod 3, are given to the screens (0x00601658, `gpu::showPictures`): the top's, the
   right eye's (only in display mode 0x702) and the bottom's, unless +0x18A says the last frame did not draw it. Each
   screen has two registers and takes them in turn (+0x14C, +0x150). So a picture is on the screen two frames after its calc.
3. What the player and the console ask for: HOME (0x00322944), the console's keyboard (0x0032274C), sleep (0x002DF2B4) and
   POWER (0x003E5120, by what follows it: not checked further). HOME is refused while the game saves, while the console's sleep is being handled and while the sign for it shows: the press is forgotten and the
   sign brought in. `sdk::Host` answers no to each question on a PC, and where the original opens the HOME menu, the keyboard or the
   power-off (each first calls 0x0010173C) ours stops.
4. The render task's end of a frame (0x0014B370): the entries of the holder at 0x0070BBD8 told, the light table's other pair of
   lists made the next one to fill (0x0016B6A4, once a scene is on the screen), each fader that is fading told (slot +0x70; only those that hold a picture of
   the screen do anything, 0x002FE724 and 0x00323A64, not ported), and the interface's screen capture.

Slot +0x7C (0x00322880, `AppFramework::waitForRefresh`) counts the refreshes since +0xA0 (0x7FFFFFFE is the count's last value) and
waits for each still missing of the +0x70 a frame lasts (1), through the display state's slot +0x4C, which waits until both screens'
counts have changed (0x0060188C, `gpu::waitForVBlank`). Then +0xA0 is the count now. **A frame that comes late is not made up for on
the 3DS**: the game runs slower for as long as its frames take longer than a refresh. With no wait needed +0x188 stays 1, and with +0x18B set (the first
frame's calc sets it, 0x0014A984) +0x189 turns over: the bottom screen is left out of every other frame until one is on time.

In ours the counts move only when a step is taken, and the wait takes exactly one, so the game never sees a late frame: it neither
slows down nor leaves the bottom screen out. A host that falls behind owes steps, and they are run at once.

**The root task (ALBW-168).** The first request's factory, 0x00103C10, makes "TaskRoot" (`sead::TaskRoot`, vtable
0x006ED7DC, 0x110 bytes aligned to 4) in the task's heap of the argument's index: the two-node task of 0x00105C7C
(`sead::Task105C7C`, vtable 0x006F7488: the task (0x00109868), its method tree nodes at +0x6C and +0xBC (0x001096AC, no
lock), each paused (flag 3), each given a delegate (vtable 0x006F7840) of the task's slot +0x58 or +0x5C and the task's
name), then its own vtable and the byte +0x10C cleared. Its prepare (+0x28, 0x004ECA48) is ported (ALBW-143,
docs/startup-world.md, "The root prepare"), and so is its enter (+0x30, 0x004ECA20, ALBW-222, docs/sound.md, "The sound
system's actors set up"), whose first call, the first scene (0x0014ADB4), stops the program; its slot +0x58 (0x004EC9F8)
is ported (docs/startup-world.md, "The root task's step"); +0x50 (0x0049B928) and the base's pause, attach and detach slots stop it too.

**Where the program stops.** `albw_native`, with the player's dump and every service set, runs main's start-up, the
tasks' prepare and the first 182 frames whole: the first scene has been on the screen and faded to black, and in the 183rd the
program makes the title, with the place behind it, reads the links to its effects and sounds, and stops at the first thing inside the world's making that is not ported, the first effect Link starts by its name (0x0010F958, exit 90), once he is made. The program itself was last run, with an empty saves folder, when it stopped at the lights before that; `startup_main_loop` stops both sides at the same place.

**The test** (`startup_main_loop`, `tests/differential/test_main_loop.py`) runs the operations of
`tests/objects/startup_run.py` after the run on both sides: the lock taken and let go (with its count), the vblank
counts and the query at their edges, ticks to nanoseconds, nn::os's sleep, the pause, beforeCalc and afterCalc on the
first task made by the test's maker through its states, the root task made by the run's own factory and compared
byte by byte up to its prepare, canDestroy each way, a task in another list, a parent with a
child, the manager's node paused each way, the wait (with and without +0x28) and the whole slot +0x2C to the game's
frame. The task made in beforeCalc copies two words of 0x0049D1EC's frame (the FIX (A) row for 0x0049D4A8): the test
zeroes the stack first. A task killed leaves its address at the manager's +0x94 in both; ours cannot name it and the
test leaves that word out. The branches no case reaches are listed in the test with their reasons.

### The scene tasks the root task registers (ALBW-135, part b)

The root task's prepare registers two task factories, 0x006887E0 and 0x0068821C (`src/game/sead/task_scene.h`). Each takes
`{the heaps array, the manager, a parameter}` and makes one task in the heap its array names:

- `AudioTask` (0xC4 bytes, vtable 0x006F7A30; name "AudioTask"): a `Task48D088` (0xBC bytes: the `TaskBase` and one method
  tree node at +0x6C whose method is a delegate of the task's own virtual slot +0x58) with an instance byte at +0xBC and an
  empty `SafeString` made at +0xC0. The global instance word is 0x00714E58; `makeInstance` (0x004A07BC) sets it and the
  byte, and the destructor clears it for the instance only. The destructor also deletes the audio manager when there is one
  (0x0049E800; the manager and its disposer are the pair at 0x007165A0, made by the task's prepare: docs/sound.md, "The
  audio manager").
- `TaskRender` (0x228 bytes, vtable 0x006C7CA8; name "TaskRender"): a `Task49FE74` over a `Task4900D0` (0x15C bytes with three
  method tree nodes at +0x6C, +0xBC, +0x10C, methods of slots +0x58, +0x5C, +0x60) and a fourth node at +0x15C (slot +0x68);
  instance byte +0x1AC, word 0x00712F70.

The method tree nodes' delegates are native pointers to the task's own virtual members (`slot58` and the like), so the 3DS
words (the delegate vtables 0x006F7800, 0x006F7820, 0x006F7850 and the offset-and-adjust pairs) are only in the test's
image writers (`tests/objects/tasks_image.cpp`). Every member the original fills in later (what the slots do) stops the
program with its address (`notPorted`) until a story ports it.

A task's destructor (0x0049FAD8) takes its children out through the manager (0x0049D83C, below), sets its
state byte to 7, clears its tree links and leaves its list. The method tree node's (0x00490C38) frees the lock from its
children and siblings first, then clears the links below it (0x0049FCA8, 0x0049FCE8).

Tested by `startup_scene` (tests/objects/startup_scene.py): the blocks the factories make compared byte for byte, then each
destructor with the words it changes (tree links, list place, state, the two instance words) compared whole, with the nodes
joined every way the tree allows.

### Making and killing tasks (ALBW-135)

The task manager makes a task from a `TaskCreateArg` (0x80 bytes: the kind and factory, an entry for each root heap, the
heap index, the parent task, the factory's word, the priority, the callback, the place for the result, a linked object).
The fields hold native values (the parent is a `TaskBase*`, the callback a function, the entry's parent a `Heap*`); the
3DS's words are written only by the test's image writer.

- `TaskMgr::createTask` (0x0049D4A8), under the manager's lock: `makeTaskHeaps` (0x0049CEC8) makes a heap ("TaskHeap") for
  each root heap its entry asks for (a size, or what is left of the parent's heap minus a reserve; from the top or the
  bottom; none; the parent task's heap or the manager's when the entry names no parent); `makeTask` (0x0049D3D8) makes the
  task by its factory in the heap of the argument's index (kind 2: the factory; kinds 1 and 3 call a handler word at
  0x00716650 that nothing in the binary sets, so they make none), keeps the kind, factory and priority in it and files it
  under its parent's tree node; then each heap is named after the task, the callback is called, the task's prepare
  (slot +0x28) runs in its own heap, each entry that asks has its heap shrunk (0x0049F9C8), the task goes to state 2 and
  then 4, and the result is stored.
- `TaskMgr::killTask` (0x0049D774) kills the children first, moves the task to state 7 and clears its tree links, then
  destroys each of its heaps, which destroys the task with them. `destroyTask` (0x0049D83C) does this only when the method
  tree's lock can be taken without waiting (`nn::os::CriticalSection::TryEnter`, 0x003CD8E8), and releases it afterwards.
- `TaskBase::adjustAllHeaps` (0x0049F838) shrinks each of the task's heaps once. `ScenePartArg` (0x0049F920) is the
  argument the root task builds for its parts. `presetTaskArg` (0x00588054) is the sound system's, not the task
  manager's: it gives the argument a 6 MB heap and the sound system's list object (Links109758) as its parameter, which
  the AudioTask's prepare takes (corrected in ALBW-145; docs/sound.md, "The audio manager").

The argument's slot (+0x70) is told of the task last (0x0049D604 to 0x0049D744), through an event on the stack.

Not ported: the resource manager's list walk (0x0049F6F4 with 0x0048BAF4 and 0x0048B7E4). The scene tasks' own slots (pause, prepare, enter, attach, detach)
stop with their addresses until a story ports them.

Tested by `startup_make` (tests/objects/startup_make.py): each function on its own and through `createTask`, a task's
heaps and its place under its parent compared byte for byte with the original's, then kills and destroys with the lock
free, taken, and refused. `Task`'s four unported slots return at once on both sides in that test (the original's
patched to return, the test's task class's empty), so a created task can get through its states. The stack under each
call is zeroed first: the heap words past the root heaps' count are what the stack held in the original, ours are zero.

### The sound system's start (ALBW-125)

Main's last call, 0x00103230, makes the sound singleton and its fourteen members (docs/sound.md, "The singleton's start,
ported"). Three patterns from it that later code reuses:

- **sead::ObjArray** (`src/game/sead/obj_array.h`): a pointer array over objects it makes in one buffer of its own, `n`
  slots then `n` pointers, the free slots chained through themselves. The constructors inline its fill; the test writes the
  chain's words before the objects, as the original leaves them under each object's bytes.
- **The state machine** (`src/game/common/state_mgr.h`): the original's three tables of 8-byte pointers to members (enter
  at +0x18, execute at +0x1C, exit at +0x20) are native arrays of C++ pointers to members of the owner, the names
  fixed strings of 24 characters. The three copies of the change of state (one per owner) are one template.
- **Callbacks** are `sead::Delegate<T>` (an object and a real pointer to member, decision #865): a ramp's `onDone`, the
  second machine's four, the command block's seventeen. Their 3DS words are only in the test's writers.

Objects whose disposer joins a heap (`Entry109994`, `Part10A464`, the critical sections of `Part107CFC` and `Part107C90`)
take their own 3DS address at construction (`ObjArray::constructAllAt`, `newAt` in `sound_system.cpp`), so the heap's
disposer list holds the original's addresses in the original's order.

### Threads (ALBW-127)

**One core, strict priority.** The exheader puts every game thread on the application core: ideal processor 0, affinity
mask 1, the main thread at priority 0x30. So only one game thread runs at a time. The kernel runs the ready thread of
the highest priority (the lowest number), and a thread keeps the core until it waits, ends or is outranked.
`src/game/sdk/kernel.h` models exactly that, on every host and in the tests: - each game thread is a host thread
(`std::thread`), but only the one holding the core runs; - the core changes hands under one mutex, at the 3DS's switch
points only; - the platform host and the test host differ only in the handles and ids the host table answers
(`ctr_host.h`), so the   game's threads interleave the same way on every machine and every run.

**The switch points.** The core changes hands only at these points: - **A thread starts** (svc 0x08, from nn::os's start
0x00104248). A new thread that outranks the caller runs before the start returns; the Prepare Thread does not (below).
- **ArbitrateAddress** (svc 0x22, nn::os's one arbiter, handle at
0x00716130). A wait (type 1, when the word is below the   value) gives the core away. A signal (type 0) makes up to `n`
waiters ready, the highest priority first and the   earliest to wait first among equals, and one that outranks the
caller takes the core at once. - **SleepThread** (svc 0x0A). 0 is a yield: the thread goes behind the ready threads of
its own priority, and a lower one   never runs. More than 0 waits that many nanoseconds of virtual time (below). -
**WaitSynchronization1 on a thread's handle** (svc 0x24, no timeout; sead's `waitDone`, 0x0049BE50). The caller waits
until that thread ends, and a thread's end wakes the threads waiting for it. - **A timeout reached or an OS event
signalled.** These wakes are involuntary: a higher-priority thread whose timeout   expires or whose event the OS signals
(vblank, a GSP interrupt, a DSP event) preempts whatever runs. They happen only   where virtual time advances.

Threads of equal priority take turns only at these points. Whether the 3DS's kernel also rotates them on a timer is not
checked. No two game threads share a priority so far.

**Where virtual time advances.** The kernel's clock (`kernel::virtualTimeNs`) moves at one point only today: when every
game thread waits and at least one waits with a timeout. It moves to the earliest timeout, and the threads due by then
become ready in the order of their timeouts; the highest priority runs. When every game thread waits with no timeout,
the 3DS would hang: ours stops with code 94 (below).

The main thread's wait for the refresh is such a wait: it sleeps one step of virtual time (`StepWait`, `docs/clock.md`), so while it
waits the other threads run and their timeouts fall due, in order, up to the step's end. Then the step is taken: the refresh
is counted, and the main thread goes on. The order among a step's events (vblank, GSP, DSP) on the 3DS is not checked.

**Which threads join.** Only threads that run game code join the scheduler. So far there are two:

| Thread | Priority | Entry | Made by |
|---|---|---|---|
| main | 0x30 (the exheader's) | main, 0x00100F68 | the host: the first host thread to ask the kernel for anything is adopted as main |
| Prepare Thread | 0x31 (sead's 0x11: 0x0049E108 turns the manager's priority word -1 into 0x11) | 0x0049BBCC | 0x0049E064 in the framework's run, started by 0x0049BD4C on processor -2 |

**Priorities are mapped before the kernel sees them.** nn::os's start (0x001042B8 to 0x001042EC) turns the priority
sead gives it into the kernel's: 0 to 0x20 become 0x20 to 0x40; two ranges of very large values (0x5109D500 to
0x5109D527, and 0x6C8DA500 to 0x6C8DA540) become 0x18 to 0x3F and 0 to 0x40; anything else becomes -1. Ours is
`nn::os::KernelPriority` (`ctr_host.cpp`); the test runs the original's own instructions for it. So the Prepare
Thread, sead's 0x11, is the kernel's 0x31, one below the main thread's 0x30: it never takes the core from the main
thread, and runs only while the main thread waits (a sleep or yield, a wait for the thread's end, a wait for room in its
queue or for a lock it holds).

**A priority the kernel refuses.** The kernel refuses a priority outside 0 to 0x3F (the mapping's -1 and 0x40, from
sead's 0x20 and up or a negative one): no thread is made, and nn::os answers the refusal. sead's start (0x0049BDC8)
stops the game (0x0010A98C, exit 92) on any failure but "out of resource". Both sides model the refusal this way, with
one placeholder result, 0xE0E01BFD (`kernel::kResultPriorityRefused`). The kernel's real check (the range, and any
check against the process's own limit) and the result it answers: not checked. 3dbrew's page on the calls refused an
automated read.

Our platform threads stay outside it: the SDL audio callback and any render or file threads of ours. They never call the
kernel, so they never wait for the core or hold up a game thread's hand-off. A host thread that is not a game thread and
calls the kernel stops the program, so a slip shows at once. The 3DS's sound library runs threads of its own at their
own priorities. When those are ported they join the scheduler like the Prepare Thread, started through the host table.

**File reads are instant.** A read of the player's RomFS returns in the same step, with no switch of thread. The 3DS's
reads took as long as the card took, and the order in which other threads ran meanwhile was never fixed. One
consequence: anything that advances once per frame during a load (the frame counter, per-frame random draws, music
ramps) advances zero frames for us. That is one valid outcome among the 3DS's many, not a departure, but players and
speedrunners may ask about it. No known trick depends on a load's length (none known to us; not checked with players).

**nn::os's locks, semaphores and queues** (`src/game/sdk/os_sync.h`) are ported as the game's code has them: the same
words, changed in the same steps, waiting and waking through the arbiter.
- `CriticalSection`, 0xC bytes: the counter is 1 when free and -(1 + n) when held with n waiting.
  0x0010C0C0, 0x0010BFD4 and 0x0010BFFC enter; 0x0010C160 and 0x0010A938 leave; 0x0010DEB0 initializes.
  sead's critical section (`src/game/sead/critical_section.h`) holds one at +0x10 and locks through it.
- `LightSemaphore`, 8 bytes: 0x003CD7B4 acquires; 0x003CD868 releases, clamped to its most.
- `BlockingQueue`, 0x34 bytes, in sead's message queue at +4: 0x001103B0 initializes; 0x00676328, 0x0067660C,
  0x00676478 and 0x006763A8 send and jam, with and without waiting; 0x0067629C and 0x00676530 receive.
  The index arithmetic is 0x00110710's unsigned remainder.

The 3DS's exclusive loads and stores need no counterpart: one game thread runs at a time, and the core changes hands
under the kernel's mutex, which also orders memory. A lock's owner is the holding thread's identity (the 3DS keeps its
TLS address there; the test writes that address).

**The Prepare Thread** (0x0049BBCC) sets itself as the running thread (0x0010EDBC), asks its id (+0x74), marks itself
started (+0x78 = 1), runs 0x0049BCB8 and marks itself ended (3). 0x0049BCB8 receives a message (waiting: +0x6C is 0)
until it gets the quit message (+0x70), and hands each other one to `calc` (slot +0x3C). The `DelegateThread`'s calc
invokes its delegate, the task manager's 0x0049E3C8: 1. under the manager's lock, it takes the first task of list 0; 2.
it makes the task's heap current, when the task has one; 3. it calls the task's prepare (slot +0x28); 4. it finds the
task's request in the pool; 5. it adjusts the task's heap in each root heap the request asks for (0x0049F9C8); 6. it
sets the task's state to 2, restores the heap and yields (0x00106388).

Quitting (0x0049BC70) marks the thread told to quit (2) and sends the quit message, jammed at the front or pushed at the
back, waiting for room. `waitDone` (0x0049BE50) waits for the thread's end and marks it waited for (4); slot +0x24
(0x0049BC44) does both, and slot +0x20 (0x0049BC38) calls slot +0x24.

The task manager's change of state (0x0049DA04) holds the manager's lock throughout. For state 1 it files the task in
list 0 (0x0049D0D8, before the first task of lower priority, +0x61) and then sends message 1 without waiting. The thread
is below the caller, so the send only queues the message; the caller unlocks and goes on. The thread first runs when the
main thread next waits (in the game, its first sleep or yield in slot +0x58's loop, not ported yet), takes the message,
takes the manager's lock and runs the prepare. Ours does the same in the same order, because the scheduler and the lock
are the 3DS's.

What it reaches that is not ported yet stops with its address:
- the parts of the task root's prepare (0x004ECA48, ALBW-143) still not ported: the stop inside TaskRender's prepare
  (after the light singleton, at 0x0050450C) and what follows it (docs/render-task.md);
- the resource manager's list walk (0x0049F6F4).

**The test** (`startup_prepare_thread`, in `tests/differential/test_startup.py`) runs the original with the 3DS's kernel
modelled in the harness (`tests/objects/ctr_kernel.py`): the same rules as `kernel.cpp`, each thread's registers swapped
in and out of Unicorn, a TLS block per thread. The original's own nn::os code runs; the harness answers only svcs 0x0A,
0x22 and 0x24. After the run, each case drives the thread and the first task, and compares the run's blocks after every
operation; the main thread sleeps or yields (0x00106394) to let the thread run: - messages, some of them refused; - quitting at the front and the back, and waiting for the end once, twice,
or before any quit (a hang); - changes of state, from each state to each, including the thread taking the task at once;
- a request found or missing, and heap adjustments asked for, with and without a size, twice; - insertion of tasks of
equal and different priorities; - the queue filled while the thread waits for the manager's lock, a send refused, and a
waiting send that hangs.

A stop on one side must be the same stop on the other: a fault at the same address, the same function not ported, or the
hang. The branches no case reaches are listed in the test with their reasons.

`ctr_kernel.Kernel(uc, main_tls)` is meant to be reused, for ALBW-134's survey to run the original past the run:
- `create(...)` from the hook of nn::os's thread start;
- `svc(number)` from the interrupt hook;
- `thread_exit()` from a hook at the address a started thread returns to.

### Stops and their exit codes

A deliberate stop prints one line to stderr, flushes stdout and stderr, and ends the program with `std::_Exit` and a
fixed code (`src/game/common/not_ported.h`). It never calls `abort()` or raises a signal. A program that dies by a
signal on macOS leaves a crash report in `~/Library/Logs/DiagnosticReports` and can show a crash dialog; one that
exits with a code leaves neither.

| Code | Stop | Line on stderr |
|---|---|---|
| 90 | `albw::notPorted`: the original's function is not ported yet | `the original's function at 0x… is not ported yet` |
| 90 | `albw::notJoined`: ours has it, in a form the caller is not joined to yet | `what is at 0x… is there, but what asks for it is not joined to it yet` |
| 91 | `albw::originalFaults`: the original faults here (FIX (A)) | `the original faults at 0x… here: <what>` |
| 92 | `albw::sdk::panic`: the game's own fatal stop (nn::dbg's panic, 0x0010A98C) | `the game stopped: <what> (result 0x…)` |
| 93 | a test program faulted (`tests/native/quiet_faults.h`) | `the test program faulted: <signal> [at 0x…]` |
| 94 | `albw::sdk::kernel`: every game thread waits with no timeout, where the 3DS would hang ("Threads") | `every game thread is waiting with no timeout: the 3DS would hang here` |
| 95 | `albw::noLibrary`: the game called a library or SDK function through a platform interface with no library set (the sound and input libraries, Play Coins, the ROM and save file systems); the function itself may be ported or replaced | `no <library> set: the game's call to 0x… has nothing to answer it` |

Before `notPorted`, `notJoined`, `noLibrary` or `originalFaults` ends the program it calls the stop hook (`albw::setStopHook`), if one is set; the game sets none. The
tests' program sets one that prints the line of an op that reads what was made up to the stop
(`tests/objects/startup_cli.cpp`, 'rpwire' in `tests/objects/startup_render.py`) and returns, so the stop's frames
are left as they are, as on the original's side, and nothing is unwound.

The tests that expect a stop check the code and the line:
- `startup_chain` wants 91 and the faulting address for each case where the original faults.
- `startup_prepare_thread` wants 90 and the function's address where the original reaches a function ours has not ported,
  and 94 where the original's threads all wait.
- `quiet_faults` builds a small program and ends it each way: the five stops, a write through null, and a raised SIGBUS,
  SIGFPE, SIGILL and SIGABRT. On macOS it also checks that no crash report appears for that program.

Code 93 is for the test programs that the differential tests start as child processes to run game code or the
original's code, which can really fault. These are the eleven `*_cli` programs:
- `startup_cli`, `objects_cli` and `heap_cli` (tests/objects);
- `upstream_cli` (tests/upstream);
- `leaf_cli`, `bounty_cli`, `game_sine_cli`, `projection_cli`, `seq_math_cli`, `texcoord_cli` and `viewport_cli`
  (tests/assets).

They catch SIGSEGV, SIGBUS, SIGFPE, SIGILL and SIGABRT (a failed assert, an uncaught exception).
The handler names the signal and, for a fault, the address, then exits with 93, which the runner reports as a failure.
The handler runs on a 64 KB stack of its own (`sigaltstack`, `SA_ONSTACK`, kept for the program's life, the calling thread's), so a
stack overflow's SIGSEGV is caught too; without it the program would die by the signal and the system would write a crash report.
It does not flush stdout, because stdio is not safe to call in a signal handler. Only answers the program flushed
before the fault are kept.
`upstream_cli` keeps its own handler around each call, so a call that faults on memory answers `fault`, and the next
call runs. Outside a call, it falls back to the code-93 handler.

The platform test programs (every `tests/*/*_tests.cpp` with a `main`, 44 of them) install the same handler: a real bug in the
code they test must fail its test, not write a crash report. The runners that build with sanitizers (`test_sound.py`,
`test_sequencer.py`) set `ASAN_OPTIONS` and `UBSAN_OPTIONS` to `abort_on_error=0:exitcode=93`: on macOS the default is
`abort_on_error=1`, so a finding ends in `abort()`, a crash report and maybe a dialog; with these options the finding's
report still goes to stderr and the program exits with 93.

The game program itself installs no handler: a real bug in it still crashes, as it should.

## Read-only data

The read-only and data segments hold code addresses (41,227 and 419 words equal a function's start), data addresses (1,002
and 1,322 point into the game's data) and numbers (`docs/64bit.md`). The rule for each word is what it points at:

- **A code address** (a function start in the inventory): the table it sits in is code. Vtables become C++ virtuals. A
  handler table becomes an array of function pointers, or of member-function pointers, written in our source as its
  functions are ported, each entry with its 3DS address in a comment.
- **Anything else** (numbers, strings, and tables of addresses of data): game data. It is read at run time from the
  player's own `code.bin` (`src/platform/fs/code_bin.h` loads and checks it) and never committed. A table of addresses of
  data is resolved at run time against the loaded image: an address becomes a pointer into that image's copy of the read-only
  data, made once at load, never by adding a base to a word on each use.
- **Reads from the image go through one reader** that puts each word together a byte at a time, so the host's byte order
  doesn't matter. The sound sequencer already reads its attack-rate table from `code.bin`, but by `memcpy`
  (`src/platform/audio/sequencer.cpp:73`, a follow-up below).
- **A string the code names** (a heap's name, a file path) stays a literal in our source, as in upstream's matched
  sources. A long table of text or names is data.

### The game's tables from code.bin

`albw::GameTables` (src/game/common/game_tables.h) is the one place the game's own tables read from the loaded
`code.bin` live. The platform layer fills it once from the player's ExeFS code (the reader behind note #845), and the
tests from `ALBW_CODE_BIN`; each word is put together a byte at a time. Code that needs a table reads it there, and with
none loaded the program stops. Nothing copied from the game's bytes goes in git (decision #876): a table may be in our
source only when our code computes it (a ported static initializer or a formula) and a test shows it matches the
original bit for bit. It holds sead's atan table (0x006C53D8, ALBW-150), its sine and cosine table (0x006C3AB8, 256 rows) and nn::snd's reverb's default filter sizes
(0x00716150, three words), which the game's DSP reverb and the platform's mixer both read (ALBW-151), and the effect
library's 71 lists of unit points (the table at 0x00716338 into the block at 0x006B4D88), which particle shapes 5 and 6
read (docs/effects.md, "The shapes"), and the two tables that turn a stage file's entry into an actor (0x0069E248 and
what 0x003C5604 fills, read from its literal pools: docs/stages.md, "How an entry becomes an actor"). It lives in its
own small library, `albw_tables`, with the program's stops (not_ported.cpp), so the game and the platform layer share
it. The viewer fills it when it reads the dump's code.bin, before it builds its sound player; test programs fill it
through tests/objects/game_tables_env.h.

The float library's tables (2/pi's bits, 16 log2(1 + i/16), 2^(i/16)) are computed instead: src/crt/arm_mathf_tables.h
works them out from their formulas with exact integer arithmetic, and the mathf_tables test compares every word with
code.bin (docs/arm-arithmetic.md). What else in src/ was checked (ALBW-151):
- 0x005A8630 and 0x005A8AD0, the static initializers that fill the math library's constant vectors and matrices
  (0x007152D0 to 0x007A97A0, and 0x00725984 to 0x007A94B8), load only 0.0f, 1.0f, 0.0 and 1.0 from their pools and the
  immediates 0, 1 and -1. kIdentity007A96F0 (sound_parts.cpp) is the 3x4 identity 0x005A8630 stores at 0x005A8708 to
  0x005A8738, and needs no table.
- The cpu_effects filter sizes are the immediates the static initializers 0x005B9764 and 0x005B9780 store.

## Files whose loaders write addresses in place

The game's own file loaders are never ported as they are. Our native readers read each format into native structs:

- **BCH** writes 32-bit addresses into the loaded file in place (`docs/64bit-evidence.md`, section 4). The
  renderer's reader (`src/platform/assets/bch*.cpp`) reads it by offset into native structs. The game's own loader
  (`0x00233F4C`, ported in part) leaves the file as read and keeps each relocated word as a record of the part and
  offset it names (`BchRelocation`, docs/bch.md, "In native objects"); the code after it reads pointers through
  those records, and the tests write the original's words from them (tests/objects/bch_image.h).
- **The other formats we read:** BYAML, CTPK, FFNT, FLYT and its animations, FLIM, MSBT, MSBP, the regions and stages
  files, and the sound archives and banks. Each has a native reader in `src/platform/assets` or `src/platform/audio`.
- **What the original's loaders do:** SARC keeps offsets, and FLIM and FFNT are read by offset. Whether the original's
  BYAML, FLYT, MSBT and audio loaders write addresses in place: not checked. It doesn't matter here, since none of them is
  ported as is.
- **Formats the game loads that we have no reader for yet**: the full list is not
  checked. Each gets a native reader when the code that loads it is ported.

## Testing across two layouts

The original runs in Unicorn on objects in the 3DS layout; ours runs on native objects. A converter for each class, written
by hand with the class, copies between the two (`tests/objects/`):

- **`objtest::Image`** holds pieces of the original's memory at their 3DS addresses. Words are put together a byte at a time.
- **`objtest::PtrMap`** pairs each original object's 3DS address with our native object. A native object made during the
  call takes the 3DS address its heap's bookkeeping gave it (the heap's numbers; nothing is dereferenced through them).
- **A converter** (`tests/objects/convert_demo.cpp`) reads each declared member at its 3DS offset into the native object,
  pointers through the map, and writes it back after the call:
  - A pointer to a polymorphic class is converted by the vtable word it points at: 0x006E8AFC gives a `DemoCommandType34`.
  - A container converts only its live elements; the words past them stay as the image had them.
  - An object the call made is found through its heap's blocks.
  - A member a converter doesn't declare is never touched, so the whole of every piece is compared after the call.
    Anything the original writes and ours doesn't (or the reverse) shows, whichever member it falls in.
- **Stand-ins** take the place of what isn't ported yet. On the original's side they are Unicorn hooks on a `bx lr` in
  scratch code; on ours they are classes in the tests. A command class under a made-up vtable (`objtest::TestCommand`)
  records the order it ran in and the demo it was given, so the virtual call is seen to reach the right object with the
  right argument. The heaps are real (ALBW-110): the original's are made by its own create and ours by ours, and the
  converter writes our heap's lists and headers back (`store_exp_heap`).
- **Coverage** is measured as in the leaf tests: every instruction of each original function, and both outcomes of every
  condition, across the cases. A waiver names its instruction and the reason.
- **Floats** are compared by their bits.
- **The tests' CLI** (`tests/objects/objects_cli.cpp`) builds with the classes it tests, through the shared ledger like
  every other test.

## How upstream's matched code is used

Upstream's matched sources are the reference for what each function does: its control flow, constants and calls, checked
against the machine code. A function that reaches a game object is rewritten by hand to the native class's named members
(#837). Counted from `tools/pointer_layout.py`'s measure of the native build (`docs/64bit.md`: 18,919 functions, 1,854.2 KB
compiled), by its class and by whether any function in the source takes a pointer:

| Upstream's code | Functions | KB | Under native objects |
|---|---:|---:|---|
| free, no pointer parameter | 2,340 | 61.5 | runs unchanged (with scalar globals by name, #846) |
| free, a pointer parameter | 5,520 | 246.4 | unchanged when the pointer is to a struct of scalars (vectors, matrices); rewritten when it reaches a game object by offset. The split is not checked; the atlas (ALBW-109) shows it per class |
| casts | 932 | 113.9 | rewritten: each integer holding an address becomes a pointer |
| layout | 10,127 | 1,432.4 | rewritten to native classes |

A free function that reaches an object by a raw offset is the risk the classes cannot see (`docs/64bit.md`). The prototype
has two: 0x0055EC28 (`*(u32*)(p + 0x23F8) = 2`) and 0x0054F504 (a byte at +0x2402). Both were linked unchanged in ALBW-88,
which is right only while the object is laid out as on the 3DS. Once their class (`Demo`) is native, they are its commands'
`run` methods, and the linked forms serve nothing native. So once a class is native, a linked function that reaches it by
offset is rewritten with it. The two stay counted under ALBW-88.

A function rewritten into a native class doesn't replace upstream's object in `albw_game`: the signatures differ
(`shared/hand_ported.tsv` is for drop-in replacements with upstream's signature). Its native form lives in `src/game/<area>/`.

## Built to last (#848)

The owner, 2026-12-16: "in 50 years, when we've moved to 256 bit systems or whatever, itll be easy to port". So game code follows
these rules:

1. **No assumption about the size of a pointer or of `long`, or about byte order.** Data from the 3DS is put together a
   byte at a time. Nothing stores a pointer in an integer.
2. **Fixed-width integers only where the game's own arithmetic has that width.** A counter the game keeps in 32 bits is
   `int32_t`; a host size or count is `std::size_t` or `int`.
3. **No intrinsics, inline assembly or compiler extensions in game code**, only standard C++.
4. **The 3DS's quirks are expressed in plain C++ in `src/crt`.** The prototype adds `albw_s32_add` (`src/crt/arm_int.h`),
   a 32-bit wrapping add, rather than relying on `-fwrapv`. A signed divide or remainder goes through `albw_s32_divmod` (the
   runtime's 0x001104E4: a divisor of 0 gives the quotient 0 and the dividend as the remainder, `INT32_MIN / -1` gives
   `INT32_MIN`), never C's `/` or `%` on a value that can be 0 or -1.
5. **The float mode is set in one place**, `float_mode.h` (`src/platform/system/float_mode.h`).
6. **IEEE 754 single precision is the only assumption about floats.**

The prototype follows them. There are no pointer casts. Its only fixed-width integers are the game's own (`int32_t ptrNum`,
`uint8_t m2403`, `uint32_t` 3DS sizes and addresses inside the allocator's bookkeeping). The test image is built byte by
byte. It uses no extension and no intrinsic, and builds as C++14. The one assumption it states is the two's-complement
conversion in `albw_s32_add`, which C++20 defines.

Existing code that breaks a rule, to fix in later stories (not fixed here):

- **`-fwrapv`** (`shared/game_flags.txt`). Upstream's sources and the hand ports' builds rely on the compiler wrapping signed
  overflow. The wrapping adds that matter go through `src/crt` helpers as code is rewritten.
- **`-fms-extensions` and `src/crt/armcc_compat.h`** (armcc's keywords, `__declspec`, `__forceinline`): these build
  upstream's sources. The flag goes once no linked source needs it. `armcc_compat.h`'s `__return_address()` cuts a host
  pointer to 32 bits (`(uint32_t)(uintptr_t)__builtin_return_address(0)`).
- **`-fdenormal-fp-math=preserve-sign`** (`shared/game_flags.txt`): a compiler-specific promise about the float mode, kept
  in the build flags rather than in `float_mode.h`.
- **The float mode's register access** (inline assembly for FPCR on ARM64, `_mm_getcsr` on x86-64) sits in
  `src/crt/arm_float.h`, a header game code includes. It belongs behind `float_mode.h`. That code also stops the build on
  any other CPU (`#error`).
- **Hand ports that take a 3DS-layout object as a byte buffer** and read members by offset with `memcpy` into host
  integers: a layout assumption and a byte-order assumption at once. They are `src/game/common/bit_flags.cpp`,
  `src/game/input/button_repeat.cpp` (+0xF8), `src/game/player/frame_times.cpp`, `src/game/engine/fading_wave.cpp`,
  `projection_math.cpp`, `texcoord_math.cpp` and `viewport_math.cpp`. Each becomes a member of its native class (or a
  struct of scalars) when that class is ported.
- **The sound sequencer** reads a table from `code.bin` with `memcpy` into host words
  (`src/platform/audio/sequencer.cpp:73`), which assumes a little-endian host. It should go through the byte-order-safe
  reader proposed above.
- **Platform code:** `src/platform/gfx/shader/shader_disasm.cpp` uses `__attribute__((format))`. Platform code is not game
  code, but the same rule would remove it.

Not looked at for these rules: the rest of `src/platform`, and `src/apps`.

## The prototype

The demo (cutscene) system's command queue. The demo object (`Demo`, its instance at 0x0070A210) builds its commands on
its own heap ("DemoCommandHeap", +0x20) and queues them in a `sead::PtrArray` (+0x18B4). Each command is its own class,
with one virtual function, `run` (slot 0): about 45 classes are built by the factories around 0x004B0DB4 to 0x004B7460.
When the queue is emptied, only the commands of types 0x2D and 0x35 run. Written natively under these rules:

| Address | Bytes | Native | Upstream |
|---|---:|---|---|
| 0x004B086C | 144 | `albw::Demo::discardQueuedCommands` | unmatched: decompiled by hand |
| 0x004B4914 | 160 | `albw::Demo::queueCommandType34` | unmatched: decompiled by hand |
| 0x0048C378 | 100 | `sead::PtrArrayImpl::insert` | matched (the casts class) |
| 0x0010BAB4 | 60 | `sead::allocFromCurrentHeap` (`operator new(u32)`) | matched (layout) |
| 0x0010DB90 | 32 | `sead::HeapMgr::getCurrentHeap` | matched (layout) |
| 0x0010983C | 44 | `sead::HeapMgr::setCurrentHeap_` | matched (layout) |
| 0x0010E294 | 16 | a `thread_local` (`sead::ThreadMgr::getCurrentThread`) | a replacement, counted apart |
| 0x0055EC28, 0x0054F504 | 36 | `DemoCommandType34::run`, `DemoCommandType35::run` | linked in ALBW-88, counted there |

Six functions, 540 bytes (0.53 KB, `tools/port_progress.py --stories`), are counted in `docs/ported.tsv` under ALBW-104.

It shows:

- **Classes**, with members at their offsets: `DemoCommand` (`time` +0x04, `type` +0x08), `Demo`, `sead::Thread`.
- **A pointer member and a container of pointers:** `Demo::commandHeap`, and `Demo::commands`, a `sead::PtrArray` of
  `DemoCommand*`.
- **A pointer global:** `Demo::sInstance`.
- **A virtual call:** `command->run(*demo)`, dispatched by the object's class whatever its type number says.
- **An allocation charged at the 3DS size** (0xC) to the demo's heap through the real `operator new` and the current-heap
  code. A full heap queues a null command, as on the 3DS; a full queue drops the command it built, which stays in the
  heap, as on the 3DS.

The tests (`tests/differential/test_native_objects.py`), through the shared ledger:

| Test | Original functions | Cases | Result |
|---|---|---:|---|
| `native_objects_ptr_array_insert` | 0x0048C378 | 160 | 162 checks, 0 failed |
| `native_objects_demo_discard` | 0x004B086C, 0x0055EC28, 0x0054F504 | 121 | 123 checks, 0 failed |
| `native_objects_demo_queue34` | 0x004B4914, 0x0010BAB4, 0x0010DB90, 0x0010983C, 0x0010E294 | 120 | 122 checks, 0 failed |

One waiver: 0x004B08AC, `popBack`'s own test for an empty queue, which the loop has always just answered.

Breaks:

- `insert` moving one element too few: 16 of 162 checks failed.
- `discardQueuedCommands` not running type 0x35: 23 of 123 failed.
- `operator new` asking for alignment 8 instead of 4: 35 of 122 failed (the blocks given, their 3DS addresses and the
  commands built at them).
- The converter of `Demo` not writing `m2402` back: every case that ran a type-0x35 command failed at +0x2402. The
  whole-memory compare catches a member a converter forgets.

## The engine singleton and the boot records (ALBW-136)

The root task's prepare makes the engine singleton first (`0x0014A834`, `EngineSingleton` in `src/game/app/engine_singleton.h`: 0x1144 bytes in a heap of its own, with a block of 0x10000 bytes taken from the current heap, two names and two listeners). Its two names (`0x00297C44`, `BootLocale`) start as the region "JP" and the language "JP_Japanese"; the boot records read them when they build their paths. The singleton's second listener is put in the engine's list at `0x0079DB94`, the first stays out of it; both leave the list when the singleton is destroyed (`0x00688938`, `0x00688A00`), directly or through its heap.

`ResourceRoot::makeBootRecord` (`0x001E06D0`) makes one record by its number, 0 to 4: 0 and 1 look for the file in the region's and the language's folders, 2 and 4 in "Archive/", 3 in the language's folder and only when the file device says the file exists (otherwise nothing is made). Number 4 makes the archive's heap and then goes on in a sub-heap named for it. `makeRecord` (`0x001E1228`) reads the file into a buffer from the heap (the largest it can give, when that is over 0x50000 bytes) through a factory built on its stack, with the root's lock held and the current heap set; the resource manager's `load` (`0x0048BB48`) hands it to the factory's slot +0x14, and the record's name is then copied into the record (at most as many characters as it has room for).

The factory's loader into a given resource (slot +0x14, `0x0049A690`) and the archive, decompressor and "arc" device it reaches are ported since ALBW-186 (docs/file-devices.md, "The boot archives"); `startup_boot` runs records 2 and 4 through the whole load and `startup_archive` compares the records made. Nothing in this story creates the object at `0x006F7024` or opens the sound archive.

## The resource root's load (ALBW-164)

`ResourceRoot::load` (`0x001E1EDC`) is how the game asks for a named resource: 30 places call it (shaders, lighting
tables, scene files, message lists). It gives a `NamedResource` (vtable `0x006C7C18`, 0xB4 bytes: sead's resource
base, a 128-character name at +0x24 and two bytes at +0xB0 and +0xB1) or null. In order:

1. **Already loaded?** When the argument's bytes +0x37 and +0x38 are both 0, the root's slots are searched for a
   resource of that name (`findResource`, `0x001E1064`, in the current slot), and one found is given back at once.
   The search compares names as SafeString's `==` does (`0x00437144`). A slot number of -1 is the current slot and
   7 is every slot in turn (each slot's search stops at its first match). Otherwise, when the slot has resources but
   not this one, the search goes on in a fall-back slot, as long as that slot has resources: 1 falls back to 0; 2
   to 1, then 0; 4 and 5 to 2, then 1, then 0. A slot with no resources gives null at once, with no fall-back.
2. **The path** becomes "<archive name>/<path>" (the argument's +0x2C, usually "World").
3. **The device.** A device given at +0x24 is kept; when it is a boot record's archive (+0xE4 of a record), the
   resource remembers that record's number. With none given, a negative +0x35 means the 'any' device; otherwise the
   records are tried from number +0x35 down to 0, and the first whose archive has the file (`0x00489CE0`, the
   device's slot +0x4C) is used, or the 'any' device when none has it. The 'any' device always counts as record -1.
4. **The heaps.** A slot number +0x34 below 7 takes that slot's heap for both of the argument's heaps (a negative
   one takes slot 0's heap, but its own number is what the resource remembers). With 7, a heap not given is the
   current slot's heap, and the resource remembers the current slot.
5. **Through an archive**, unless +0x37 is set, the load runs without the root's lock, and the argument's second heap
   and +0x18 are cleared. Through the 'any' device the lock is held.
6. **The factory**: the argument's, or one the load builds on its stack (`NamedResourceFactory`, vtable
   `0x006F6E6C`, which makes a bare named resource). The manager's load without a buffer (`0x0048BA30`) calls its slot
   +0x10, with the argument's heap made current meanwhile. That slot is the factory loader `0x0049A778` for every
   factory the game has (next section).
7. **What comes back** is kept only when it is a named resource (the original's type check, here dynamic_cast). Its
   name becomes the path as given (not the archive's path, cut to 127 characters), +0xB0 the slot and +0xB1 the
   record. It joins the slot's resources when +0x38 is 0, the record is -1 or above, the slot is below 7 (a
   negative one is slot 0) and the slot has room.

`findDevice` (`0x001E2444`) answers which device has "World/<name>": record `index`'s archive when that record
exists (asked without the lock), otherwise the 'any' device (asked under the lock); null when the device says no.
The render manager's named load (`0x00504D48`) goes through `load` and keeps what it gets only when it is a .bch
resource (`BchResource`, built on the named resource by `0x00234700`).

`startup_resource_load` drives all three on both sides with the test's own factory, resources and archive devices,
which stand in for the factory loader and the archives (tests/objects/startup_resload.py).

A load given no device goes through the file-device manager, which reads a path's drive up to its first ':' but
strips it only at "://": "dev:x" reaches the device "dev" as "dev:x", "dev://x" as "x". A path whose drive no
device has still has its drive stripped into the manager's string, and the load gives null ("The factory loader").

## The factory loader (ALBW-169)

Every factory's slot +0x10 is the same function, `0x0049A778` (`ResourceFactory::create_`). It:

1. **Makes an empty resource** through the factory's slot +0x1C (`newResource_`), in the argument's heap (+0x08; the
   current heap when null) at its alignment (+0x10). Null when the heap has no room, and the load gives null.
   - The load's own factory (`0x00689240`): a `NamedResource`, 0xB4 bytes (sead's resource base `0x0048FB4C`, a
     128-character name, the slot byte 7 and the record byte -1).
   - The .bch factory (`0x006893EC`): a `BchResource`, 0x120 bytes (`0x00234700`): a named resource, then a disposer
     at +0xB4 that joins the current heap, then words its parser fills.
   - The .ctpk factory (`0x00689420`): a `CtpkResource`, 0xC4 bytes, its block cleared first.
   - The manager's default factory (`0x00689544`): the bare resource base, 0x24 bytes.
2. **Reads the file** with a `FileDevice::LoadArg` built on its stack: the path, the argument's buffer and size (+0x18,
   +0x1C), the heap to read into (the argument's second heap, +0x0C), the alignment (+0x14 when not 0; otherwise the
   resource's own, slot +0x14, which is 4 for every resource here, negative when the resource's alignment is), and
   +0x28. Through the argument's device (+0x24) when it has one (`0x00489F08`: nothing when the device allows no
   access, otherwise its slot +0x28), else through the file-device manager (`0x0048E4B4`).
3. **Without bytes**, the resource is deleted (slot +0x0C) and the load gives null.
4. **With bytes**, the resource takes them (+0x14), the size read (+0x18), the read's word at +0x20 (+0x1C) and
   whether the bytes go back to their heap with it (bit 0 of +0x20); then its slot +0x18 builds it from the bytes, in
   the argument's heap. The named and bare resources' slot +0x18 does nothing; the .bch resource's places and
   prepares the file (`0x00233F4C`, docs/bch.md) and stops at its shader set-up; the .ctpk resource's gives each
   texture its units and GPU commands (`0x0023480C`, docs/texture-files.md). A resource that has bytes
   already is given back as it is; none does, since every slot +0x1C makes one without.

A resource's delete (`0x0048FB80` for the base, the same code at `0x0058FA4C` and `0x00234A44`; `0x002347C8` for a
.bch resource, which first lets its disposer go) gives the bytes back to their heap when its bit 0 says so
(`0x0048FBB4`), then its own block. `LoadedResource::destroy` does both through the destructors.

**The file-device manager's read** (`0x0048E4B4`) finds the device from the path (`0x0057E2F8`): the text before
the path's first ':' is a drive (`0x0049B1BC`), looked for among the mounted devices by name (`0x0057E254`); a path
with no ':' goes to the default device (the main device, "main"). The device is given the path after its first
"://" (`0x0049B2D0`), or the whole path when it has none, in a 256-byte string: "dev:a.bch" goes to the device
"dev" as "dev:a.bch", and "dev://a.bch" as "a.bch". The path without its drive is written even when no device has
that drive. The three words the device's read gives back are copied into the caller's `LoadArg`. The search
(`0x006919D8`, `findIndex`) is the first place a text starts, as `rfind` is the last.

The devices' reads are ported since ALBW-172 (docs/file-devices.md): the base, main and "ctr" devices' read
(`0x00489D04`) and the 'any' device's (`0x0048C5C0`), with the "ctr" device's work over the player's dump. The main
device's slots forward to its "ctr" device since ALBW-186. `startup_resource_load` runs the loader through the resource root's load
and on its own, with the test's own archive devices and the 'any' device over the dump, and compares every block it
makes byte for byte.

## Follow-ups

- **The start-up past the run's call** and the rest listed under "The start-up", Next.
- **operator delete** (0x0058FA08) frees through the heap holding the pointer (findContainHeap, then free), for the
  story that brings in the first game class freed with `delete`.
- **ALBW-109:** `tools/ref.py` and `tools/field_atlas.py`, the per-class evidence.
- **The start-up initializer 0x005A8AD0** (1,440 bytes, unmatched, writes 956 bytes across many globals). It is what keeps
  0x0048F338 out of the second upstream batch (`docs/upstream-linked.md`); a later batch story.
- **The #848 list above**, each in the story that rewrites the code it names.
- **A shared, byte-order-safe reader** of numbers and tables in `code.bin`, used by game code and the sequencer.

## Not checked

- What the zero words inside some vtables stand for, and whether any class has a second vtable (multiple inheritance).
- Whether the game sorts, hashes or compares objects by address.
- Of the free functions with a pointer parameter, how many reach game objects rather than structs of scalars.
- The RomFS work size the original asks for at start-up (0x0010D0F4, worked out from the RomFS); ours stands in 0x1000.
- The names of the two framework classes between sead's and the game's, of the "ctr" device's classes, and of the
  resource manager's second and third lists.
- The root heap's size on a console (0x3850000 worked out from the exheader, the kernel's own figure not read) and the
  device memory's address (0x14000000 on our side).
- Whether the game ever empties a heap that adjust shrank to its own object.
- The bank byte (+0x10) of the VRAM slots' regions 0x0010A714 makes: it is left as the heap's memory was, and only slot 0's
  are written by the carve. Ours starts at 0; the test clears device memory, so it compares equal there. Whether the game
  reads it for slots 1 to 6 before writing it is not checked.
- What the singletons at 0x007125B0 and 0x00712588 are for, and what the 167 places that read the struct at 0x00712468
  do with its +8.
- Which formats the game loads that we have no native reader for.
- What the game calls `Demo` and its commands, and what types 0x34 and 0x35 do in play. Type 0x34 sets +0x23F8 to 2,
  type 0x35 sets +0x2402 to 1, and emptying the queue sets +0x2403 to 1.
- The class of type 0x2D (the tests use their own command class for it).
- Windows and Linux builds of the prototype's tests (built and run on the Mac only).
