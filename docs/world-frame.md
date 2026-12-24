# The world's own frame: what runs once a place is loaded, and what takes it down

Written 2026-12-22, at 32fa0b9e (ALBW-353), as a survey: nothing here is ported unless it says so (W1, W2, W3, W5, W6, W7, most of W9, W11, W12 and W17 are: "What is ported", below). docs/stages.md has how a
stage's file becomes a place with things in it. This is what stands around that: the object that owns the place, its step, the
camera, and what happens when Link leaves.

"Ran" means seen in the original, in the test harness. "Read" means read in the code and never seen running. A calc is one step
of the game, 1/60 s. A **kind** is a kind of place (Hyrule's field is 0, Lorule's 1, the dungeons 9 to 0x15) and a **stage** one
numbered place of that kind. Sizes are bytes of the original's code.

## In short

- **One function is the world's frame: `0x004EFB10`**, 400 bytes. The scene calls it once a calc, and it calls nine things
  in a fixed order: the events, the messages, a cutscene, the camera, the stage, everything alive, the menus, the race, and last
  the step over into the next stage. The camera moves **before** Link and the enemies do.
- **Apart from the actors it is small.** Its own part of a calc is about 4.6 KB with no story yet. The camera is the big part, up to 21 KB more.
- **A place comes in three layers, one task inside the other**: the scene, the kind and the stage. Going to a stage of the same kind
  replaces the innermost only. Going to another kind replaces two.
- **The two fields don't load between screens.** The memory for a stage is cut in two halves there. The next stage is read into
  one while you still walk in the other, then the world steps over in one calc and the old one is dropped later.
- **The object at `0x00708998` is the play's camera.** `0x004ED408` makes it, called once, from `0x004EE6C8` in the scene's prepare. That is
  before any kind or stage is chosen, so ALBW-330 needs no place to get it.
- **Nineteen stories, 96,610 bytes.** The camera is 36,972 of them, in six stories, where ALBW-330 expected about 8.4 KB.

## Where it stands in the frame

The game's frame (`0x00322460`, ported) runs everything that computes, then everything that draws. The scene's calc
(`0x0025D920`) calls its own slot +0x64: `0x001E30D0` in the plain scene, `0x0029B698` in the file select, and both call the
world's step. The root task's step (`0x004EC9F8`) ran before it, and the picture's calc (`0x0014B610`) comes after it.

