# The replacement list: the 3DS system functions the game calls, and what takes their place

For ALBW-32. This is the list our platform layer is planned from (the system services, graphics, sound and input epics).
The table is `shared/platform_replacements.tsv` (849 rows, one per system-layer function). `tools/replacement_list.py`
rebuilds it. Everything here is addresses, names and counts: no game bytes, and none of albw-native's code or text.
albw-native's `native/sdk/*.md` and `native/SDK_AREAS.md` were read as the guide to what each function means, and the
meaning is restated in our own words. Where I rely on them, the claim says so. "Not checked" marks what I did not read.

## 1. The boundary, in one page

The game's own code never talks to the console's hardware. It goes through a vendor library (the SDK: nn::os, nn::fs,
nn::snd, nngx and others), and the library goes through two kernel doors: kernel calls (`svc`) and messages to system
services (an `svc` called SendSyncRequest, with a command header written to the thread's message area). There are three
layers, top to bottom:

1. **Game and engine code**: decompiled, stays decompiled, play-identical.
2. **The SDK's public functions**: what game code calls (a thread, a lock, open a file, set a voice's volume, run a GPU
   command list). This is **the boundary**.
3. **Below it**: the SDK's own internals, the one-function-per-command message stubs and the `svc` wrappers. Nothing of
   it is emulated and none of it survives. It is not replaced one for one; it goes away with the function above it.

**The rule for our platform layer: replace layer 2, delete layer 3, leave layer 1 alone.** A function is on the
boundary when something outside the system layer calls it (a call edge) or takes its address (a function-table entry).
Of the 849 rows, **506 are boundary rows**, reached by 7,256 call edges from game or engine code. The other 343 are
internal: only other system-layer functions call them, so they disappear with their callers.

Counts by area (boundary rows, then call edges from outside the system layer; the rows come from the call graph, so
a "call" is an edge in `edges.txt`, and repeated edges are repeated calls):

| area | rows | boundary | calls from game | rows with confidence `high` | replaced by |
|---|---:|---:|---:|---:|---|
| threads, locks, events (`os-threads/sync`) | 139 | 96 | 602 | 57 | C++ standard library, plus our scheduling rule (section 4) |
| GPU and display (`gsp/graphics`) | 136 | 82 | 494 | 35 | our renderer, SDL3 window and vsync |
| applet manager (`apt`) | 107 | 47 | 95 | 25 | stand-in: always foreground |
| other system services (`system-other`) | 102 | 36 | 62 | 35 | stand-in: not available (mostly StreetPass) |
| files (`fs`) | 85 | 64 | 126 | 31 | our file layer on the C library |
| sound (`snd/dsp`) | 58 | 51 | 83 | 30 | our mixer, SDL3 audio |
| heap and memory (`os-memory/heap`) | 43 | 34 | 3,760 | 25 | stays decompiled (heap code); host memory under it |
| input (`hid`) | 40 | 15 | 17 | 7 | SDL3 gamepad, keyboard, mouse |
| time (`time`) | 36 | 19 | 15 | 11 | `std::chrono` |
| settings (`cfg`) | 33 | 12 | 19 | 13 | our config file |
| C library and compiler runtime (`crt/libc`) | 26 | 26 | 1,817 | 22 | the C library |
| fatal errors (`err`) | 12 | 4 | 21 | 6 | log, message, exit |
| Play Coins (`ptm/play-coins`) | 7 | 0 | 0 | 4 | our code, decision #802 |
| network daemon (`ndm`) | 5 | 0 | 0 | 1 | stand-in: not available |
| pedometer and power (`ptm`) | 1 | 1 | 1 | 0 | stand-in: not available |
| not placed (`unclassified`) | 19 | 19 | 144 | 3 | undecided, listed in section 7 |

`confidence` is `high` where the area rests on albw-native's high or medium label or on a role I could state from their
documentation or from the message stub (the `what_it_does` column says which; 724 rows end "role from area only").
**The table is firmer for the big picture than for any single row.** 370 of the 849 areas rest only on a sandwich: the
function sits between two labelled functions of one area. Another 83 rest on the nearest labelled address within 0x300
bytes. Those rows can include game code that the linker happened to place between SDK blocks (albw-native's own notes
say the SDK address blocks contain game code: `SDK_AREAS.md`, "Findings that change the plan", point 2). The
`confidence` column is `low` for all of them. A reviewer checking a row should read the function first.

### What counts as "the system layer" here

The inventory's 632 `sdk/system` rows, plus four groups of albw-native's areas that belong to the system boundary and
that the inventory files elsewhere (sound 50, heap and memory 26, C runtime 24, and its "other/unknown" group of 24,
which holds the fatal-error call and a few heavily called functions I could not place), plus **every function that holds a
kernel call** (`svc` instruction) according to my own scan of the player's `code.bin` (210 functions; 101 of them were
not in the inventory's `sdk/system`). The last group matters: it finds the IPC message stubs the inventory's evidence
chain missed, and it finds **13 functions of game or engine code that make a kernel call inline** (layer `game-inline-svc`).

Left out on purpose, because they do not touch the system and compile as ordinary code: albw-native's `math` (77
functions, 4,044 call sites there), `framework` (130), and `gfx-middleware` (90): Vec3 and matrix math, sead containers,
the model and animation library (`SDK_AREAS.md` counts). They need only a check for 32-bit assumptions (ALBW-22).

### The 13 game functions that call the kernel inline