The step does nothing at all while +0x60 is set (a place is being made or taken down) or +0x66 (`0x003AA330` sets it: that is the
loading fader's cover, while the fader covers the screen. `0x003AA2D4` clears it; whose that is is not checked). Otherwise, in this order:

| # | what | function | bytes | when | seen |
|---|---|---|---|---|---|
| 1 | Four counters go up: +0x78, +0x7C, +0x80 and +0x84 | itself | | always | ran |
| 2 | The byte +0x2C1B of the object at `0x0070B960` is cleared (`0x004EFB8C`). What it says is not checked | itself | | while the thread that loads in the background has a request (the byte +0x10C of what the engine's +0x1128 points at) | ran |
| 3 | The files of the stage that was left are let go | `0x001E0AF4` | 160 | once, when +0x67 is set | ran |
| 4 | **The events.** The current one steps, and ends when it says it is over. Every listener is told which one runs, or that none does. With none, the next starts. While an event runs, some groups of effects stand still ("The events", below) | `0x004CDBEC` | 512 | always | ran |
| 5 | The messages' own step | `0x002CB110` | 8 | always; what it calls needs a message open | ran, with none open |
| 6 | The cutscene | `0x004B77C4` | 76 | when there is one | read |
| 7 | **The camera** | `0x004ED740` | 296 | +0x65 set, and the engine's +0x28 too | ran |
| 8 | **The stage**: each room's own step, the timers, and the music's (`0x00293F60`, 1,188) | `0x004AD81C` | 252 | the same | ran |
| 9 | The camera's pitch as a number from 0 (40 degrees) to 1 (80) | `0x004CD45C` | 112 | the same | ran |
| 10 | **Everything alive** (docs/stages.md) | `0x004C5100`, ported | 2,032 | the same | ran |
| 11 | A list whose entries count down and drop out at 0 | `0x00260E30` | 372 | the same | ran, empty or not is not checked |
| 12 | StreetPass's shadow Links | `0x004C6DD0` | 2,308 | only in the game itself | read |
| 13 | The HUD and the menus | `0x0051C3C8` | 356 | returns at once but in the game itself | ran, returning |
| 14 | The race and the minigames, a machine of nine states | `0x001725D0` | 272 | always | ran, with no race |
| 15 | **The step over into the next stage** | `0x004EF7EC` | 656 | once, when +0x68 is set | ran |

**The place stands still while the scene leaves.** Once the untouched title had asked for the game, the camera, the stage and everything alive ran no more. For the
120 calcs the fader took to close, only the events, the messages, the menus and the race were still called. The engine's +0x28 (the current scene's task: null from when a scene is asked for until the next one runs) or the world's +0x65 does that. Which of
the two it was is not checked.

"The game itself" is the engine's byte +0x25 at 0 (the engine is `0x00712468`). Behind the file select it is 3, and the world leaves out the HUD and StreetPass.

**The camera's step** works out where Link is, moves the current view (`0x0012219C`), and hands it to the picture and to the sound's
listener. The view itself comes from one of several kinds by its handle (`0x001E8C8C`). Two ran. The title's tour is a short one (`0x002E19EC`).
The camera that follows Link is `0x0034F96C`, 7,560 bytes in one piece. It is ported (`src/game/common/follow_step.cpp`; docs/stages.md, "The view that follows Link: its frame"). It also ran on the title: for the first 661 calcs, before the
tour begins, and for two after a change of room. With it the camera's step comes to about 21 KB, without it to about 4.4 KB.

**The Culling thread reads what the step writes, but never at the same time.** For each model with a slot it works from copies of the
model's place and of the view, which the picture's calc made. The rest it reads from the model as it is then: its size (+0x74) and
the ball round it (+0x140), and a jointed one's joints (what +0x24 points at). The joints are placed by `0x004CEAF0`, which the
code calls from 437 places. Of those whose part of the game is known, most are enemies', Link's and objects' code, so everything alive (10);
244 are not placed yet. What keeps the two apart is the
console: every game thread shares one processor, and this one has the main thread's own priority, so it runs only while the main thread
waits (docs/bch.md, "The Culling thread"). One such wait is known inside the step, at its very end (15), when the next stage waits for
the picture's commands; whether there are others is not checked. A model taken down marks its slot under the slot's lock (`0x00232C04`), and the thread passes it by.

## The events

An **event** is something that holds the game while it runs: a door, a talk, the walk into a room. Each kind is a class of its own on a base class (vtable `0x006EE328`,
0x30 bytes), whose own calls only tell two delegates of its start and its end. The object at `0x0070B728` keeps the one that runs (+0x44) and two queues.

| slot | when it is called |
|---|---|
| +0x10 | it starts |
| +0x14 | a more urgent one runs over it, and it waits |
| +0x18 | it goes on after that |
| +0x1C | its frame; 1 says it is over |
| +0x20 | its end |
| +0x24 | it is taken out of the queues |
| +0x28 | its object goes while it runs |
| +0x2C | whether an actor has part in it |

**Asked for** (`0x004CDDEC`). Only while +0x10 is set, which is during an event's own step and while the listeners are told; and not when it runs or waits already. An event with +0x12 set
and a higher rank (+0x13, signed) than the one that runs starts at once, in the middle of whatever asked. The other one goes to the end of the second queue. Any other goes into
the first queue by its rank, behind those of the same rank.

**The next one** (`0x004CD960`), when none runs: **the one interrupted last goes on first** (`0x0049F634` takes from the end), and only when none is left does the first of the first queue start. It takes its first
step in the same frame. That step's answer is not looked at, so an event that is over at once still holds one frame.

**Withdrawn** (`0x004CDB2C`): told so, then out of both queues. **Forgotten** (`0x004CD668`), from an event's destructor: withdrawn, and let go of when it runs.

**When a stage is left** (`0x004CD4D4`; `0x004CE004` only jumps to it): each event with +0x11 set goes. Those that never started are not told; those interrupted and the one that runs
are ended. When the one that runs stays, nothing else happens; else the next one starts.

**The effects** (`0x002E3608`). While an event runs, the groups 0 and 2 stand still. The groups 9 and 10 stand still only when Link has no part in it: he has when his actor's +0x2E0 has
bit 1, when the word at his +0x2C is his number, or when the event says so (slot +0x2C).

## The event of a way in

One event stands for Link's way into a place through its door, into another room of it, over the edge into the next field, and through a crack in a wall. It has the table `0x006DE7F0` and
0x84 bytes, the rank 7, and doesn't go with the stage. Whoever asks for it says which of its kinds it is (+0x7C), where the camera is to be (+0x38, and how it looks there from +0x44) and which row of a table of paces the
camera goes by (three words at `0x0074F50C`: whether it goes evenly or eased, how many frames there, how many back). The event itself doesn't move Link: it holds the camera and says when it is over. What walks him isn't in it.

| kind | what it is | while it runs | at its end |
|---|---|---|---|
| 0 | none | nothing | nothing |
| 1 | a walk in at a way in | the camera goes to the place it was given and stays | |
| 2 | into another room of the same stage | each frame the camera's place is worked out anew from where Link is, and held in the area of the room he goes to | the two eyes' views made before the walk are let go of (when +0x7F is set; `0x0012F62C`, a stop) |
| 3 | over the edge into the next field | as 1 | **the field he left is dropped** (below) |
| 4 | another room, flat on a wall | the camera follows Link as ever | |
| 5 | through a crack | its start closes a part of the interface (`0x0051AA0C`) and sets a bit of it; the camera follows Link | |

**Its start** (`0x002FDCEC`): what whoever asked wants done (+0x14), and only then its kind is looked at. Any kind but 0 and 5 ends the events that go with a stage. For 1, 2 and 3 the camera is given a view of one
place, laid over the one that follows Link.

**Each frame** (`0x002FDE84`): it counts (+0x78). In its 15th frame Link is told by way of the lights' object (`0x0016B8DC`). For kind 2 it finds the room Link is in, and keeps the first it finds as the one he came from; once he is in the
room he goes to, it asks whether that room's links name the one he came from, and does nothing with the answer. Then `0x002FD2CC`: from Link's place, the pitch, the yaw and the distance, the camera's place; on a map whose camera has a height of its own, that height over the
room's floor; then the room's camera area pushes both the place and what it looks at; and the distance is taken again from what came out. In a place of the kind 0x11, the pitch is taken anew too when it was under 45 degrees.

**It is over** when it is asked to be (+0x7D). The kinds with no view are over at once. The others wait until they may let the view go (+0x7E) and the camera has let it go. +0x7E is cleared as it is read, so the camera is asked **once**. If it refuses, the event
waits for ever: nothing sets +0x7E a second time ("Who asks for it, and who lets it go", below). **Its
end** (`0x002FDBC4`) clears it, sets +0x108 of every view that follows Link to 0, sets bit 1 of Link's +0x2E0, makes the game's third input wrapper follow the controller again when it was switched off, and does what whoever asked wants done then (+0x18). Withdrawn before that, it lets the view go and ends the same way. Whether Link was flat (+0x80) is
looked at and makes no difference: both answers go on alike.

**Who asks for it, and who lets it go.** Five places ask, each through a function that fills in what the kind needs:

| asked by | function | what it asks for |
|---|---|---|
| Link's state 0x5F, told to walk in (`0x002923B0`, from the listener `0x004EF2E4`) | `0x002FD784` | kind 3, over the edge |
| Link's code at `0x00291078` | `0x002FD784` | kind 1, through a way in, or 3, as his byte +0xD9 says |
| Link's code at `0x0029128C` | `0x002FD59C` | kind 5, a crack |
| Link's code at `0x002911C0` and `0x002911A8` | `0x002FD5E4`, and `0x002FDB40` when he is flat on a wall ("Into the next room", below) | kind 2, and kind 4: another room |
| a request for another place (`0x00292528`) | none | nothing is filled in: its kind is what it was |

`0x002FD784` (Link walks in by an entrance) works out where the camera is to be: the point on the way in that is nearest to what the camera looks at now, and from there the eye, at the pitch, yaw and distance the camera has. On a map whose camera has a
height of its own that height over the floor of the room he goes to is taken instead. The camera area of that room then pushes both. If that raised or lowered the eye at a way in that leads toward -z, the point is moved
along z until the eye looks at it at the pitch it had. The paces are the slow ones in the kinds 0, 1 and 0x20 and the quicker ones everywhere else. When Link is flat on a wall, the view itself tells its place (`0x0034F08C`, a stop).

Only `0x002FD11C` lets it go (432 bytes, called from 14 places): it sets +0x7D and +0x7E together, and it does nothing when +0x7D is set already. For the kinds with a view of their own it looks first whether the camera is still on its way (the view's +0x10C is 1 or more), and refuses then unless it
is told to do it now. So the camera is asked in the very next frame, and it says no only when the view with the event's number is gone already (`0x001212EC`). Then the event would run on for good. Whether that can happen in the game is not checked: 18 places in the code let go of
a view, each by a number it was given.

**What letting it go does** (`0x002FD11C`, `WayInEvent::arrived`; its flag says to do it now). When the event isn't the one that runs, only the flag does anything: the event is taken out of the queue it waits in, and counts as let go of. When it runs:

- kinds 1 to 3 wait for the camera to get there, unless the flag is set. Then the stage's other rooms change (below; not for 3), and the camera gets its frames back: what the pace says, or 15 with the flag;
- kind 4 changes the rooms at once, with no camera to wait for; 0 and 5 only end.

A camera that says no has the event wait as long as its view is gone and the camera is there. It ends only when the camera goes, when the event is destroyed or forgotten, or when it is started again.

**The other rooms** (`0x00276ED4`, `StageObject::leaveOtherRooms`). A room whose things are there (+0x3FE) has to go when Link has come into another. Three kinds stay as they are: the room he is in, those whose links name it, and those with nothing there. The rest go
in one of two ways:

| the event | the room's new state | what that is |
|---|---|---|
| 1, in at a way in | 4, Destroy | its things are taken out at once, and the frame after it sleeps |
| 2 and 4, into another room | 3, FadeOut | +0x3F8 falls from 1 by 0.05 a frame; at 0 it goes to Destroy |
| 0, 3 and 5 | none | the rooms are left alone |

Then the floors. In a dungeon (the kinds 9 to 0x15) the floor of the room (`ARG` 2) counts as visited (docs/stages.md, "The floors visited last"). In three of them (0xB, 0x11 and 0x14) it doesn't. There, when `ARG` 1 is not the same as in the room before and not 0, every
actor is told the new one (`0x0027B078`, then `0x00437438` for each; below). Last the interface is told (`0x0051B20C`).

### How a room fills and empties

A room's state is one of five: Sleep, FadeIn, Active, FadeOut and Destroy (`StageRoom`, `src/game/common/stage_object.cpp`). +0x3F8 runs from 0 to 1 and back, and +0x3FE says whether its things are there.

| state | entered | each frame |
|---|---|---|
| 0, Sleep | | |
| 1, FadeIn | its things are made, when they aren't there | waits while the actors' queue holds records or made actors haven't run yet; then +0x3F8 rises by 0.05, to 1 at most, and at 1 the room is Active (20 frames) |
| 2, Active | the same, and +0x3F8 is 1 | |
| 3, FadeOut | | +0x3F8 falls by 0.05, to 0 at least; unless it is still above 0 (or no number) the room goes to Destroy (20 frames from 1) |
| 4, Destroy | +0x3F8 is 0; its things are taken out, when they are there; in the dungeons of kinds 0xB, 0x11 and 0x14, a floor other than 0 is told as left | goes to Sleep |

A room left as it fades in starts fading out from where it is, and one come back to as it fades out keeps its things and rises again.

**Its things made** (`0x0027A3A8`, `StageObject::makeRoomThings`). Every entry the stage kept for later is gone through in the stage's order. Left out: one whose flags or whose serial in the save say so, asked again now. What waits by its room (the profile's byte +0x21 is 1) is made when its room is this one: the seven kinds of
`0x00527AC0` at once, the rest by the actors' queue. What waits by its floor (the byte is 2) is made when its room is on the same floor (`ARG` 1) as this one, at once, unless an actor with its number (`UNQ`) is there already; a number of 0 or less is never found.

**Its things taken out** (`0x0027B0A8` with `0x00437560`). Every actor that isn't gone already is asked. It goes when its record has a serial, its profile's byte is 1 and its room is this one; or when it has no serial, the bit 0 of its record's +0x2C0 is clear, and its room is this one **or it is in no room**. Link stays. The actor whose number is at Link's +0x2C
isn't sent off: one of the class at `0x007260D0` is told instead (its slot +0x64), and any other is left as it is. An actor of the class at `0x00725B48` (those that move) has its parts told first (slot +0x58 of the part at +0x320; for one, +0x3E of it becomes 0). What it holds there is not traced.

**A floor left or reached** (`0x00437438`, only in the three kinds above, when Link's floor changes). Only actors that wait by their floor are asked. One stays when its room's floor is within one of Link's new floor. The two are compared without a sign, so when the new floor is the basement (-1) none stays. One kind, `MojLiftJumpStandL`, also stays on the floors 7 to 9 when its `ARG` 3 is not 0.
An actor in no room has the upper half of the y of the second place of the stage's entrance 33 read as its floor.

A group of things (the class of `0x006F6314`, built on that of `0x006F64F4`) told to go tells each of its members and not its own effects (`0x0058F214`); the members' own classes are not ported, so the call of one stops. A room emptied off the ground floor
in the dungeons of kinds 0xB, 0x11 and 0x14 has that floor's place flags cleared (`0x004ACBA0`).

**The map of a dungeon** (`src/game/common/dungeon_map.cpp`, `DungeonMap`; the binary has no name for it) is told only when it is what is open on the bottom screen (`0x0043D874`). The files in `World/Layout/MapTexture` have a picture of each floor and one for each of its rooms, which
covers that room (a name with more than three letters; its floor is below 0 when it starts with B). `0x00468030` picks **the covers of the rooms on the floor shown that Link hasn't been in**, lays them all together into one picture of 256 by 256 with 4 bits each, and shows it over the
map. The rooms he has been in come from the course's "CLP" (`0x00582178`, `0x0052A378`): each has a floor and a number, and a bit in the kind's set at +0x15C. It keeps the last two pictures it made, and what each is made of, and takes one again when just those covers are wanted.

**Which room Link is in** (`0x0053B3E8`): of the rooms whose box holds him, the one whose corner of the greatest x and z is nearest. When boxes overlap that isn't always the room whose middle is nearest. In none, he stays in the one he was in.

**The field he left** (`0x004EF004`), in this order: every actor of the half that isn't in use is told to go; the actors' own half turns over; +0x67 is set; **the whole half of the memory is emptied**, each object that has a disposer destroyed as its turn comes; the sound objects may
start sounds again; +0x80 is cleared. The actors told to go are only taken off the lists in the next frame of the actors, and the left stage's files a calc later (+0x67). **What still points into the emptied half until then:** the name in each of those actors'
records (+0x04 of the record is text of the stage). The original doesn't read it again for an actor that goes, and neither does ours: only the queue reads a record's name.

## The events that others are made of

Most events are built on one of four classes (`src/game/common/camera_event`, `talk_event`), each on the one before. Only "camera event" is the binary's name.

**One that some actors go on in** (`0x00230740`, 0xAC bytes). While an event runs, an actor stands still unless the event says he has part in it (slot +0x2C). This one says so (`0x00532984`) of one actor by his number (+0x30),
of up to eight more on a list (+0x34), and of whomever a delegate (+0x1C) says. The list is emptied when it ends or is withdrawn. A plain event only asks the delegate (`0x0058B708`).

**The camera's** (`0x001663BC`, 0x108 bytes), made in 23 places:

- It is asked for with a place to look at (`0x00165E7C`), or with none (`0x00165F3C`): then the camera stays as it is until it is told (`0x00165D88`). When the events don't take it, nothing is kept of what was asked.
- **Each frame** (`0x0016625C`) it tries to lay its view over the play camera's until that works, over as many frames as it was given (+0xEC).
- **It is over** once it has been told to end (+0xF8) and the camera is back. When its view is let go of (+0xF9) and another camera's event waits in either queue (`0x00584AA0`), it is over at once: the next one takes the camera from where it is,
  so between two such scenes the camera doesn't swing back to Link first.
- However it goes, its view is let go of.

**One that lasts some frames** (`0x002FCDA0`, 0xB0 bytes), made in 11 places: +0xAC says how many. With +0xAE set it is over at once when there is no play camera.

**One with a talk** (`0x00230DD0`, 0x184 bytes, on the camera's), as the actors' own are. It has the states Normal, CameraMove, Wait and Pop, and asks the class over it for the talk (slot +0x40). `0x002BE9D4` is the one that has its talk itself (0x2CC bytes, made in 14 places).
Both are made and destroyed, and in Wait and Pop they run (`0x00230D78`, `0x00230D40`: some frames, and the camera's way back). The rest of how they run stops with its address.

## Made and made ready

All of this runs on the thread that prepares tasks, while the fader covers the picture.

**The scene's prepare** (`0x001E316C`) reads the links from actions to effects and sounds, makes the world object (`0x004EEFA0`, 0x200
bytes, at `0x00709DF8`) and calls `0x004EE6C8`. That makes the world's other objects, once for the whole scene, in this order ("What is ported" has what each reads):

| what | global | maker |
|---|---|---|
| the lights and their files | | `0x00271494` |
| StreetPass's shadow Links, only in the game itself | `0x00709F30` | `0x004C6668` |
| the collision's lists, and the loader of the collision files (docs/collision.md), ported | `0x00709D28` | `0x004A90B8` |
| the save's flags and the events' queues; the world listens to them | `0x0070B728` | `0x004CD6EC` |
| the course and the stage | `0x0070C8E0` | `0x004AC7EC` |
| the list that counts down | `0x00706CC8` | `0x00260D10` |
| everything alive | `0x00706E20` | `0x004C4808` (ALBW-337) |
| Link's models and motions (docs/link-models.md) | `0x00711010` | `0x005183CC`, ported |
| Link himself (docs/link.md, "How he is made in our code") | | `0x005182D0`, ported |
| each stage's camera values | `0x00708A50` | `0x00328114` |
| the rooms' camera areas | `0x00708974` | `0x003947D0`, ported |
| **the camera** | `0x00708998` | `0x004ED408` |
| the HUD's and menus' holder | `0x007142C8` | `0x0051AA64`, `0x005191F4` |
| the camera's pitch | `0x0070ADB0` | `0x004CD000` |
| the race | `0x0070D858` | `0x00171E8C` |

**A kind made ready** (`0x0014B0D0`, `0x004EECD4`). The kind's task empties the kind's resource slot ("Res:Course") and opens it anew, then makes the kind
ready, then makes the task of the stage under itself. In order:

1. +0x60 and +0x61 are set, so the world's step stands still.
2. The place asked for becomes the current one. It comes from the engine (+0x1138) if +0x62 is set, and is then forgotten there. But when the engine's +0x25 is 2
   (the title and the file select) or 3, the scene's own room is taken instead (+0xE0 or +0xBC). With no place asked for the current one stays.
3. A dungeon, a boss's room (kinds 9 to 0x15) or a battle (0x18 to 0x1A) gets a heap named "CaptureDungeon", 0x80200 bytes, out of the kind's resource slot, kept at +0x74.
   The other kinds have none. What it is filled with was not traced.
4. The kind's archive in the player's language is opened as record 3, over the one of the kind before: `US_English/FieldLight.szs` for Hyrule's field. It holds the
   kind's words. Each kind with a course has one; without one the record has no files.
5. The effects: only the demos' kinds (8 and 0x26) read a file of their own, `Demo.ptcl`.
6. The lights (docs/lighting-setup.md, "A place's light").
7. The actors' heaps for a kind that is walked through without loading, for kind 7 and for the developers' kinds.
8. The course (`0x004AC000`). **This is what sets the map's current kind** (+0x40 of the object at `0x0070C8E0`): until it has run once there is none.
9. Link's models, and the camera set back.
10. The messages: a heap "MsgMgr::Course" takes all that is left of the task's, the kind's flow and message files are read, and the heap is cut to what they took. What
    shows a message is made behind it, with 0x800 bytes of its own.
11. The menus and the sound. The place is noted twice more (+0x24, +0x3C), and +0x61 is cleared. +0x60 stays set until the stage is ready.

Nothing in it waits for a later frame: each file is there when its read returns.

**A stage made ready** (`0x00518C54`, `0x004EE8DC`; `world_stage.cpp`). The task's prepare first cuts the resource root's memory for the stages' files
(`0x001E18A8`): two halves "Res:Stage0" and "Res:Stage1" and 0x50000 bytes for what comes and goes, for a field that is walked between, else one heap,
"Res:StageHead", for both. Each time the other half becomes the current one. Then, in this order:

1. +0x60 is set. The place asked for (+0x48) becomes the current one, if there is one.
2. The stage's own memory, out of all that is left in the task's heap: two halves, "TaskStage0" and "TaskStage1", or one, "TaskStage01". The first is the current heap
   for all that follows, and +0x6A is 0.
3. Whether the fissures are open (docs/collision.md, "That byte is the fissures").
4. Link's models for the stage (`0x001DCD9C`), the stage's archive as record 4, its light (`0x0027170C`), the battle against a Shadow Link if there is a StreetPass's part
   (`0x004C65B8`), the block the stage's actors share (`0x004C457C`, 0x18 bytes), the camera areas emptied, and the stage's camera values taken (`0x003280C4`).
5. The stage itself (`0x004ABA98`: docs/stages.md, "A place comes into being, ported"), then Link put at his door (`0x001DB8D8`), the camera put on him (`0x004ED2F4`), and the Shadow Link put there (`0x004C6838`).
6. In kinds 8 and 0x26 a cutscene (`0x004B1A6C`, `0x004B0A0C`). The camera's pitch set back, the menus (`0x00519594`), and in room 8 of kind 8 the save kept
   (`0x004C40E8`).
7. The effects' and sounds' links run from here on (`0x004C8DE8`), and the sound is told (`0x004E9C00`).
8. Two places are told apart by number. In room 0x2A of kind 0 the bottom screen is cleared to a color each frame instead of drawn, and in room 9 of kind 5 the two planes the shadows are
   drawn with are left out.

At the end +0x60 is cleared and +0x65 set, and the next calc runs the world.

**Then the enters**: the scene's `0x001E3134`, the kind's `0x0014B0C0` and the stage's `0x00518C2C`. The last clears the engine's +0x24 and starts the room's music.

**The camera's object** is 0x100 bytes. Its constructor `0x004ED898` makes the view and puts its handle at +0x18. The scene makes it once. Each kind
(`0x004ED394`), each stage (`0x004ED2F4`) and each step over (`0x004ED4B0`) only sets it back or places it. Until it is made `0x00708998` holds 0. The
pitch's step asks for that; the camera's own step does not.

## What is ported

W1, in `src/game/common/world_start.cpp`, `object_00709df8.cpp` and `src/game/collision/collision_mgr.cpp`: the world object, `0x004EE6C8`, and the objects of the table above but
Link himself, the HUD's and StreetPass's. The plain scene itself, `0x001E316C` and its enter, calc and exit, is in `file_select.cpp` and makes and leaves this world. `WorldParts` names what is not
ported: each is a stop with its own address until its story puts its function there.

**W6**, in `src/game/common/world_step.cpp` (and `src/game/collision/collision_file.cpp`): the step with all it does itself, the events, the rooms' states and the timers, and the files of the stage that was left. `WorldStepParts` names
what the step calls apart from itself. The camera's (`PlayCamera::step`), the race's (`Object0070D858::step`) and the music's (`SoundSystem::worldFrame`) are ported and called; the open message's `0x0030C78C`, the cutscene's `0x004B77C4`,
StreetPass's `0x004C6DD0`, the menus' `0x0051C3C8` and the step over `0x004EF7EC` are stops. The world's own listener (`0x004EF2E4`) is told every frame, but for the title's world.
The timers of the stage (32 of them have room, +0x7730 says how many run) add their +0x0C each frame and stay between 0 and +0x10, or go round when +0x18 is set.

W2: the links from things to effects and sounds (`0x004C8C3C`; docs/effects.md, "The links"), each stage's camera values and the race.

**Each stage's camera values** (`CameraValues`, 0x5B0 bytes) come from `Byaml/CameraParamStage.byaml`. Three rows are for a flat Link and are
read by their own keys. Then every room of every kind that `0x0070C8E0` knows is looked up by its name. A row is nine numbers and three yes-or-no's. A room that isn't in the
file gets the standard row: 82.5 degrees down, 25 away, 20 degrees wide and so on (`0x00708A68`). Its last byte says that it is the standard one.

**The race** (`Object0070D858`, 0x2F8 bytes) is one object for nine kinds of race, and 9 means none is on. Each kind has four functions, from the table at
`0x0069E980`: as it begins, in each frame, whether it may be over, and as it ends. None of these is ported; each stops by its address. The step (`0x001725D0`, called by the world's step)
waits while the race is held or the play's screens are still in the way (`0x0058DCB8`). It counts a frame if the race says that it counts, then asks whether it is over. When a race with a limit
reaches it, it ends as 1. Kinds 6 to 8 don't: their count stays at the limit.

**W7**, in `src/game/common/way_in_event.cpp` ("The event of a way in", above), with the room Link is in and the rooms that lead to one in `stage_object.cpp`, the interface's part and Link's bit in `world_objects.cpp`, the wrapper in `game_input.cpp`. A walk between rooms lets
go of the two eyes' views (`0x0012F62C`, docs/startup-world.md), which the tests of the event answer (`WayInParts`). Tests: `way_in`, `way_in_room`,
`way_in_maps` and `way_in_parts` (`tests/differential/test_way_in.py`, `tests/objects/way_in.py`).

W3, in `src/game/common/world_kind.cpp`, with the kind's parts in `map_course.cpp`, `effect_holder.cpp` and `msg_mgr.cpp`: a kind made ready and dropped, the task's prepare, enter and exit
(`0x0014B0D0`, `0x0014B0C0`, `0x0014B08C`) and the maker of the stage's task (`0x00688770`). `KindParts` names what is not ported: the menus (`0x0051A350`,
`0x00518D08`) and what Link holds (`0x002D455C`). The actors' end (`0x004C45C4`) and the stage's task (`0x00518CCC`) are W4's. The sound's three
(`0x004EA08C`, `0x004E985C`, `0x004E977C`) are W14's. The world calls these functions as its task of the kind is made and ended.

**W4**, in `src/game/common/world_stage.cpp`: the task "TaskStage" (`0x00518CCC`) with its prepare, enter, calc and exit, the stage made ready and dropped, and what each of the objects it goes through does
for it. `ArrivalParts` names what it calls that is not ported, each a stop: the menus' two (`0x00519594`, `0x0051C900`), the cutscene's three
(`0x004B1A6C`, `0x004B0A0C`, `0x00122DC0`), the Shadow Link's three (`0x004C65B8`, `0x004C6838`, `0x004C77C8`), the save kept (`0x004C40E8`) and a thread's end (`0x0025D4F4`). It names six that are ported too, for the tests to note
when they come: Link's models (W16), the stage itself, Link put at his door and the sound's three. Tests: `world_stage`, `world_stage_fields`, `world_stage_made`, `world_stage_alone`, `world_stage_stops` and `world_stage_gone` (`tests/differential/test_world_stage.py`,
`tests/objects/world_stage_read.py`): at each of the sixteen both sides note how everything these functions write stands at that moment, so the order of the rest is compared too.

W15, in `src/game/player/link_models.cpp`: Link's models and motions, made with the world, and what a new kind of place asks of the player (`0x005183A4`). docs/link-models.md has what each table holds and
when each file is read.

**W16**, in `src/game/player/link_models.cpp` and `flat_link.cpp`: Link's models as a stage is made ready (`0x001DCD9C`, `Player::makeModels`; step 4 above). His items' models are read again when what he has of
them changed. Then each of his 25 things lets go of the instances it had, which are made again as he is put at his door, and his painting gets the bodies for his clothes and his picture. The stage's own motions are
given to both animators that move him. Last his machine notes whether the places he stands on are kept there (+0xD0, `0x002914B0`): they are, but in rooms 2, 0xF, 0x11 and 0x24 of kind 0 and rooms 8, 0x11 and 0x1A of
kind 1. docs/link-models.md, "The painting", has the bodies. Test: `link_arrives` (`tests/differential/test_link_arrives.py`, `tests/objects/link_arrives_read.py`).

W5, in `src/game/graphics/place_light.cpp` and `scene_env.cpp`: a place's light, made ready and dropped (docs/lighting-setup.md, "A place's light"). `0x00271494` in the table above is
its first part. It took five functions that the list below leaves out or gives to L6 (`0x0016A91C`, `0x0016B2E4`, `0x001B78E0`, `0x001E0B94`, `0x0026FB30`) and the reset and read
of a stage's environment (`0x00387E0C`, `0x00387D10`). `0x00270E38`, which gives an area its lights, came after it (docs/lighting-setup.md, "An area's lights").

**W17**, in `src/game/common/place_request.cpp` ("Asking for another place", below), with the stage's and its rooms' destructors in `stage_object.cpp`. `PlaceParts` names what it calls that the tests answer: the two calls that tell the
music (`0x004EAD1C`, `0x004EB254`, W14's), the room a way in leads to made ready (`0x002769DC`) and its light (`0x002724E0`), which are ported, and one that is not: where the camera is when Link is flat (`0x0034F08C`). The new stage's task (`0x00518CCC`) is made through `KindParts`. Whether Link may leave (`0x0053FD30`) is
asked of Link's machine (`StateMachine::check53FD30`). Tests: `place_request`, `place_request_walk`, `place_request_maps` and `place_request_down` (`tests/differential/test_place_request.py`, `tests/objects/place_request.py`).

**Into the next room** (the section of that name): `askRoom` and `askFlatRoom` in `place_request.cpp`, the rooms in `stage_object.cpp`, the collision's list in `collision_mgr.cpp`, the light in `src/game/graphics/place_light.cpp` and the
pictures in `holder_2c3034.cpp`. What a room does as its things come (`0x0016E930`, `0x0016E8F8`) is ported (docs/stages.md); the writer of a machine's changes (`0x0010BEB4`) is a stop. Tests: `next_room_ask`, `next_room_ready`, `next_room_light`, `next_room_pictures` and
`next_room_maps` (`tests/differential/test_next_room.py`, `tests/objects/next_room.py`): the rooms' own handlers are answered on both sides, and the light is by itself.

**How it is told it is over**, in the same file, with the other rooms in `stage_object.cpp` and the map in `dungeon_map.cpp`. **One stop of its own is left**, the writer of a machine's
changes (`0x0010BEB4`). Tests: `way_in_over`, `way_in_over_rooms` and `way_in_over_map` (`tests/differential/test_way_in_over.py`, `tests/objects/way_in_over.py`), on a made-up stage and made-up pictures. The rooms filled and emptied have `room_states`, `room_fill`, `room_actors_gone` and `room_states_player` (`tests/differential/test_room_things.py`), the last on a dungeon and a house of the player's own.

**What each reads of those before it**, so why the order matters:

- All are made in the current heap, the scene's. They lie in it one after another, so another order is another layout.
- The lights' files are read before StreetPass's Links, which are made only when the engine's +0x25 is 0.
- The world gets its place among the listeners as soon as the events are there, but not with +0x25 at 2.
- The events keep the address of the game's first controller, so the input is there before the world.
- The course's object reads `Mapdata.byaml` and then `MapIcon.byaml` as it is made. It also puts 40 areas on a map of 8 by 8 squares, once for the whole run of the game (`0x001B9688`). An
  area is one square or four, and one that is said to be apart is on none. Two name the same square: the later one has it.
- The actors' object gives its heaps out at once (`0x004C58F0`), before Link's models are read into what is left.
- While Link's models are made, `0x0070BB68` is 1, and after them -1: it is the kind of shadow a model is made with.
- The race's object comes before the save. The save is handed out only when its byte +0x1600 is 0.
- The scene's own prepare (slot +0x6C) comes after all of these, and the kind's task after that, as the scene's child.

**What ends with the scene.** `0x004EFCA0` tells Link's part and the lights, lets go of one archive of the play's layouts (number 8, only with +0x25 at 0), and clears the 0x60 bytes that
the race keeps of the save. The objects themselves go when the scene's heap is destroyed. Each clears its own pointer. Only three do more:

- the world leaves the events' list if it is still in it;
- the events tell everyone in their list that they are out of it, so either may go first;
- the collision's loader leaves the resource manager.

What asks for collision (`0x004EE484`) leaves its two lists by itself. The map of 8 by 8 squares stays.

**Tests**: `world_kind` (`tests/differential/test_world_kind.py`, `tests/objects/world_kind_read.py`) starts where the title's scene has made the world, and goes from one kind to the next the game's way: the
task of the old kind killed, the new one made. It does so for the 30 kinds with a course in the player's files and compares everything after each. Then come the developers' kinds and made-up states.

`world_start` (`tests/differential/test_world.py`, `tests/objects/world_read.py`) makes the world whole with every stop answered on both sides, compares every byte of every
object and both heaps, the camera values and the race among them, ends it and destroys the heap; it stops at each stop in turn; and it runs each object alone, made twice, with no room, and let go. `world_leave_effects` lets the
effects' files go. `world_events`, `world_step` and `world_drop_bch` (`tests/differential/test_world_step.py`, `tests/objects/world_step.py`) run W6 on made-up events, listeners, rooms, timers and files, with what is not ported
answered on both sides and what it is given compared. `title_made` runs the title's prepare, enter and exit with the real world. There the engine's +0x25 is 2: the world doesn't listen to the events,
and what only the main game needs (`0x004C6668`, the layouts' archive 8) is left out.

**W12**, in `src/game/common/follow_parts.cpp` and `angle_leaves.cpp` (and, from before, `follow_view.cpp` and `world_objects.cpp`): what the camera's frame asks for beside its own work: the angle it stands at, the places it keeps in sight, the look about with
the control pad, Link kept in the picture, and the target held in the room's area. docs/stages.md, "The view that follows Link", says what each works out and how `0x0034F96C` uses them. `follow_parts` and `play_camera` run them.

**W10**, in `src/game/common/follow_step.cpp`: that frame itself, `0x0034F96C`, with `0x00553E4C`, `0x005569A4` and `0x00556A90`; the other three were ported with the views (`follow_view.cpp`). docs/stages.md, "The view that follows Link: its frame", says what it does in its order, and **when it asks for each of W13's**: they are a flat Link's view, but for `0x0036F874`. `follow_step_first`, `follow_step_second`, `follow_step_stops`, `follow_step_drawn` and `follow_step_walks` compare it with the original's.

## Into the next room

A dungeon, a cave or a house is one stage, with its rooms side by side. Walking from one into the next loads nothing: Link's code has the entrance he goes through (`0x00290EA8`), and it names the room it leads to. `0x002FD5E4` asks for the event of kind 2 with it,
and `0x002FDB40` for kind 4 when he is flat on a wall. The entrance alone says which room it is: nothing here looks where he stands, so two rooms behind one edge make no difference, and the room he is in is made ready like any other. An entrance
into no room (-1) isn't checked for: the original reads before the rooms then, and ours stops.

**On foot**, once the events' object has taken the event (it is refused with no such object, when none may be asked, and when this one runs or waits already; then only +0x12 has been cleared):

1. The event has the room he was in and the one he goes to. It takes the camera's own pitch, yaw, distance and depth as they are.
2. It works out where the camera is to be in the new room (`0x002FD2CC`), held in that room's camera area.
3. It picks how fast the camera goes there: **20 frames when a link of the new room names the one he is in, and 45 when none does**, with a slow start and end both times. The two are compared by the rooms' "UNQ".
4. The room is made ready (below).
5. When the caller wants the pictures of what stays behind (one crossing in the game does: docs/startup-world.md, "The picture under the world"), the other rooms' things are gathered and drawn into them.

**Flat on a wall** the camera isn't the event's: it follows him along the wall. So there is only the room before, the room after, and step 4.

**A room made ready** (`0x002769DC`, `StageObject::enterRoom`). It runs as the walk begins, not at its end:

- The stage has the room as the one he is in, and the last as the one before. So all that asks where Link is gets the new room from then on, while he still walks.
- The collision is told (`0x004A8610`): that room and each whose links name it go to the end of its list at +0xBF3C, unless they are in it. None is taken out here: only the end of the stage does that. So the list holds all the rooms he has been near.
- The light changes at once (`0x002724E0`, below).
- That room, and each whose links name it, is to have its things there: a room that sleeps or goes begins to fade in (1), or has them at once (2) when the caller says so, as at the start of a stage. One that fades in or is there already is left alone.
- The camera area of the room he is in now forgets the camera's last place.
- In a dungeon (kinds 9 to 0x15) the room's bit is set among those seen (`0x0016E8A8`), by its number on the map (`ARG` 10). That is what takes its cover off the map when the map is next drawn.

The other rooms aren't touched. They go when the event is told he is there ("The other rooms", above).

**Its light** (`0x002724E0`; docs/lighting-setup.md has where the areas come from). Each room of the stage is given its area anew: the first whose numbers hold the room's "UNQ". Then the area he is in is picked by the flags as they are now. An area for no room in particular whose flag is as it
asks wins at once. Otherwise, of those that name this room, the one whose flag has the highest set, then the highest number, wins. The new area's color set, places, colors and effects are there in the same frame: nothing fades. In a dark area in the kinds 0x18 to 0x1A bit 3 of the render singleton's +0x2C1F is
set, elsewhere cleared; what that does in play is not checked.

**The things left behind, for the pictures** (`0x00276D80`). Each room that isn't asleep, but for the new one and those whose links name it, gives the meshes of its things to the array the pictures are drawn from, and they are drawn nowhere else then. Link's own are left out. Each room empties the array first, so only the last room's are in the pictures.
A thing belongs to a room by its entry (`0x005478B0`): one that is made anew each time (no "SER") also when it has no room, one with a serial only when its profile's +0x21 is 1.

## Asking for another place

`0x004EF418` takes the place wanted, a way to fade (0: the game picks it) and whether the whole kind is to be made anew. 25 places in the code call it: doors and stairs (`0x005416A0`), warps, cutscenes, the
file select. It doesn't change the place. It tells one fader which task is to go and which one to make in its stead, and the fader does it once the screen is covered.

| what it finds | what it answers | the task that goes | the task made |
|---|---|---|---|
| the engine has no scene (+0x28) | yes, and does nothing | none | none |
| a place asked for already (+0x48 is not -1) | no | none | none |
| Link may not leave (`0x0053FD30`) | no | none | none |
| a fader at work, the old task on its way out already, or no stage's task to replace | no, but the picture beside "loading" may have been changed | none | none |
| the same kind of place, both stages of the same sort of memory (`0x004EE86C`), not the whole kind | yes | **the stage's** (`0x0014AFE8`, `0x00518B3C`); the kind's stays | a stage's (`0x00688770`), under the same kind's task and kept at its +0xBC |
| anything else | yes | **the kind's** (`0x0014B00C`), and the stage's with it, as its child | a kind's (`0x006881E4`), under the scene's task and kept at the world's +0x10. It makes its own stage's task as it is made ready (`0x0014B0D0`) |

**The fade.** With 0, a place of the same field (kinds 0 and 1) and the kinds 8 and 0x26 get the fade 5. All others get 0, the loading screen, and the picture beside "loading" shows where he goes (`0x0043BC3C`): Hyrule's
for its field, houses, caves and dungeons (kinds 0, 2, 4, 9 to 0xC, 0x12 and 0x16), Lorule's for its own (1, 3, 5, 0xD to 0x11, 0x13 to 0x15, 0x17 to 0x1A), both for the rest. There are 14 fades to ask for.

**With a yes**, in this order: the old task is on its way out (its state is 5) but goes on running; the place is written at +0x48; the event of a way in is asked for as it is (`0x00292528`), so an event runs while the screen closes; the music is told; and, when only the stage goes, +0x7ABE of `0x0070C8E0` is cleared.
The fader takes some frames to cover the screen (31 calls of its calc for the fade 5). In one of them, with all covered, the old task's exit runs and its memory goes, and only after that is the new one made. The test follows a change of kind to the end, until the
new kind's task is entered and the fader is free again. Between the two, the pointer to the old task (the world's +0x10, the kind's +0xBC) still leads to where it was. Nothing asks by it then: +0x48 refuses every request, until the new place is being made ready and becomes the current one.

**Three places are kept for later**, and each has its own call: +0x3C (`0x004EFA7C`) and +0x24 (`0x004EFAB0`), which first clear all that is remembered of the stages of this kind (`0x004AB708`), and +0x30 (`0x004EFAE4`), which doesn't. The clearing isn't undone when the
request is then refused.

**What waits for an event to be over.** The world listens to the events (`0x004EF2E4`). When one is over, or none runs, and +0x63 is set, Link walks in by the entrance kept at `0x0070C8E0`'s +0x10. That is the second half of a step over into the next field. Otherwise,
with +0x64 set, the place at +0x54 is asked for, by the fade 5. Either byte stays set until it worked, so it is tried again each frame.

## What takes a place down

The task being replaced runs its exit, then its memory goes, and with it every object still in it. From the inside out:

**The stage** (`0x00518BCC`, `0x004EFCE8`). Ran, when the room behind the file select changed:

1. +0x60 is set, so the world's step stops.
2. Three of the shadows' shapes are forgotten, then the running effect and sound links stop.
3. The lights.
4. The list that counts down is emptied.
5. **Everything alive**, each with its own destructor (`0x004C5AF0`).
6. The stage: its rooms and what they hold (`0x004AD918`); then StreetPass's Links.
   The stage object itself goes later, with its memory (below).
7. The events: those that go with the stage are dropped from both queues and the current one is ended if it is one of them; then the next one starts (`0x004CD4D4`).
8. The sound, the menus, and a cutscene if there is one.
9. Every kind of actor whose models came with the stage forgets them (`0x0026110C`): the files' memory goes with the stage's.
10. The stage's memory is forgotten (+0x6C, +0x70), all effects stop, and three switches of the picture go back.
11. Every thread in the list at `0x007125B0` +0x20 is ended (`0x001E252C`), the engine's +0x24 is 1 until the next stage's enter, and the screens are cleared to a color each frame (`0x0014A998`).

**The stage object's own end** (`0x0027735C`) comes as the memory it is in is emptied, or its heap goes. It clears +0x3C of `0x0070C8E0`, then its 64 rooms go, the last first (`0x0016F13C`). A room leaves the collision's list at +0xBF3C if it is in it, and
does nothing else: the blocks it holds lie in the same memory. **What still points to it after that:** `0x0070C8E0`'s +0x38, and each camera area's room. So nothing may ask for the stage before the next one is there, on the 3DS as here. The collision's object is the scene's, and outlives every stage.

**The kind** (`0x0014B08C`, `0x004EE5AC`), after its stage. Ran, on the way to a dungeon and at the title's end: the lights' second set, the list, Link's
part, the actors that belong to the kind, the course, the messages, the events, the sound, the menus, the kind's memory, its effects. Last +0x61 is set.

- **The kind's flags are saved first**, with the course: into the save's entry for the kind, if the kind is below 0x20 and the save's byte +0x1600 is 0. Part of them goes to one entry
  shared by a whole world.
- What Link holds is remembered (his part at +0x40C), and the actors not yet going are told to go.
- **It waits for the loading thread.** If a file is still being read, the game sleeps 4 ms at a time until it is done. It is the only wait here.
- What stays from the old kind until the next one is ready: the map's current kind, the dungeon's heap at +0x74 and the two pointers to what shows the messages (+0x60 and +0x64 of the
  message manager). Their memory goes right after, with the task's heap or as the resource slot is emptied, so none of them may be used between two kinds.
- A kind dropped twice does no harm. The exit also empties one of the picture's lists (`0x0070B960`, +0x1870).

**The scene** (`0x0025D92C`, slot +0x68, `0x001E30E0`), last. Ran, when the untouched title starts the game: Link, the lights, the menus' and the race's leftovers
(`0x004EFCA0`), the effects of the whole game (`0x002E4324`) and the links. The world object and the ones in the table above go with the scene's memory.

## Stepping over without a load

`0x004EE86C` says which stages can be walked between: those of kinds 0 and 1, but for a few numbers (0, 0x25 and 0x2C of kind 0, 0 and 0x26 of kind 1). It has an answer
for kind 0x20 too, the E3 demo's field, but its first check turns that kind away before it is reached. For the others, `0x004EE8DC` splits the
stage's memory into two halves (+0x6A says which is in use). For all others both pointers hold the one block.

1. A door or an edge (`0x005416A0`) calls `0x004EF06C` with a neighbor. If it may be walked to and no step is waiting, the place becomes the current one,
   its archive is read and opened, and +0x68 is set.
2. At the end of the world's step `0x004EF7EC` waits for the picture's commands, swaps the halves and empties the one it takes. It drops the
   lights, the list, the rooms and the menus' part, and makes the new ones in the same calc. **The old stage's actors live on.** +0x63 is set.
3. An event takes Link and the camera across (`0x002FDBC4` and its class). At its end `0x004EF004` drops the old actors, empties their half and sets
   +0x67, and the next calc lets the old files go ("The event of a way in", above).

Ran with steps 1 and 3 called by hand, between two neighbors of Hyrule's field, both ways. The new stage stood one calc after it was asked for, as the harness answers a read at once.
W14, in `src/game/sound/world_sound.cpp`: all of it (docs/sound.md, "The world's part in the sound"). The list below was 1,084 bytes short: `0x00537F50` and `0x0025954C` are
one instruction each and run on into `0x00537F54` (396 bytes) and `0x00259550` (688). It also took what those call and nothing had ported: `0x002DEE24`, `0x004EA028`, `0x004EADBC`,
`0x004EB350` and `0x00407EF8` (472 bytes). `0x00294B24` is `0x0029450C` a second time.

## The next stage

W18, in `src/game/app/resource_root.cpp` (`ResourceRoot::readNextStage`, `changeStages`, `replaceRecord`, `readStreamed`) and `src/game/graphics/render_mgr.cpp` (`BchResource::leaveVram`; docs/bch.md, "Back from
VRAM"). What asks for it is "Read ahead" below; what takes it as Link walks over (`0x004EF06C`, `0x004EF7EC`) is W19's, read here but not ported.

**When, and which one.** A field has shapes laid along its edges that are never seen, the actors named `AreaLoad` (number 358, made by `0x0060A600`), each naming one neighbor. As long as Link stands in one and may
leave (`0x0053FD24`), it asks for its neighbor, every frame (`0x004C5D28`, the slot +0x4C of docs/stages.md's clips, then `0x004EF64C`). So **the game doesn't guess from where Link is heading: it reads the
neighbor whose edge he is near.** The player's stage files have 159 of these in 70 stages, all of them fields of Hyrule or Lorule, most a strip 4 or 5 deep and as long as the way out is wide. Each names a place that an
edge or a door (`AreaChangeScene`) of the same stage leads to as well.

**What the asking does** (`0x004EF64C`):

| the thread that loads (`BackgroundLoad`) | the place | what happens |
|---|---|---|
| idle | the one held already (+0xD4, +0xD8 of the world) | nothing: it is there |
| idle | another | the held one is forgotten, and the thread is given the neighbor's archive to read |
| busy | the one it reads | nothing |
| busy | another | the byte that stops a read (+0x1FF0 of the resource root) is set. The neighbor is asked for again the next frame |

Below 3 at the world's +0x80 it does nothing.

**Which thread.** The archive is read and unpacked by `BackgroundLoad` (`0x003AE744` calls `0x001E1A88` through `0x004EF628`), while the game goes on. The rest is the main thread's, in the calc that crosses the edge (`0x004EF06C`):

1. It waits for the thread if it still reads. If what is held is not the wanted place, it reads the archive itself, and the game stands still meanwhile.
2. The archive takes the old stage's place in the root's table (`0x001E06AC`). **The old one is kept, with its place**, so walking straight back reads nothing.
3. The two stages change slots (`0x001E1D44`).

**The memory.** A stage's files have two slots, 4 and 5, and the root's +0x1FA0 says which is being played. A neighbor is always read into the other one: that heap is emptied first, so only one neighbor is ever held. A
heap for the archive is made in it and cut to its size, and what is left is the stage's own ("Sub"), for what its actors load.

**What leaves VRAM.** There is one part of VRAM for a stage's models (slot 3), and the new stage needs it. So at the crossing every file of the old stage that has something there is set up again in main memory, in slot
6's heap, and its models are told. The old stage can then still be drawn while Link walks over.

**The reader that can be stopped.** `0x001E1A88` can also read in pieces of 0x25800 bytes (`0x001E14F8`), looking at the byte that stops it between them. It gives up only when less than 0.3 of the file is there: past that it finishes.
Both of its callers ask for the whole read (`0x004EF1C8`, `0x004EF63C`), so the pieces are never used, and the byte `0x004EF64C` sets stops nothing. It is ported, never called.

**Read ahead.** The strips are `AreaLoad` (`src/game/actor/area_change_clip.cpp`), the asking is `Object00709DF8::readAhead` (`src/game/common/read_ahead.cpp`), and the thread's part is `BackgroundLoadThread`'s `request`, `work` and
`waitIdle` (`src/game/app/game_threads.cpp`). Whether Link may leave is asked of his machine (`StateMachine::check53FD30`).

- **A request never runs at once.** `0x003AE7F4` copies it, resumes the thread and only then writes that there is one (+0x10C). The thread is above the main one, so it runs at the resume, finds nothing and parks. It reads when
  the parked threads are next woken (`0x001E2720`), which the game's frame does once (`0x00323178`).
- **The wait** (`0x003AE7C4`) sleeps 4 ms again and again until +0x10C is 0, through `0x001E256C`, told not to wake the parked threads. So a request made and waited for with no wake between never ends: ours did that when a break made
  it happen, the original was only read, and whether the game ever comes to it is not checked. Its two callers are `0x004EE5AC` and `0x004EF06C`.
- **A place whose file is not there** is held as nothing (+0xD4 null), so it is asked for again each frame.
- **The processor's share.** While it reads, the original asks the console for 30% of the second processor, and 20% after (`0x00102E08`). A PC has no such limit (docs/fixes.md).

**Not checked**: what moves the world's +0x80; the whole walk with the thread running (W19).

**Tests**, `tests/differential/test_neighbor.py` with `tests/objects/startup_neighbor.py`. `startup_neighbor_read` reads two real neighbors, each as the other would, and compares every file in them; then no such file, no
room, no heap, and the reader in pieces, stopped at the start of a chosen read rather than after a time. `startup_neighbor_leave` walks from one neighbor to the other and back with files of theirs in VRAM and models made of
them, and compares every byte written. `tests/differential/test_read_ahead.py` with `tests/objects/read_ahead.py`: `read_ahead_strip` makes the strips, from made-up records and from the file of one of the player's
fields, stands in them and beside them, and deletes them. `read_ahead` asks with the game's threads running, through to the archive in memory: the strips of `FieldLight22` and `FieldLight19` stood in one after another; the same place
again, another while one is read, no such file, the wait at each point. A slow read takes virtual time, never the clock's. Link's own shape and his answer are the test's.

## The stories proposed

In porting order. Where "ran" is less than "bytes", the rest is reached only by code that was read.

| story | what it is | bytes | fns | ran | for players | the test that reaches it | needs |
|---|---|---|---|---|---|---|---|
| W1 (ported) | The world object, the scene that makes it, and the holders it makes | 5,500 | 34 | 5,416 | the place the rest of the game stands on | the scene's prepare with the other makers answered: every object made compared; its enter and exit | the start-up's stories |
| W2 (ported) | What is read once: each stage's camera values, the effects' and sounds' links, the race object | 3,332 | 12 | 3,128 | cameras framed as each place wants; actions find their effects and sounds | the makers called on the player's files, the tables compared | W1, M1, M2 |
| W3 (ported) | A kind of place made ready and dropped: its memory, messages, effects | 5,412 | 31 | 4,368 | a dungeon, a field or a house brings its own text and effects | `0x004EECD4` for every kind with a course, then `0x004EE5AC`; the objects compared after each | W1, W5, L9 |
| W4 (ported) | A stage made ready and dropped | 3,044 | 19 | 3,044 | you arrive somewhere, and it is cleared away when you leave | `0x004EE8DC` on a stage of each kind, one block of memory and two, then `0x00518BCC`; the calls' order and the objects compared | W1, W5, W8, W14, W15, L8, L10 |
| W5 | The place's light made ready and dropped | 7,058 | 21 | 7,050 | light, fog and color are right the moment you arrive | `0x0027170C` over the player's environments, after K4's set-up | K4, L6 |
| W6 (ported) | The world's step, and the events' queue in it | 3,040 | 19 | 2,936 | everything in a place moves, in the original's order; scenes and doors wait their turn | the step with made-up events in both queues and the actors answered; the flags +0x60, +0x65 to +0x68 each way | W1 |
| W7 (ported) | The event that brings Link into a place, or over into the next stage | 3,220 | 17 | 1,464 | the short walk in, and the glide when you cross an edge | the event run from its start to its end on a made-up path | W6, W9, P2 |
| W8 | The camera made, and put where a stage wants it | 4,432 | 23 | 4,432 | the view is right on the first frame | the maker, then a stage of each camera kind with Link at a door | L7 (ported) |
| W9 | The camera's step | 5,076 | 19 | 4,308 | the view moves and shakes, and the picture and the sound follow it | a camera moved by hand for some hundred frames, with and without a shake and a fade between two views | W8 |
| W10 (ported) | The camera that follows Link, 1 of 4: the function itself | 7,968 | 7 | 7,932 | the camera follows Link | `0x0034F96C` with what it calls answered; then whole, in a room | W9, W11 (ported), W12 (ported), Link's state |
| W11 (ported) | The camera that follows Link, 2 of 4: `0x0036FA58` and what it calls | 5,076 | 18 | 4,596 | the same | direct calls for made-up places and speeds of Link | W9 |
| W12 (ported) | The camera that follows Link, 3 of 4: `0x0034CE10`, `0x002E15CC` and the smaller ones | 6,432 | 17 | 4,740 | the same | each called on made-up views, at the edges of a room and off them | W9 |
| W13 | The camera that follows Link, 4 of 4: what never ran | 7,988 | 21 | 0 | the camera in the cases the runs did not meet | direct calls; first find which cases these are | W10 |
| W14 (ported) | The world's part in the sound | 7,164 | 35 | 4,268 | a place's music starts, fades and changes with what happens | the calls the sound gets, in order, for each part of a visit | ALBW-324 |
| W15 (ported) | Link's models and motions read | 5,696 | 12 | 5,696 | Link and what he holds can be drawn | the holder made, then a stage's files; the tables compared | M1, K6 |
| W16 (ported) | The flat Link read | 4,204 | 13 | 3,764 | Link can become a painting | the same, for the flat Link's model and clips | W15, M2 |
| W17 (ported) | Another place asked for | 2,756 | 20 | 976 | doors, stairs and warps lead somewhere | every answer of `0x004EF418`: refused, the same kind, another kind; both tasks' exits follow | W3, W4, W6, W14 |
| W18 (ported) | The next stage read while you play | 4,260 | 12 | 3,460 | no wait at the edge of a field | `0x001E1A88` on two neighbors, the file's parts compared | none of these |
| W19 | Walking over into the next stage | 4,952 | 20 | 4,204 | the fields are one piece of land | the walk both ways between two neighbors, then the old one dropped | W7, W17, W18, L10 |
| **all** | | **96,610** | **370** | **75,782** | | | |

**The order.** W1 to W4 bring a place up and take it down, with W5, W8, W14 and W15 before W4 calls them. W6 makes it move. **W8 depends on nothing in this
list**, so the camera can start at once: W8 and W9 give a camera that stands and moves, W11, W12 and then W10 the one that follows Link. W17 opens the doors. W18 and W19 join the fields' screens.
Until its actors are ported a place stands still and empty, so W1, W4, W6 and W9 are the four that show most.

**ALBW-330** is W8 to W13. Its functions `0x0034F96C` and `0x00120FBC` (ported with P2) are here and in P2 (docs/file-select.md). W10 is nearly one function and can't
be cut smaller. W13 never ran. Its line through the collision (`0x004A8030`) is needed by two of Link's stories too (H9 and H11, docs/link.md). That one and what it asks are C2 to C6 of docs/collision.md.

**Left out, with why:**

- **Everything alive, Link included.** The actors' own code is by far the most: about 247 KB with no story ran over all the runs. Link made
  (`0x005182D0`), put at his door (`0x001DB8D8`) and taken out (`0x00518488`) have their own survey: docs/link.md, "Making Link", stories H1 to H12 (H1, the first and the last, is ported). `0x005183A4` came with W15.
- **The HUD and the menus.** The world only calls their holder (`0x00518D08`, `0x005191F4`, `0x00519594`, `0x0051A350`, `0x0051AA64`, `0x0051C3C8`, `0x0051C900`), but in the
  game itself that makes every screen: 65 KB ran. What of it one screen keeps is a design question first (docs/hud.md, docs/menu.md). docs/game-menus.md maps it, with its stories.
- **Cutscenes**: `0x004B1A6C`, `0x004B0A0C`, `0x004B77C4`, `0x00122DC0` and the script reader under them (`0x004B79BC`, 5,080). 9 KB ran before the run ended.
- **The events that belong to one actor** (built on `0x00230DD0`, "The events that others are made of"): with their actors. How `0x00230DD0` steps, and its state CameraMove, are left too.
- **StreetPass's shadow Links**: `0x004C6668`, `0x004C6DD0`, `0x004C77C8`, `0x004C65B8`, `0x004C6838`.
- **An open message's step** (`0x0030C78C` and what it calls, about 2.6 KB): it goes with the messages' window.
- **The music machine** under W14 (`0x004EB9F4`, `0x0025AA50`, `0x002599A4` and nw::snd below them): docs/sound.md's.
- **What has a story**: K, L, T, F, M and P in the three surveys' tables, and what ALBW-332, 333, 337 and 341 port.
- **The harness's side**: the C++ runtime and the containers' destructors, which each story takes as it meets them.

## How it was measured

The original ran in the test harness from the start of the program, through the first scene and into the title. Every call was
recorded with its caller, by thread and by part of the run. Six runs:

- the title left alone until it starts the game by itself, 3,727 calcs;
- the title up to calc 195, and the file select with a room change (1,500 calcs), both with every call of single frames in order;
- the same room change with the place rewritten on its way into `0x004EF418`, to a dungeon;
- two with the step over called by hand, `0x004EF06C` and later `0x004EF004`, at the end of the world's step.

A function belongs to a story when it is not ported, has no story yet, and is called from the story's functions, in a run or by a direct
call in the code. So the unseen half of a function that ran is counted, but a class reached only through a pointer that never ran is not.

## Not checked

- **The game itself.** All runs but the last calcs of the first had the engine's +0x25 at 3, the room behind the file select. When the untouched title starts the game, its
  world was made with +0x25 at 0 as far as the cutscene's script, where the harness stopped at a bad read. No frame of the game itself ran.
- So the HUD's, StreetPass's and the race's work in a frame, a cutscene, and an open message were read only.
- A door used by Link: the asking came from the file select, the step over from the test. The delegate at `0x006947EC` (`0x004EF2E4`), which sends Link on after a step over and
  starts a warp chosen on the map (+0x64), ran in the tests alone, on places given to it.
- What each of W13's functions works out inside; docs/stages.md, "The view that follows Link: its frame", has when each is asked.
- `0x004C40E8`, called for one stage of kind 8, was not looked into.
- What fills the list at `0x00706CC8`.
- Real saves (every slot was empty or just made), and a real console: the threads' order here is the harness's.

## The functions

"Ran" is where it was first seen: `title` before the room changed, `room` after a change within a kind, `dungeon` after a change of kind, `walk` in the step over, `end`
when the title starts the game, `-` never. "From" is one function that calls it.

| story | address | bytes | ran | from |
|---|---|---|---|---|
| W1 | 0014B148 | 64 | title | `0x006881E4` |
| W1 | 001B9688 | 212 | title | `0x004ADB44` |
| W1 | 001E30D0 | 16 | title | `0x0029B698` |
| W1 | 001E3134 | 52 | title | `0x0029B930` |
| W1 | 001E3168 | 4 | end | `0x004EE6C8` |
| W1 | 001E316C | 124 | title | `0x0049E3C8` |
| W1 | 00260D10 | 236 | title | `0x004EE6C8` |
| W1 | 00260E30 | 372 | title | `0x004EFB10` |
| W1 | 002738B0 | 16 | end | `0x004EFCA0` |
| W1 | 002E4324 | 124 | end | `0x001E30E0` |
| W1 | 00320D34 | 20 | end | `0x004EFCA0` |
| W1 | 00320D48 | 8 | title | `0x00172828` |
| W1 | 003F7C78 | 76 | end | `0x002E4324` |
| W1 | 004A26A8 | 8 | end | `0x004C90A4` |
| W1 | 004A26B0 | 84 | - | `0x004A26A8` |
| W1 | 004A90B8 | 104 | title | `0x004EE6C8` |
| W1 | 004A9948 | 100 | title | `0x003623F8` |
| W1 | 004AC7EC | 104 | title | `0x004EE6C8` |
| W1 | 004ACE20 | 980 | title | `0x004ADB44` |
| W1 | 004ADB44 | 612 | title | `0x004AC7EC` |
| W1 | 004C90A4 | 40 | end | `0x001E30E0` |
| W1 | 004CD000 | 148 | title | `0x004EE6C8` |
| W1 | 004CD45C | 112 | title | `0x004EFB10` |
| W1 | 004CD6EC | 220 | title | `0x004EE6C8` |
| W1 | 004EE484 | 188 | title | `0x00135C24` |
| W1 | 004EE540 | 108 | title | `0x0049B044` |
| W1 | 004EE6C8 | 420 | title | `0x001E316C` |
| W1 | 004EE86C | 112 | title | `0x004EF418` |
| W1 | 004EEFA0 | 100 | title | `0x001E316C` |
| W1 | 004EF258 | 140 | end | `0x0049B044` |
| W1 | 004EFCA0 | 72 | end | `0x001E30E0` |
| W1 | 004EFE54 | 420 | title | `0x004EEFA0` |
| W1 | 0051C60C | 48 | end | `0x004EFCA0` |
| W1 | 006881E4 | 56 | title | `0x0057D87C` |
| W2 | 00171E8C | 100 | title | `0x004EE6C8` |
| W2 | 001725D0 | 272 | title | `0x004EFB10` |
| W2 | 00172828 | 844 | title | `0x00171E8C` |
| W2 | 002E1BC4 | 224 | title | `0x003281AC` |
| W2 | 00328114 | 100 | title | `0x004EE6C8` |
| W2 | 003281AC | 1144 | title | `0x00328114` |
| W2 | 004A2650 | 8 | title | `0x004C8C3C` |
| W2 | 004A2658 | 80 | - | `0x004A2650` |
| W2 | 004A6CCC | 8 | title | `0x004C8C3C` |
| W2 | 004A6CD4 | 80 | - | `0x004A6CCC` |
| W2 | 004C8C3C | 428 | title | `0x001E316C` |
| W2 | 0058DCB8 | 44 | - | `0x001725D0` |
| W3 | 00115F34 | 752 | - | `0x0011624C` |
| W3 | 0011624C | 80 | - | `0x001E256C` |
| W3 | 00116534 | 4 | - | `0x00115F34` |
| W3 | 0014B08C | 52 | dungeon | `0x0049DA04` |
| W3 | 0014B0C0 | 16 | title | `0x0049F7D4` |
| W3 | 0014B0D0 | 120 | title | `0x0049D4A8` |
| W3 | 001BAAF4 | 412 | dungeon | `0x004AB5F8` |
| W3 | 001BC07C | 320 | dungeon | `0x001BAAF4` |
| W3 | 001DB518 | 8 | dungeon | `0x004EE5AC` |
| W3 | 001DB520 | 36 | - | `0x001DB518` |
| W3 | 001E0C38 | 36 | title | `0x0014B0D0` |
| W3 | 001E256C | 172 | - | `0x003AE7C4` |
| W3 | 00255070 | 176 | dungeon | `0x001DB518` |
| W3 | 002CB0C0 | 80 | title | `0x004ADFE4` |
| W3 | 002CB12C | 48 | title | `0x004ADFE4` |
| W3 | 002E2F20 | 88 | dungeon | `0x004EE5AC` |
| W3 | 002E3494 | 372 | title | `0x004EECD4` |
| W3 | 003AE7C4 | 48 | dungeon | `0x004EE5AC` |
| W3 | 0049D4A0 | 8 | title | `0x0014B0D0` |
| W3 | 004AB5F8 | 176 | dungeon | `0x004EE5AC` |
| W3 | 004ADDA8 | 308 | dungeon | `0x004EE5AC` |
| W3 | 004ADFE4 | 252 | title | `0x004EECD4` |
| W3 | 004AF000 | 376 | title | `0x004ADFE4` |
| W3 | 004C4364 | 124 | dungeon | `0x004EE5AC` |
| W3 | 004CD4D0 | 4 | dungeon | `0x004EE5AC` |
| W3 | 004EE5AC | 284 | dungeon | `0x0014B08C` |
| W3 | 004EECD4 | 716 | title | `0x0014B0D0` |
| W3 | 0050D454 | 40 | title | `0x004ADFE4` |
| W3 | 006880E4 | 124 | dungeon | `0x004ADDA8` |
| W3 | 00688160 | 124 | dungeon | `0x001BAAF4` |
| W3 | 00688770 | 56 | title | `0x0057D87C` |
| W4 | 0014AC28 | 28 | room | `0x004EFCE8` |
| W4 | 001B966C | 24 | room | `0x004EFCE8` |
| W4 | 001E18A8 | 480 | title | `0x00518C54` |
| W4 | 001E252C | 64 | room | `0x00518BCC` |
| W4 | 0026110C | 76 | room | `0x004EFCE8` |
| W4 | 003280C4 | 80 | title | `0x004EE8DC` |
| W4 | 004AD918 | 208 | room | `0x004EFCE8` |
| W4 | 004C457C | 72 | title | `0x004EE8DC` |
| W4 | 004C45C4 | 176 | room | `0x004C5AF0` |
| W4 | 004C5AF0 | 60 | room | `0x004EFCE8` |
| W4 | 004C8DE8 | 40 | title | `0x004EE8DC` |
| W4 | 004C90CC | 28 | room | `0x004EFCE8` |
| W4 | 004EE8DC | 1016 | title | `0x00518C54` |
| W4 | 004EFCE8 | 364 | room | `0x00518BCC` |
| W4 | 00518BBC | 16 | title | `0x0068AE90` |
| W4 | 00518BCC | 96 | room | `0x0049DA04` |
| W4 | 00518C2C | 40 | title | `0x0049F7D4` |
| W4 | 00518C54 | 120 | title | `0x0049D4A0` |
| W4 | 00518CCC | 56 | title | `0x00688770` |
| W5 | 0016AF1C | 456 | title | `0x00271494` |
| W5 | 0016B1B8 | 300 | title | `0x0027170C` |
| W5 | 0016C710 | 672 | room | `0x002738C0` |
| W5 | 001B7980 | 104 | room | `0x0016C710` |
| W5 | 002700A8 | 108 | dungeon | `0x00271360` |
| W5 | 00270114 | 204 | title | `0x002722F8` |
| W5 | 00271360 | 60 | dungeon | `0x004EE5AC` |
| W5 | 00271494 | 16 | title | `0x004EE6C8` |
| W5 | 002714A4 | 340 | title | `0x0027170C` |
| W5 | 0027170C | 604 | title | `0x004EE8DC` |
| W5 | 00272128 | 464 | title | `0x002725D8` |
| W5 | 002722F8 | 488 | title | `0x004EECD4` |
| W5 | 002725D8 | 1608 | title | `0x002714A4` |
| W5 | 002738C0 | 52 | room | `0x004EFCE8` |
| W5 | 0030059C | 388 | title | `0x00271968` |
| W5 | 00300780 | 82 | title | `0x00271968` |
| W5 | 0050419C | 796 | dungeon | `0x0027170C` |
| W5 | 005044B8 | 84 | title | `0x002738C0` |
| W5 | 00504AEC | 216 | dungeon | `0x0050419C` |
| W5 | 0053F9B8 | 8 | title | `0x00293F60` |
| W5 | 0053F9C0 | 8 | - | `0x0053F9B8` |
| W6 | 0016EC48 | 116 | title | `0x002771F4` |
| W6 | 001E0AF4 | 160 | walk | `0x004EFB10` |
| W6 | 002771F4 | 76 | title | `0x004AD81C` |
| W6 | 002CB110 | 8 | title | `0x004EFB10` |
| W6 | 002CB118 | 20 | - | `0x002CB110` |
| W6 | 003FD0C0 | 8 | walk | `0x0023387C` |
| W6 | 004331CC | 40 | walk | `0x001E0AF4` |
| W6 | 0049F634 | 84 | - | `0x004CD960` |
| W6 | 004AD81C | 252 | title | `0x004EFB10` |
| W6 | 004CD4D4 | 404 | room | `0x004CE004` |
| W6 | 004CD668 | 60 | title | `0x005027C4` |
| W6 | 004CD7C8 | 176 | title | `0x0030CE3C` |
| W6 | 004CD960 | 176 | title | `0x004CDBEC` |
| W6 | 004CDB2C | 192 | title | `0x004CD668` |
| W6 | 004CDBEC | 512 | title | `0x004EFB10` |
| W6 | 004CDDEC | 340 | title | `0x00292528` |
| W6 | 004CE004 | 4 | room | `0x004EFCE8` |
| W6 | 004EFB10 | 400 | title | `0x001E30D0` |
| W6 | 005568E8 | 12 | title | `0x004CDBEC` |
| W7 | 0012F62C | 304 | - | `0x002FDBC4` |
| W7 | 0019AD50 | 152 | room | `0x002FDBC4` |
| W7 | 001E8B20 | 8 | - | `0x002FDBC4` |
| W7 | 001E8B28 | 180 | - | `0x001E8B20` |
| W7 | 00276664 | 108 | - | `0x002FDE84` |
| W7 | 002FD2CC | 720 | - | `0x002FDE84` |
| W7 | 002FDBC4 | 296 | room | `0x004CDBEC` |
| W7 | 002FDCEC | 312 | title | `0x004CD960` |
| W7 | 002FDE24 | 96 | - | the class at `0x006DE7F0` |
| W7 | 002FDE84 | 344 | title | `0x004CD960` |
| W7 | 002FDFDC | 12 | - | the class at `0x006DE7F0` |
| W7 | 002FE07C | 40 | end | `0x0049B044` |
| W7 | 00361658 | 20 | room | `0x002FDBC4` |
| W7 | 005027C4 | 56 | title | `0x0013636C` |
| W7 | 0053B3E8 | 328 | - | `0x002FDBC4` |
| W7 | 00549B1C | 180 | title | `0x004C5100` |
| W7 | 00549BD0 | 64 | title | `0x00584B1C` |
| W8 | 001214F4 | 168 | title | `0x00121DF8` |
| W8 | 00121C24 | 428 | title | `0x001222A0` |
| W8 | 00121DF8 | 124 | title | `0x004ED2F4` |
| W8 | 001222A0 | 284 | title | `0x004ED898` |
| W8 | 0012FD38 | 124 | title | `0x0012219C` |
| W8 | 0013080C | 176 | title | `0x0012219C` |
| W8 | 00152078 | 56 | title | `0x001212EC` |
| W8 | 001E81A8 | 192 | title | `0x001214F4` |
| W8 | 001E89AC | 196 | title | `0x001E81A8` |
| W8 | 001E8DA8 | 160 | title | `0x00121C24` |
| W8 | 00261574 | 64 | title | `0x002E1A5C` |
| W8 | 002E1588 | 68 | title | `0x00351964` |
| W8 | 0034CC9C | 372 | title | `0x00351964` |
| W8 | 0034F5B8 | 424 | title | `0x001E81A8` |
| W8 | 00351964 | 648 | title | `0x001E81A8` |
| W8 | 00351BEC | 4 | room | `0x001E89AC` |
| W8 | 00351CF8 | 68 | title | `0x00121C24` |
| W8 | 003704C8 | 148 | title | `0x00351964` |
| W8 | 004ED2F4 | 160 | title | `0x004EE8DC` |
| W8 | 004ED394 | 116 | title | `0x004EECD4` |
| W8 | 004ED408 | 100 | title | `0x004EE6C8` |
| W8 | 004ED868 | 48 | title | `0x00351964` |
| W8 | 004ED898 | 304 | title | `0x004ED408` |
| W9 | 00115194 | 56 | title | `0x00149D90` |
| W9 | 00121634 | 1520 | title | `0x0012219C` |
| W9 | 0012219C | 260 | title | `0x004ED740` |
| W9 | 0012F60C | 32 | title | `0x0012219C` |
| W9 | 0012F75C | 32 | title | `0x0012219C` |
| W9 | 0012FDD0 | 624 | title | `0x004ED740` |
| W9 | 0013031C | 24 | title | `0x00121634` |
| W9 | 00149D90 | 8 | title | `0x004ED740` |
| W9 | 00149D98 | 768 | - | `0x00149D90` |
| W9 | 001E8C8C | 284 | title | `0x00121634` |
| W9 | 002E19EC | 112 | title | `0x001E8C8C` |
| W9 | 004904CC | 276 | title | `0x00121634` |
| W9 | 00498514 | 80 | title | `0x00121634` |
| W9 | 004997A0 | 96 | title | `0x00149D90` |
| W9 | 004D7FBC | 152 | title | `0x003517A4` |
| W9 | 004D84E8 | 96 | title | `0x00121634` |
| W9 | 004ED740 | 296 | title | `0x004EFB10` |
| W9 | 00548610 | 180 | title | `0x001E8C8C` |
| W9 | 00554DC0 | 180 | title | `0x001E8C8C` |
| W10 | 0029F9D0 | 76 | title | `0x00351964` |
| W10 | 0034F96C | 7560 | title | `0x001E8C8C` |
| W10 | 00542330 | 32 | title | `0x0034F96C` |
| W10 | 00553E4C | 120 | title | `0x0034F96C` |
| W10 | 005548EC | 144 | title | `0x0034F96C` |
| W10 | 005569A4 | 24 | - | `0x0034F96C` |
| W10 | 00556A90 | 12 | - | `0x0034F96C` |
| W11 | 0029FA1C | 136 | title | `0x0034F96C` |
| W11 | 0036F590 | 312 | title | `0x0036FA58` |
| W11 | 0036FA58 | 2672 | title | `0x0034F96C` |
| W11 | 004D80A4 | 72 | title | `0x0029E9F0` |
| W11 | 004D8490 | 88 | - | `0x0036FA58` |
| W11 | 0053B588 | 296 | dungeon | `0x00581D48` |
| W11 | 0053F400 | 8 | - | `0x0036FA58` |
| W11 | 0053F408 | 16 | - | `0x0053F400` |
| W11 | 0054729C | 48 | dungeon | `0x0036FA58` |
| W11 | 005472CC | 260 | dungeon | `0x0036FA58` |
| W11 | 00547D48 | 188 | - | `0x00589050` |
| W11 | 005581D4 | 276 | title | `0x0034F96C` |
| W11 | 005582E8 | 136 | title | `0x0036FA58` |
| W11 | 00581D48 | 24 | dungeon | `0x0054729C` |
| W11 | 00581D60 | 76 | dungeon | `0x005582E8` |
| W11 | 00588F20 | 8 | - | `0x0034F96C` |
| W11 | 00588F28 | 172 | - | `0x00588F20` |
| W11 | 00589050 | 288 | title | `0x0036FA58` |
| W12 | 002E11AC | 244 | - | `0x002E1424` |
| W12 | 002E12C0 | 356 | - | `0x0034F96C` |
| W12 | 002E1424 | 356 | title | `0x0034F96C` |
| W12 | 002E15CC | 824 | title | `0x0034F96C` |
| W12 | 0034CE10 | 2312 | title | `0x0034F96C` |
| W12 | 0034DF14 | 292 | title | `0x0034F96C` |
| W12 | 003517A4 | 448 | title | `0x0034F96C` |
| W12 | 0048C028 | 112 | - | `0x00588CFC` |
| W12 | 004D838C | 260 | title | `0x0034F96C` |
| W12 | 0051D0B0 | 132 | - | `0x0034CE10` |
| W12 | 0051D2F4 | 136 | title | `0x004BE858` |
| W12 | 00541190 | 104 | - | `0x0034F96C` |
| W12 | 005549BC | 112 | - | `0x0034CE10` |
| W12 | 00558370 | 136 | - | `0x002E12C0` |
| W12 | 00581DAC | 76 | title | `0x003517A4` |
| W12 | 00588BF0 | 36 | title | `0x00135C24` |
| W12 | 00588CFC | 496 | - | `0x002E12C0` |
| W13 | 0012217C | 32 | - | `0x0034E344` |
| W13 | 0029F948 | 136 | - | `0x0034D780` |
| W13 | 0031E300 | 12 | - | `0x0034D780` |
| W13 | 0034D780 | 1288 | - | `0x0034F96C` |
| W13 | 0034DC88 | 576 | - | `0x0034D780` |
| W13 | 0034E038 | 780 | - | `0x0034F96C` |
| W13 | 0034E344 | 160 | - | `0x0034F96C` |
| W13 | 0034EFB0 | 220 | - | `0x0034F96C` |
| W13 | 0036F6C8 | 428 | - | `0x0034F96C` |
| W13 | 0036F874 | 424 | - | `0x0034F96C` |
| W13 | 0048B57C | 88 | - | `0x0034E038` |
| W13 | 004A8030 | 724 | - | `0x0036F6C8` |
| W13 | 004A97F8 | 336 | - | `0x004A8030` |
| W13 | 0052E440 | 8 | - | `0x0034D780` |
| W13 | 0052E448 | 12 | - | `0x0052E440` |
| W13 | 00541C38 | 900 | - | `0x0034DC88` |
| W13 | 0055497C | 64 | - | `0x0029F948` |
| W13 | 00554D78 | 8 | - | `0x0034D780` |
| W13 | 00554D80 | 64 | - | `0x0029F948` |
| W13 | 00559C64 | 660 | - | `0x0034DC88` |
| W13 | 00589170 | 1068 | - | `0x0034F96C` |
| W14 | 00149D44 | 76 | title | `0x004E9584` |
| W14 | 002570F0 | 56 | title | `0x00149D44` |
| W14 | 002581CC | 56 | - | `0x00293F60` |
| W14 | 00258CCC | 40 | - | `0x00293F60` |
| W14 | 00258F24 | 56 | - | `0x002972C0` |
| W14 | 00259118 | 68 | - | `0x0029536C` |
| W14 | 002591B4 | 96 | title | `0x004E9584` |
| W14 | 00259214 | 240 | dungeon | `0x004E977C` |
| W14 | 00259304 | 76 | title | `0x004E985C` |
| W14 | 0025954C | 4 | title | `0x004E9C00` |
| W14 | 00259550 | 688 | title | `0x0025954C`, which runs on into it |
| W14 | 00259938 | 108 | title | `0x004E9584` |
| W14 | 0025B57C | 152 | title | `0x0025954C` |
| W14 | 00293F60 | 1188 | title | `0x004EA15C` |
| W14 | 00294B24 | 312 | - | `0x004EC784` |
| W14 | 0029536C | 304 | walk | `0x00296C48` |
| W14 | 00296190 | 576 | - | `0x004EB254` |
| W14 | 0029669C | 232 | - | `0x00293F60` |
| W14 | 002972C0 | 88 | - | `0x00293F60` |
| W14 | 0029753C | 56 | title | `0x004E9584` |
| W14 | 00297780 | 72 | title | `0x004E985C` |
| W14 | 00320EC4 | 92 | - | `0x004E9584` |
| W14 | 004E9584 | 504 | title | `0x00518C2C` |
| W14 | 004E977C | 64 | dungeon | `0x004EE5AC` |
| W14 | 004E985C | 364 | title | `0x0014B0C0` |
| W14 | 004E9C00 | 28 | title | `0x004EE8DC` |
| W14 | 004EA08C | 84 | title | `0x004EECD4` |
| W14 | 004EA15C | 24 | title | `0x004AD81C` |
| W14 | 004EAD1C | 160 | title | `0x004EF418` |
| W14 | 004EB254 | 252 | title | `0x004EF418` |
| W14 | 004EC784 | 356 | room | `0x004EFCE8` |
| W14 | 00537F50 | 4 | title | `0x004EAD1C` |
| W14 | 00537F54 | 396 | title | `0x00537F50`, which runs on into it |
| W14 | 00587BA8 | 56 | - | `0x0025B57C` |
| W14 | 00588268 | 236 | - | `0x00293F60` |
| W15 | 00133790 | 224 | title | `0x006901E4` |
| W15 | 001E1E84 | 36 | title | `0x003459C8` |
| W15 | 001E1EA8 | 36 | title | `0x00345F20` |
| W15 | 0028E064 | 32 | title | `0x00346538` |
| W15 | 003459C8 | 652 | title | `0x001DCD9C` |
| W15 | 00345C54 | 716 | title | `0x00346538` |
| W15 | 00345F20 | 1560 | title | `0x001DCD9C` |
| W15 | 00346538 | 1512 | title | `0x005183CC` |
| W15 | 003A56A8 | 744 | title | `0x00346538` |
| W15 | 0048BB30 | 24 | title | `0x00346538` |
| W15 | 005183CC | 136 | title | `0x004EE6C8` |
| W15 | 0055696C | 24 | title | `0x00345F20` |
| W16 | 001DCD9C | 8 | title | `0x004EE8DC` |
| W16 | 001DCDA4 | 160 | - | `0x001DCD9C` |
| W16 | 001E1ECC | 16 | title | `0x00341290` |
| W16 | 0028D7DC | 68 | - | `0x001DCDA4` |
| W16 | 002914B0 | 104 | title | `0x001DCD9C` |
| W16 | 002C11E8 | 132 | title | `0x004C1194` |
| W16 | 002D175C | 352 | title | `0x00341290` |
| W16 | 002D1C78 | 2512 | title | `0x002D175C` |
| W16 | 002D3040 | 208 | title | `0x00341290` |
| W16 | 002FF74C | 132 | title | `0x002D175C` |
| W16 | 002FF7D0 | 212 | - | `0x002D175C` |
| W16 | 00341290 | 152 | title | `0x001DCD9C` |
| W16 | 00584C14 | 148 | title | `0x0028C954` |
| W17 | 0014AFE8 | 36 | title | `0x004EF418` |
| W17 | 0014B00C | 128 | title | `0x004EF418` |
| W17 | 001E8C44 | 8 | - | `0x002FD784` |
| W17 | 001E8C4C | 16 | - | `0x001E8C44` |
| W17 | 002923B0 | 8 | - | `0x004EF2E4` |
| W17 | 002923B8 | 56 | - | `0x002923B0` |
| W17 | 00292528 | 8 | title | `0x004EF418` |
| W17 | 00292530 | 56 | - | `0x00292528` |
| W17 | 002FD784 | 900 | - | `0x002923B8` |
| W17 | 0049F7B8 | 28 | title | `0x00518B3C` |
| W17 | 0049F8F0 | 48 | title | `0x00518B3C` |
| W17 | 004AB708 | 232 | - | `0x004EFA7C` |
| W17 | 004EF2E4 | 292 | - | the delegate at `0x006947EC` |
| W17 | 004EF418 | 528 | title | `0x0029D164` |
| W17 | 004EFA7C | 52 | - | `0x00364888` |
| W17 | 004EFAB0 | 52 | - | `0x00502B40` |
| W17 | 004EFAE4 | 16 | - | `0x0038C150` |
| W17 | 00518B3C | 128 | title | `0x0014AFE8` |
| W17 | 00584A38 | 72 | title | `0x0053FD24` |
| W17 | 00588FD4 | 92 | - | `0x002FD784` |
| W18 | 0016E354 | 268 | walk | `0x0023387C` |
| W18 | 001E06AC | 36 | walk | `0x004EF06C` |
| W18 | 001E14F8 | 600 | - | `0x001E1A88` |
| W18 | 001E1A88 | 700 | walk | `0x004EF06C` |
| W18 | 001E1D44 | 320 | walk | `0x004EF06C` |
| W18 | 0023387C | 1744 | walk | `0x001E1D44` |
| W18 | 0048FAF8 | 80 | - | `0x001E14F8` |
| W18 | 00492D20 | 48 | - | `0x001E14F8` |
| W18 | 00492D50 | 36 | - | `0x001E14F8` |
| W18 | 00492D74 | 36 | - | `0x001E14F8` |
| W18 | 004D0804 | 180 | walk | `0x0016E354` |
| W18 | 00566C34 | 212 | walk | `0x0016E354` |
| W19 | 0016B6F4 | 396 | walk | `0x004EF7EC` |
| W19 | 001B7380 | 320 | walk | `0x0016B6F4` |
| W19 | 001DD34C | 8 | walk | `0x004EF7EC` |
| W19 | 001DD354 | 76 | - | `0x001DD34C` |
| W19 | 00296C48 | 184 | walk | `0x004EA1E4` |
| W19 | 00297534 | 8 | walk | `0x004EF004` |
| W19 | 002976F8 | 44 | walk | `0x004EF7EC` |
| W19 | 00297724 | 44 | - | `0x002976F8` |
| W19 | 002DEFD8 | 216 | walk | `0x002976F8` |
| W19 | 004C4FF8 | 56 | walk | `0x004EF004` |
| W19 | 004C5070 | 16 | walk | `0x004EF06C` |
| W19 | 004EA1E4 | 1668 | walk | `0x002976F8` |
| W19 | 004ED4B0 | 36 | walk | `0x004EF7EC` |
| W19 | 004EF004 | 104 | walk | `0x004EFB10` |
| W19 | 004EF06C | 492 | walk | `0x004EFB10` |
| W19 | 004EF7EC | 656 | walk | `0x004EFB10` |
| W19 | 00537F54 | 396 | - | `0x00538FEC` |
| W19 | 00538FEC | 20 | - | `0x004EA1E4` |
| W19 | 00540784 | 196 | - | `0x004EA1E4` |
| W19 | 00540AE8 | 16 | - | `0x004EA1E4` |