They are game or engine code, not part of the SDK, so they stay decompiled, but each makes a time, wait or handle call
without going through an SDK function, so each needs a small rewrite to call our function instead (otherwise the
decompiled `svc` is dropped, as albw-native's `os.md` warns for the tick):

| address | what the kernel call is | notes |
|---|---|---|
| 0019AF4C, 004C4268 | system tick | albw-native's `os.md` says these seed the random number generator from the tick |
| 0025E25C, 00418588 | system tick | scene start; a profiler (per `os.md`; not read here) |
| 004960AC, 00496238, 004966D4, 0049A944, 0049ABAC, 0049AD58 | system tick | the engine's main loops and frame pacing; they sit next to the vblank logic (section 4) |
| 0040EAA4, 0049BAF8, 0049C008 | close handle, wait on one object | worker and sead::Thread teardown and join |

All thirteen were found by my svc scan; the role column is from `os.md`'s list of the same addresses and is not
independently read.

## 2. How the table was made (evidence)

- Function list and sizes: `docs/port-inventory.tsv` (the inventory), its `sdk/system` rows and their evidence.
- Areas: `shared/sdk_areas.tsv` (albw-native's labels, address, area and confidence only), then for unlabelled rows in
  this order: a service-name string the function uses, a nearby labelled function, the kernel calls it makes (a tick
  call is `time`; thread, event and handle calls are `os-threads/sync`; memory calls are `os-memory/heap`), and last the
  areas of the functions that call it or that it calls. `area_basis` records which rule decided each row.
- Calls: `analysis-output/edges.txt` (Ghidra's call graph from the player's own `code.bin`). One edge line is one call
  site; repeated lines are separate call sites. `game_callers` counts distinct calling functions, `game_call_sites`
  counts edge lines, `game_data_refs` counts function-table or data references from outside the system layer.
- Kernel calls and service-name strings: my own scan of the player's `code.bin` (not in the repository), in
  `tools/replacement_list.py`: every `svc` instruction, every literal-pool word that looks like a message header, and every
  literal naming a service. The kernel-call names are the public 3DS kernel's numbering; the thread, event, mutex,
  tick, handle and wait numbers (0x13 to 0x19, 0x22 to 0x28) agree with albw-native's `os.md`, the rest I did not
  cross-check against a second source.
- Meaning: albw-native's `os.md`, `memory.md`, `snd.md`, `SDK_AREAS.md` and the header comments of `gfx.c`, `fs.c`,
  `services.c`, `system.c` and `gr.c`, read as documentation and restated.

Columns of the table: `address`, `size`, `layer` (`sdk`; `sdk-svc` = a message stub or `svc` wrapper found by the scan;
`game-inline-svc`), `area`, `area_basis`, `confidence`, `game_callers`, `game_call_sites`, `game_data_refs`,
`internal_callers`, `boundary`, `svc` (kernel calls inside), `ipc_ids` (message command ids found, hex, no names where I
could not confirm one), `what_it_does`, `replaced_by` (`SDL3`, `stdlib`, `own`, `standin` = reports "not available",
`removed`, `keep` = stays decompiled, `undecided`) and `replacement` (one line).

## 3. The services the game opens

Service names found in the game's strings (my scan), with the policy for each. A name I searched for and did not find
is listed too, because "not found" is only worth saying when the search was run (searched: srv, fs, err, hid, ptm, apt,
cfg, gsp, dsp, ndm, cecd, plus ac, am, act, boss, frd, news, http, soc, ldr, nim, ns, pm, csnd, y2r, mic, ir, nwm, ssl, mcu,
cam, nfc, uds; names in that last group gave no hit).

| service | what it is for | replaced by |
|---|---|---|
| `srv:` | the service manager: asks for a session to another service | removed: a request always succeeds |
| `fs:USER` (and `fs:LDR` in a string) | files: the game's own RomFS, save data, shared extra data | our file layer (section 5) |
| `err:f` | show a fatal error | log, message, exit |
| `hid:USER`, `hid:SPVR` | buttons, circle pad, touch, motion | SDL3 input |
| `APT:U`, `APT:S` | the applet manager: foreground, home button, sleep, software keyboard | stand-in: always foreground; the keyboard applet becomes our own text entry (see unknown) |
| `cfg:u`, `cfg:s`, `cfg:i` | console settings: language, region, user name, parental controls | our config file |
| `ptm:u`, `ptm:s`, `ptm:sysm`, `ptm:gets`, `ptm:play` | pedometer, step history, power state, play history | not available, except the Play Coins rule (section 6) |
| `gsp::Gpu`, `gsp::Lcd` | the GPU command queue and the two screens' power and buffers | our renderer and window |
| `dsp::DSP` | the sound DSP | our mixer |
| `ndm:u` | the network daemon (suspend and resume of background networking) | stand-in: not available |
| `cecd:u`, `cecd:s` | StreetPass data | not available; built-in Shadow Links (section 6) |

`cam:u` is not among the strings; albw-native's `services.c` guesses a camera session ("probably cam:u") for one
unidentified service handle that the applet code talks to. I did not identify it. See section 7.

### Kernel calls the game's code makes (my scan)

28 distinct kernel call numbers occur, in 210 functions (rows with an `svc` in the table). By layer (inside the SDK /
message stubs and wrappers found by my scan / game or engine code): SendSyncRequest 61 / 52 / 0 (every message to a
service: no game code makes one itself); CloseHandle 21 / 19 / 3; GetSystemTick 9 / 3 / 10; WaitSynchronization1
8 / 5 / 1; SignalEvent 2 / 3 / 0; ClearEvent 2 / 3 / 0; ExitProcess 1 / 1 / 0; MapMemoryBlock 2, UnmapMemoryBlock 2; and
one function each for ControlMemory, CreateThread, ExitThread, SleepThread, GetThreadPriority, CreateMutex, ReleaseMutex,
CreateEvent, CreateMemoryBlock, CreateAddressArbiter, ArbitrateAddress, WaitSynchronizationN, DuplicateHandle,
ConnectToPort, GetProcessId, GetThreadId, GetResourceLimit, GetResourceLimitCurrentValues and Break. These are the
wrappers; the only game or engine code that makes a kernel call itself is the 13 functions above.

Twelve functions read the kernel's shared configuration pages at fixed addresses (`0x1FF80000`, `0x1FF81000`) through
literals, not through a call: 00102290, 001023F8, 00102470, 0010A98C, 003DB398, 003DBB7C, 003DE12C, 003DFCC8, 003E23F4,
003E27CC, 003E2B04, 00564688 (the last four for the 3D slider: docs/render-task.md, "The 3D slider"). 121 functions read
the thread-ID register (the pointer to thread-local storage), which includes every message stub (they write the command
to that area). A literal-pool scan can miss addresses built by `mov` and `orr`, so these counts are lower bounds.

## 4. The areas: what each does, what replaces it, and the timing the game relies on

Each area's notes: the boundary entry points (the highest call counts), what a function must mean, the replacement, and
the timing or threading behavior to preserve. Addresses are USA addresses, as everywhere in this repository.

### Threads, locks, events, tick (`os-threads/sync`, `time`)

- **Entry points** (call edges from game code): 0010EEE0 (136, a lock's release), 0010C0B8 (111) and 0010C0C0 (59) (lock
  acquire), 0010C160 (81, release), 0010DEB0 (31, a lock's setup), 0010C1B8 (26, a panic that ends in a Break), then the
  light event (001080D4, 0010A7BC), thread start (00104248), join (0010C180), sleep (00106394, 00104338), tick (00115F28,
  0010DA24). Most game code reaches the system through the lock functions: 612 of the area's calls.
- **Meaning** (`os.md`): handles are small ids into a table of thread, mutex, event, semaphore and arbiter objects; a wait
  on a handle also takes the thing waited for (a mutex is owned, a one-shot event is cleared, a semaphore counts down);
  light locks keep their state words in game memory with the SDK's exact encoding and park waiters on an address;
  the tick is a 64-bit counter at **268,111,856 per second**; timeouts are in nanoseconds with a negative value meaning
  forever. The SDK keeps a pointer to the thread's local storage in a lock's owner field, which must become an id.
- **Replacement:** the C++ standard library (threads, recursive mutex, condition variable, atomics, a steady clock).
  Handles are our own small ids. **Our scheduling rule** (own code, see below).
- **Timing the game relies on** (`os.md`, "App-core scheduling"): the 3DS runs a program's threads on its application core
  one at a time: the highest-priority ready thread runs, lower number first, first come first served among equals, no
  time slicing. albw-native hit this at boot (a priority-0x30 thread finished destroying a task's heaps before a
  priority-0x31 thread continued). So a host that runs every thread in parallel can differ from the console. The
  replacement needs a per-core "turn" token handed over at waits, sleeps, yields, wake-ups of a higher priority thread,
  thread creation and thread exit; threads created on the system core (core 1) run in parallel with the main core;
  host threads (audio, rendering, input) hold no token. Their model hands over only at those calls, so a game thread that
  computes for a long time without a system call delays the rest; they report none found (`os.md`, "Risks").
  **Whether we follow the same rule is a design decision for the threads epic**; the rule is the original's behavior, so
  the default is to keep it.
- **Not checked:** which game threads exist and their priorities (the table in `os.md` is what albw-native saw at boot);
  whether any game code busy-waits on a word another thread sets.
- **Flush to zero:** the console's floating-point unit flushes denormals to zero; a host does not by default. The per-thread
  setup function 00106314 is where the original sets it up. This is a question for the floating-point notes
  (the playbook's section on the original CPU's arithmetic), not just threading.

### Memory and the C runtime (`os-memory/heap`, `crt/libc`)

- **Entry points:** operator new and new[] through the current heap (0010BAB4, 0010BA78, 0010CEE0: 3,744 calls in the
  area, almost all through these), and in the C runtime memcpy (0010E3C4), float to 64-bit integer conversion (00114608),
  memcpy (00110D44), memclr (00110490).
- **Meaning:** the game's allocator is the engine's heap library (sead), decompiled C++ that keeps its heaps inside
  one big block. At start the original asks the kernel for a heap region and a device-memory region (ControlMemory),
  then sizes the block from three queries (00102290 and 001022A0 and the device-memory address and size functions
  0010EE40, 001022F4, 00102304). `memory.md` has the boot flow. **The block's start is a fixed 3DS address**
  (`0x08000000`), and per `memory.md` one literal for the first heap (`0x08040000`) is in the code of 00100F68, so that
  code must be given the block's real address.
- **Replacement:** the heap library stays decompiled. Only the block under it is ours: one aligned host allocation, sized
  by a constant of our own (the original computes it from the console's memory size; the exact number is unknown, see
  section 7). The C runtime routines map to the C library (`stdlib`); the divide, shift and float-conversion helpers
  that the compiler's runtime provided (the `__aeabi` family) map to ordinary operators, but with the original's
  rounding and overflow behavior (the playbook's arithmetic section).
- **Timing or threading:** none beyond the lock rules. A heap's lock is a system lock (section above).
- **32-bit and 64-bit:** the 3DS virtual-to-physical translation (001139F8 and four sound sites) assumes the console's
  address layout and must not be translated on a PC; see "GPU" below. 64-bit questions are ALBW-22's.

### Files (`fs`)

- **Entry points:** 003C8BD8 (19 calls: a file or directory object's close), 003C9DCC (10: write loop), 003C8184 (8:
  read through a cached buffer), 003C7D28 (6: build a UTF-16 path, open or create), 00102130 (mount or unmount by name),
  (the device-memory size and address functions, 001022F4 and 0010EE40, are in the memory area.)
- **Meaning** (`fs.c` header): the SDK file system is ordinary user-mode code above a thin layer of one command per
  call to `fs:USER`. The RomFS, the game's data archive, is parsed by the SDK itself: it reads a small header from
  the front of a "file" whose read operation is "read n bytes at offset x" (0010DC6C, built into an archive by 0010F240).
  Save data and extra data are opened as archives by id and given mount names. The game checks specific failure codes:
  save data not formatted (retry after formatting: the code at 0025C4BC), "already exists" on create (006522F4: delete and
  retry, or tolerated), a missing file (any failure on open: create it).
- **Replacement (own code on the C library; no SDL needed except the user folder):** our file layer serves
  1. the RomFS from the player's own dump, read as bytes at an offset (the setup kit's 3DS reader finds the dump), so the
     SDK's RomFS parsing above it stays decompiled;
  2. save data, extra data and shared extra data as folders in a per-user location (SDL3's per-user folder);
  3. mount names to those places.
  The result codes the game tests above must be reproduced exactly (the three families listed above).
- **Timing or threading: blocking reads.** Every file call blocks the caller until it completes (the service call is
  synchronous). Our layer must also complete before returning. Which game threads read files, and whether a loader thread
  with a lower priority depends on a read taking time to let another thread run: **not checked**. A blocking read is also
  where our scheduling rule hands the core to another thread (section "Threads").
- **Saves:** playbook section 2 applies: never lose a save; a save never gets reset by "format" when saves exist
  (albw-native keeps a format-info file and does not reformat a folder holding saves; a design worth keeping).

### Graphics and display (`gsp/graphics`)

- **Entry points:** 001139F8 (66 calls: virtual to physical address), 003CC1E4 (38) and 003CC230 (37) (command-buffer
  helpers: pad to 16 bytes, write a split-list jump), 003CC090 (31), 0010BB14 (25: end of video memory), 003CBDDC (24).
  The area is 135 rows: the library's GX command builders, the command-list manager (the `nngx` library: generate,
  bind, storage, run, stop, wait) and the GSP message stubs.
- **Meaning** (`gfx.c`, `gr.c` headers): the game builds GPU register words with the SDK's render-state builders
  (`nn::gr`, 0x00561000 to 0x00569000, plus builders at 0x00112D70 to 0x00113388), appends transfers (DMA, fill,
  display transfer, texture copy) and draws to a command list and runs it. The GPU runs the list asynchronously; the
  library calls a completion callback with the count of finished requests. Screens show the buffer bound to a screen at
  the next vertical blank. Video memory is 6 MiB at a fixed address.
- **Replacement (own code: renderer, plus SDL3 window, vsync and presentation).** There are two ways to cut, and **the
  graphics epic must choose**:
  - **A. Replace the builders and the command-list calls.** The renderer records "draw this with this state" from the
    builders' state objects (the engine's graphics context keeps one state object that the builders read) and never
    reads GPU register words. This is what albw-native does; it needs one native function per builder of the
    `nn::gr` family and a stand-in for each list function, and the game's own code above them runs unchanged. The
    command buffer the game writes into still has to behave as memory (a fixed-size buffer whose used size and
    pointers the game's writers read back).
  - **B. Keep the builders and read the register words.** This decodes the console's GPU commands, which is a hardware
    emulation. The playbook's section 1 rules it out for the game; it would be a cross-check at most.
  I recommend A (it fits the playbook), and flag the cost: the unknown number and layout of render-state objects the
  game's engine code builds. Both are measured on the ported code in docs/drawing-to-screen.md.
- **Timing the game relies on:** (1) the **per-frame refresh signal**. The engine's frame functions (the six tick users
  in the table in section 1) wait for the vertical blank through the library's check-and-wait calls and measure
  intervals with the tick. Decision #812 sets the model: fixed 1/60 s logic steps owed from the display clock, the
  refresh signal sent once per step. So the vsync calls become: wait for the next owed step, and report the step.
  (2) **The GPU command list**: the game queues a list and a completion callback, then continues. A synchronous host
  that finishes a list at once (as albw-native does: "the GPU is never busy", so "is it running" is always no) changes
  the order of callbacks. Whether any game logic depends on the GPU still being busy: **not checked**. (3) The
  order of display swaps: a swap takes effect at the next blank, not immediately. (4) The screens: with one screen (the
  project goal) the second screen's buffer feeds our menus; that is presentation, not this list.
- **Addresses:** the virtual-to-physical function is the identity on a PC; physical addresses only reach GPU words that
  our renderer does not read, and a PC pointer must never have the console's offsets applied (`gfx.c`).
- **Not checked:** the list of render-state structures; whether the second screen's content is built by the same
  builders (it is a second render target; assumed).

### Sound (`snd/dsp`)

- **Entry points:** the public nn::snd functions in the region 003DB6BC to 003E0C3C (USA, about 58 rows): 003E16D4 (7
  calls: voice start, stop or pause), 003DE188 (6: aux return volume), 003DE244 (4: wave buffer setup, a pure CPU
  helper, stays decompiled), 003E0AF0 (4: free a voice), 003DE198 (3: aux callback). Above this, the game's own
  sound engine (a library for sound archives, streams, waves, sequences, at 00408000 to 0041F000) stays decompiled.
- **Meaning** (`snd.md`): the DSP is a hardware mixer with 24 voices. The program allocates voices, sets format (PCM8,
  PCM16 or DSP-ADPCM, with 16 coefficients), rate, volume, pitch, a 12-value mix (main, aux A and aux B, four channels),
  filters and effects (delay, reverb on aux buses), appends wave buffers with a status that the engine polls, and
  runs a sound thread that waits for the DSP's frame interrupt each cycle.
- **Replacement:** our own software voice mixer with SDL3 audio output. No DSP firmware, no DSP shared memory.
- **Timing the game relies on: the DSP buffer cadence.** The DSP frame is **160 samples at 32,728.498 Hz** (the tick rate
  divided by 8192): 4.8887 ms, 204.55 frames a second. The SDK sound thread repeats: wait for the DSP sync, call the
  user callback, call the frame callback under a lock, send the parameters. Wave-buffer status moves wait, play,
  done, and the engine polls that byte (it refills ADPCM stream buffers when they turn done). So the platform layer's
  sound thread must wake once per 160-sample frame, in that order, and must report "done" in frame time, not host
  time, to keep streaming in step. albw-native ties that wake to the audio device's clock (so there is no drift) and
  falls back to a monotonic clock with no device; the same two choices are open to us.
- **Lock order:** voice state lives under one recursive lock; the game's aux callback runs without it (`snd.md`).

### Input (`hid`)

- **Entry points:** few: the readers' constructors (003D5684 pad and touch, 003D52C4 accelerometer) and conversions
  (003D566C). Only 17 call edges reach the area from game code, so most game code reads input through an engine wrapper
  (a claim of `SDK_AREAS.md`; **not checked** here: I did not find which engine function owns it).
- **Meaning:** a pad reader returns the buttons, the circle pad, the touch point and the accelerometer, sampled once per
  frame. The control reads are the one place the original's frame rate matters for input.
- **Replacement (SDL3):** gamepad, keyboard, mouse or touch events into the same reader structures. The second screen's
  touch input becomes our menu's pointer or button input (project goal). Mapping files are config (the playbook).
- **Timing:** one sample per refresh signal; with fixed steps (#812) the sample is taken at the step.

### Applet manager, settings, power, network, StreetPass (`apt`, `cfg`, `ptm`, `ndm`, `system-other`)

- **Apt (106 rows, 46 on the boundary, 89 calls):** the applet manager tells a program that it is in the foreground,
  that the home button was pressed or the lid closed, and runs the software keyboard. Entry points include 0010173C
  (set the sleep and home-button policy, 8 calls), 00108DF8 (7), 00102A2C and 00106108 (6 each). **Stand-in:** the program
  is always in the foreground; no home menu, no sleep. The window's close request is the quit signal. The notification
  threads that wait on kernel events (00104F90, 00108990, 0010AF4C, 003DF02C, 003E395C per `os.md`) must still exist and
  block, never signalled. **Unknown:** the software-keyboard applet's calls are not separated in this table, and I did
  not check whether the game's name entry uses it; if it does, it becomes our own text entry.
- **Cfg (33 rows, 12 boundary, 19 calls):** language, region, country, user name, parental controls, the console model.
  003D239C is the busiest (7 calls) and 003D25A0 (region), 003D252C (parental flag) are the named ones. **Own code on a
  config file:** a language setting, a region constant, a user name. The game selects its text language by these, so the
  language option is the one the player sees.
- **Ptm (not available):** the pedometer and play history, and the power state; see section 6.
- **Ndm:** a network daemon's suspend and resume: not available; answer "accepted", send nothing.
- **System-other (102 rows, 36 boundary, 62 calls):** mostly the StreetPass service (`cecd`): a message-box API with a
  message id builder (003CEBD8), size getters (003D213C), an object constructor shared with a word filter (003D2210, 8
  calls), the busiest (003CE91C, 6). **Stand-in:** reports "no data" with the specific result code the game treats as "no
  StreetPass data" (albw-native finds one at 004C5DA8 returning 1: **not independently read**). The word filter is an
  area of its own that I did not separate: **not checked**.
- **Timing:** none, except that one cecd call spins until a session handle is non-zero (`services.c`): the stand-in must
  hand out a non-zero handle (any handle works; it is a placeholder).

### Fatal errors (`err`)

0010AC24 (ThrowFatalErr, 11 call sites per albw-native; the table has it under `err`),
0010A98C (a Result check: stops on a failed result), 0010C1B8 (panic) and the Break wrapper (0010D0EC). The replacement
logs, shows a message and exits cleanly. Our own error window is presentation.

## 5. What replaces each kind of function, in one place

| replaced by | rows | meaning |
|---|---:|---|
| own code | 329 | our renderer, mixer, file layer, config, error window |
| stand-in | 215 | reports "not available"; always foreground; fixed answer |
| C or C++ standard library | 189 | threads, locks, clock, memory routines, math helpers |
| keep decompiled | 57 | sead heap code, the sound library's pure-computation helpers, and the 13 inline game functions (the inline call is rewritten) |
| SDL3 | 40 | input; the window, audio output and vsync are used inside the "own" rows |
| undecided | 19 | section 7 |
| removed | 0 | not used in the table: the service manager's answers (section 3) fold into the stand-ins |

(`removed` has no rows: no function resolved to the service-manager area. Its message stubs sit under other areas
in the table, with a replacement that drops them.)

## 6. StreetPass and Play Coins (decisions #806 and #802)

- **StreetPass (#806):** no StreetPass service; **built-in Shadow Links** arrive in StreetPass Meadow over play time. In
  this list: the cecd rows (`cecd:u`, `cecd:s`, the area's 102 `system-other` rows, mostly) are **stand-ins that report no
  data**, except the calls around a save formatted or a file deleted (session, open, delete of the box, close), which
  `src/platform/system/streetpass_service` answers over our mailbox (docs/streetpass.md, section 7). The built-in Shadow Links are made by **our own code at the game's own data level** (the game's default Shadow
  Link record is the template, per #806), *not* by faking messages through the cecd layer. Which game functions read a
  received Shadow Link, and so where our own code writes the record: not checked; the row list only gives where the
  service ends. The StreetPass Meadow battles, the 50 challenges and the Gramps duel then read ordinary data.
- **Play Coins (#802):** start 10, one more every 3 minutes of play, cap 300. Evidence for how the game reads them: the
  string `$coin` appears in four functions (003CDED0, 003CDF08, 003CE480, 003CE6EC); albw-native's `fs.c` names the
  coin file as one of the shared extra data's files (the archive the console itself maintains), and 003CE6EC creates it,
  tolerating "already exists". The hint ghosts charge one coin per hint (#802). **So the coin count reaches the game through
  the file layer, not the pedometer:** our file layer serves the coin file with the value from our play-time counter. The
  pedometer functions (`ptm:u` steps) are not needed and stay stand-ins. Where the game writes a coin back (the spend)
  must also be handled: **not checked**. Both rules are FIX (A) platform replacements and need rows in `docs/fixes.md` when
  ported (as the decisions say).

## 7. What is unknown

1. **Function roles:** of the 849 rows, 724 end in "role from area only": the area is believed to be system, the
   function's own job is not known. 400 of the 506 boundary rows are among them. Those with the most calls are named
   in section 4 where I could.
2. **Area rows resting on neighbors:** 370 sandwiches, 83 nearest-address rows, 31 from callers: could contain game code.
3. **Unplaced rows (19):** the heavily called ones are 003DA464 (50 calls) and 003DA498 (47), then 003E19E8 (25;
   albw-native calls it an empty function) and 003E1A24 (6): they sit in the sound library's address block, which
   suggests sound or the sound thread, but nothing says so. Also 0010C4E4, 00112388, 00419534 (3), 004940D0, 003DA5EC,
   003DA8D8, 003E5B08, 003E5B40, 003E60D4, 00100B88 (contains ExitProcess: probably the program's exit), 0010D0EC (a
   Break wrapper: its row is here because the area rule placed it with a neighbor) and four consecutive small functions
   0048A290 to 0048A29C. **Not read.**
4. **Services:** the unidentified session handle albw-native guesses to be a camera service ("probably cam:u"); no string
   confirms it in the USA binary. The USA binary's own handle globals (the SDK keeps one per service): not mapped by me.
5. **The software keyboard applet** and the **word filter**: which functions, how the game uses them.
6. **Memory size:** the original sizes its blocks from the console's reported memory size. What size our block needs
   (the original's computed value on the retail console) is not known to this list; the heap sizes the game requests
   are in the decompiled code.
7. **Threads:** the game's thread list (entry, priority, core) was not extracted; albw-native's `os.md` says a trace
   mode logs it, which would answer this after a first boot.
8. **GPU completion and display swap ordering:** whether game logic depends on a list still being in flight: not checked.
9. **Who calls hid:** whether an engine wrapper is the only caller (not checked).
10. **Whether the 88 `sdk-svc` and 13 `game-inline-svc` rows are all of the kernel calls:** the scan finds `svc` instructions
    in ARM state; code in Thumb state would not decode this way. Whether the binary holds Thumb code that makes kernel
    calls: **not checked**.
11. **Incomplete call graph:** `edges.txt` has direct calls and function-table entries. Calls through computed addresses
    (register jumps) and Thumb interworking would be missing; the count of calls is a lower bound.

## 8. Rebuilding the table

`python3 tools/replacement_list.py --analysis <the Ghidra export folder> --code-bin <the player's code.bin>` reads
the inventory, `shared/sdk_areas.tsv`, the edges and the binary, and writes `shared/platform_replacements.tsv`
(849 rows; the binary only supplies the kernel-call and message-header scan, and the output holds no game bytes). When a
row's role is read and confirmed, its entry goes into the descriptions table at the top of the script so a rebuild keeps it.
