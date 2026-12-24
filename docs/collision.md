# Collision: walls, floors, and who touches whom

Written 2026-12-23. The reading of the collision files, the shapes made of them, the way down to the faces near a point or a box, a line against those faces and against everything, a ball against plain shapes and its way through the world, plain shapes against each other, who is hit, the faces near a place, the walls round someone flat, the collision's start and its end, and what an actor's own file says of its shapes and reactions are ported ("What is ported"); the rest is a survey, cut into stories.

"**Compared**" means run on both sides, the original and ours, and compared by a test. "**Read**" means read in the code and never seen running. Unless it says "compared", what follows was **read**. Sizes are bytes of the original's code. The names are ours: the binary has none for
these, but for the names of the lists and of the hits.

## In short

- **Walls and floors come from files** (`.kcl`), the player's own: triangles, sorted into cubes so that few have to be looked at. The rooms' and those of doors, blocks and platforms are the same kind of file.
- **One object asks everything**, the one at `0x00709D28`. It answers three questions: where does this **line** meet something, how far must this **ball** be moved out of what it touches, and **who is hit** by this shape.
- **What asks**: 58 functions for a line, 18 and 21 for a ball, and 23, 4 and 1 for who is hit. Link, the enemies, the camera and what is thrown all go through these.
- **What is left is 2,636 bytes in 4 functions, 1 story**: C14 in the table below. A line finds walls in the world now, which is what Link's start at his door and the camera wait for; things walk and fall; and a hit is found and told, though most of those who are told are not ported yet.
- **Where Link can go into a wall, and how he looks flat on it, is one function of 80,724 bytes** (`0x001EA96C`) with 17 helpers of its own, 182,316 bytes in all. It isn't in these stories: docs/link.md, "Link's own frame", has it.
  It is asked at every step he stands or walks, not only when he is flat.

## The object at `0x00709D28`

0xBFA8 bytes (`src/game/collision/collision_mgr.h`). docs/stages.md, "Shapes, colliders and who touches whom", has how things get into its lists; that part is ported.

| at | what |
|---|---|
| +0x10 | what every room shares: six lists of colliders and fifteen of targets |
| | 26 by 26 squares of 2 by 2 about the room's middle, six lists of colliders each |
| +0xBF3C | whose lists are asked, in this order: what every room shares, then the room Link is in and those that are named with it (`0x004A872C` as a stage is made, `0x004A8610` as he goes on; a room leaves as its stage goes, what is shared never) |
| +0xBF48 | how far past a room's lists its place in that list is: 0x104 |
| +0xBF4C | set by who is asked: ask no more |
| +0xBF50 | the loader of `.kcl` files |

- **A room's node in the list at +0xBF3C** lies 0x104 past its lists, and so does the one of what every room shares: it is a room's set of lists like any other, with the number -1 (`CollisionMgr::node114`, `StageRoom::node504`).
- **A collider** can be bumped into: a wall, a door, a pot. It has a shape made from a file (+0x10), or a plain one (+0x18), or both, a number for its actor, and a switch (+0x44).
- **A target** can be hit: Link's body, an enemy, a switch. Its reaction says what kind of hit it takes.

**The six lists of colliders** ("layers") are bits in each question. By who puts things there: 1 the rooms' own walls and floors; 0 doors, blocks and what else moves of the map; 2 and 3 actors; 5 two callers only; none was seen for 4. By who asks: the camera 0 and 1; Link brought back to safe ground 1 only; Link's own steps every one; most actors 0 to 3.

## A collision file

As the code reads it. It begins with 0x3C bytes, then four parts, each at the place the head gives.

| at | what |
|---|---|
| +0x00 | where the corners are, 12 bytes each: x, y, z |
| +0x04 | where the directions are, 12 bytes each |
| +0x08 | where the faces are, 16 bytes each. **They count from 1**: the place is 16 bytes before the first |
| +0x0C | where the cubes are |
| +0x10 | how far behind a face something still counts as touching it |
| +0x14 | the corner the cubes start from |
| +0x20 | three masks, for x, y and z: a place with one of these bits set, counted from that corner in whole units, is outside |
| +0x2C | how many bits of a place lie inside one of the largest cubes; then the shifts for y and z that make its number |
| +0x38 | the radius of the largest ball that may be tried in one go |

**A face**: +0x00 its height, +0x04 its first corner, +0x06 its direction, +0x08, +0x0A and +0x0C the directions of its three sides, +0x0E its kind. The other two corners are in no file: they are worked out, along two of the sides as far as the height says (compared: the box around a file's faces is made of them).

**Its kind**: the low five bits say what may pass it: each question brings a mask of 32 bits, and a face whose bit is not in it isn't there for that question. Bits 5 to 10 are a number that is looked up in a table of what the ground is (`0x004B06FC`). The bits 0xB000 say **whether it is there at all**: 8 only when the byte at `0x00709C38` is set, 9 only when it is not.

**That byte is the fissures.** `0x004EE8DC` and `0x004EF7EC` set it for each place: in kinds 0, 2, 4, 8 and 0x26 it is the save's flag 0x1FE, in all others 1, and behind the file select 0. The same byte picks which parts of a room's model are drawn, those named `slit_on` or `slit_off` (`0x004D18B4`). So one file has the wall both with and without its fissures. (Of the eight stages whose files were looked at for this, one of Hyrule's fields has both kinds, one of Lorule's only 8, and the rest neither.)

**The cubes** are a tree. A word is where the next eight are, from the start of its own part; with its top bit set it is where a list is: 16-bit numbers of faces, ended by a 0, read from the second one on. `0x0042E990` goes down it for a point, `0x0042EFB0` for a box ("Down the tree").

### Down the tree

`src/game/collision/file_tree.h`. Four functions, compared:

| function | what it goes through | who calls it |
|---|---|---|
| `0x0042E990` | the one cube a place is in | the questions of a small ball or a short line: `0x0042E4CC`, `0x00431F44`, `0x00433D60`, `0x00434558`, and `0x004A9178`; each has `0x0042EFB0` for the others |
| `0x004317D4` | a cube and all it is made of | `0x0042EFB0`, `0x0043081C` and itself, eight times each: always for the eight cubes of one, by the offsets 0 to 0x1C |
| `0x0043081C` | the part of a cube a box covers | `0x0042EFB0` and itself, the same way |
| `0x0042EFB0` | all the cubes a box reaches | the five that call `0x0042E990`, for a ball larger than the file's own (+0x38) or a longer line |

- **What each is given**: the shape, where to begin, and whom to tell. `0x0042E990` takes the place and the question's mask too, and writes the mask to `0x007307DC` + 0x68. `0x0042EFB0` does too, with two corners for the place. The other two take the place of eight cubes, how far past it the one asked for is, and find the mask there; `0x0043081C`
  six more numbers on the stack: where in the cube the box begins and ends along x, y and z, as binary fractions.
- **What is asked now** is at `0x007307DC` (`FileQuestion`): the place (+0x08), the radius (+0x14), the mask (+0x68), whether faces are gathered (+0x6E, set by `0x0042E7F4` only) and whether there are enough (+0x6F, set by whoever is told of a face).
- **A place is outside** when a coordinate, counted from the corner the cubes start from and cut to a whole number toward 0, has a bit of its mask. So up to a whole unit before the first cube is still inside, and a number that does not compare counts as that corner. Outside, nothing at all is written but the mask.
- **A box** (`0x0042EFB0`) is cut to whole numbers the same way, each coordinate counted from the corner the cubes start from; its end counts for one unit more, before the cut. Then a start below 0 is 0, and an end past the cubes is their last unit. If on any side the end isn't after the start by now, nothing is
  written but the mask. So a box that ends before the first cube reaches nothing, and neither does one that starts in the last unit of the file. A start that does not compare is the file's own start, and an end that does not is an empty box.
- **The largest cubes a box reaches** are gone through with z innermost, then y, then x. The first on each side begins where the box does and the last ends where it does; those between are whole. One that is wholly in the box goes to `0x004317D4`'s steps, any other to `0x0043081C`'s, as if it were a cube further down.
- **The touched are let go of at the end of a box**, all that are in the shape's list, whoever put them there; when it reached no cube they stay. Nothing is let go of at its start: a face touched already is left out. The faces gathered it neither begins nor ends: that is `0x0042E7F4`.
- **A cube's half** is told by the next bit of each coordinate: x is worth 1, y 2, z 4. For a box, `0x0043081C` moves each bound on by a bit: a half that is wholly in the box has 0 and all ones, one that isn't in it gets all ones for its beginning or 0 for its end. With all six wide open, the rest is `0x004317D4`'s.
- **In a list** a face is passed over when its kind isn't in the mask, or by the fissures. Then there are three ways to go on, one loop for each:
  - *told*: the visitor's slot +0x00 gets the shape, whose +0x70 is the face. `0x0042E990` tells of all of the list. The others stop when there are enough, and look at that before each list.
  - *gathered for one ball*, and *for several*: put at the end of the shape's 512 faces when the ball reaches it. For several, one that is there already isn't put in twice.
- **When the ball reaches a face**: its place counted from the face's corner is no further than the radius past the first two sides, no further than height and radius past the third, and no further than the radius from the face's plane, before or behind. A number that does not compare passes every one of these.
- **Each face once**: `0x004317D4`, `0x0043081C` and `0x0042EFB0` put every face that is there for the question in the shape's list of touched ones, near or not, and leave out one that is in such a list. As the nodes are the file's, that is any list of a shape of the same file. `0x0042E990` does neither: a list has a face once.
- **More than 512**: the last place is given again to each that comes, and the rest of that cube's list is left out. So the 512th is the last one found of a later cube, not of the first (compared, made up).

**The original has these loops eighteen times**: three in `0x0042E990`, three in `0x004317D4`, and six each in `0x0043081C` and `0x0042EFB0`, as the compiler took the first cube of `0x004317D4` into both, and that of `0x0043081C` into the second. They do the same in the same order, but for the two things said of `0x0042E990`, so ours has one, `visitList`, and a table with the addresses of each, for the stops. What is done with a cube is written once too, `visitPart`.

**The player's files** (615 different ones in the archives): there are 1 to 16 of the largest cubes along each side, no cube is more than 7 steps down, and no list is longer than 453 faces.

### Who reads one, and where it lies

- **The thread of who asks, at once.** A collider is given its shape by `0x004EDB28` (one that can be moved and turned: 0x550 bytes, table `0x006F0F40`, 35 callers) or `0x004EDC5C` (one that stands still: 0x4A4 bytes, 7 callers, all of them rooms' and blocks' actors). Both call `0x004A8EB4`, then `0x004A8D80` (compared), which asks the resource root for the file by name.
- **Where it is looked for**: in the archives of the start, number 4 first, then down to 0. It is read with the loader the object made, not by its ending.
- **The lock**: none, when an archive has it. Only a file that no archive has goes through the device for any file, and that is done under the resource root's lock (docs/startup-world.md).
- **Where it lies**: it isn't copied. The bytes stay in the archive. The original writes addresses over the first four words there, and puts the words back when it lets go (`0x004331CC`). Ours keeps the four places beside the file and never writes to it; let go, it writes the same words, so the bytes are the same.
- **Its memory**: 0xEC bytes, and 8 for each face and one more, from the heap of the resource root's current slot. The 8 are a place in a list, for those faces that were touched. They go with the heap, one by one never.
- **Asked for twice**, the one that is there is given again (compared).

**The least of all files.** `0x00709CC8` keeps the smallest radius and the smallest depth of any file read since the program began (compared), and nothing sets them back. A ball's way is cut into steps no longer than the smallest depth less 0.1 ("A ball"), the smallest of any file read and not of those that are near. **In play it never changes anything**: all 921 collision files in the player's archives have one depth, 1.5, so a step is never longer than 1.4 (counted).

### A shape from a file

`src/game/collision/file_shape.h`. Two classes, each made with the collider it is for:

- **One that stands still** (`0x004EDC5C`, 0x4A4 bytes): only its place counts. Its box is the file's, moved there (`0x004302B8`).
- **One that can be moved, turned and stretched** (`0x004EDB28`, 0x550 bytes): the same, and a transform at its end (0xAC bytes), which the collider has at +0x14.

**A shape** (the offsets are the original's; what each is for is read off the questions of C3 to C7 and C12):

| at | what |
|---|---|
| +0x58, +0x5C | its file, and that file's bytes; both null when no archive has it |
| +0x64 | 0x1F, and who asks is told each face's own kind; with another number here, that one |
| +0x68, +0x6C | whose it is, and a number for which part of it: told with the answer |
| +0x70 | the face that is asked now |
| +0x74 | the list of the cube the last place was in. Nothing in the collision's code reads it |
| +0x78 | a list of the faces looked at, by the file's own nodes. Two shapes of one file have the same nodes, so only one of them can hold a face at a time |
| +0x88 | up to 512 faces gathered near a place, to be asked again without going down the tree (`0x0042E7F4`); +0x488 where they end, +0x48C where they are read from |
| +0x490 | the ball they were gathered for, and at +0x4A0 whether they were gathered for several. One who asks for them is given them only when what he asks lies in that ball, or when they were for several |

**The transform**: +0x04 the three stretches, +0x10 1 over the least of them, +0x14 the least, +0x18 the turn, +0x3C both together (stretched first, then turned), +0x60 its inverse, +0x84 the inverse's transpose, +0xA8 what it is: 2 stretched, 4 turned, 8 changed since the matrices were made.

- **What asks brings the question into the file's space**, with the inverse, and the answer's direction out of it with its transpose. A ball stays a ball there: its radius is multiplied by the 1 over the least stretch, so against a shape that is not stretched alike in all ways it counts as larger than it is.
- **The matrices are made when they are next needed**, by whoever needs them: the box (`0x00435C2C`), or a question. Each of those has the code inline; ours has it once, `ShapeTransform::refresh`.
- **A change of 2^-23 or less in every number is none** (`0x0043610C`, `0x00435ED0`): nothing is set. So a turn is always measured from the last one that counted, and slow ones add up. A number that does not compare is always a change.
- **No turn and no stretch are told apart**: within 2^-23 of 1, 1, 1 it is not stretched; it is not turned when the nine are exactly those of no turn. Then the inverse stays as it last was, and nothing reads it.
- **A flat one**, stretched by 0 in some way, has no inverse: the engine gives the one of no turn. What asks it then asks as if it were neither turned nor stretched.
- **The box** of a turned one is the box round its file's box turned, so it is larger than the triangles need.

**Who lets go of what.** The shape has no end of its own: its memory goes with the heap it is in. The file is not told: it stays with the resource manager until the slot it was read in is emptied, and is found there again by the next one who asks. (A collider's own end only takes it out of its list.)

**What the original leaves as the heap had it**, and who reads it:

| what | read by |
|---|---|
| +0x488, the end of the faces gathered | those that gather (C3, C4), after `0x0042E7F4` has set it |
| +0x490 to +0x4A0, the ball they were gathered for | `0x0042E50C`, `0x00431F9C`, `0x004346AC` and `0x00433EAC`: a question that asks for the faces gathered. **Asked before any were gathered**, the byte +0x4A0 decides: not 0, and nothing is there to touch; 0, and it is asked for in the tree unless the ball there was happens to hold it. Ours starts them at 0 (docs/fixes.md). Whether the game ever asks so is not checked |
| the transform's +0x14, the least stretch | nothing that was read; the first change sets it |
| two bytes at +0x56, +0x66, +0x6E, and what is past the last byte of each class | nothing: no field is there |

## A line

`0x004A8030` (object, question, layers) gives the first thing between two points. 58 functions call it, 69 times.

1. The layers are gone through from 0 to 5, those the question has a bit for.
2. In each, the colliders in the lists of every room and of the rooms asked, in the order of the list at +0xBF3C; then those in the squares about the line, which `0x004A97F8` gathers. Each is asked by its slot +0x0C, `0x00589A8C`, unless it is off or the asker's own. None that is met makes the line shorter for the next: each says how far back it takes the line's end, the box of all of these is kept, and its two corners are added to the end when all were asked (`0x004A82D0`).
3. A plain shape is tried by `0x0042AFC4`: a plane, a ball, a turned box or a capsule. **A cylinder that stands (7) and a point (1) are never met by a line.**
4. A shape from a file: `0x00434558` brings the line into the file's own space (moved, turned or stretched), or `0x00431F44` for one that stands still. The faces near it (`0x0042E990`, `0x0042EFB0`) are tried by `0x0043033C`.

### A line against a file

`src/game/collision/line.h`, compared but for what it says of others.

- **A long line isn't cut into pieces.** One no longer than the file's radius (+0x38) asks the one cube its start is in, by `0x0042E990`: a face that is only in the lists of the next cube isn't seen, though the line reaches it. A longer one asks all the cubes the box round it reaches, by `0x0042EFB0`.
- **The faces gathered before** are asked instead when the question wants it (+0x28) and both ends lie in the ball they were gathered for, or they were gathered for several. The mask and the fissures count there too; that there are enough doesn't.
- **A turned or stretched shape**: both ends are brought into the file's space, and what is told is brought out again. One that is neither goes on as one that stands still.
- **When a line meets a face** (`0x0043033C`): its ends aren't both on one side of the plane, and are more than 0.001 apart across it; and where it goes through the plane is no more than 0.001 past the first two sides, and no more than height and 0.001 past the third. An end on the plane counts. **It doesn't matter from which side it comes.** A line in the face, or of no length, meets nothing.
- **Which counts**: every face that is met is told, in the order they are looked at; none is the winner. The listener (+0x04) is given each one's direction, place, kind and whose it is, and says whether it counts. For one that does, the way from the line's end back to it goes into a box from 0, 0, 0. So of two the one nearer the start counts, whatever their order, and two equally near are as one.
- **Without a listener** each counts. The question remembers that one was met (+0x6C) even when the listener refused all; the answer is whether one counted (+0x6D).
- **Enough**: after each face the byte at +0xBF4C of the object at `0x00709D28` is looked at, and when it is set no more are wanted.
- **The kind told** is the shape's own (+0x64) unless its low five bits are all set; then it's the face's.
- **A number that does not compare**, or without end, in either end: nothing is met. The place on the face comes out as no number, and the first two sides are compared as whole numbers (`0x00430504`, `0x00430520`), where that is above all others. The other sort, below all, can't come up: the 3DS's own arithmetic makes only the first. For the third side, compared as a float, such a number passes, but only a file's own could be one.
- **A quirk**: the way back is brought out of the file's space with the matrix for directions (+0x84), not the one for places. For a turned shape they are the same. For one stretched by 2 it comes out a quarter as long as it should, so the line ends too far on. What the listener is told is right. Whether anything a line meets is stretched was not looked at.

`0x0049EE84` says whether a line goes through a box and from where to where along it, with `0x0049F090`: a line that runs along a side, within 2^-23, is in it when it starts between the two. `0x0068B2DC` makes the box between two corners. Both are asked of a plain shape's box before the shape itself.

### A line against everything

`CollisionMgr::line`, `Collider::line`, compared.

- **It ends early** when the byte at +0xBF4C is set, by whoever was told: then no other collider and no other layer is asked. What was gathered till then still moves the end.
- **Of two equally near neither is the nearest**: all are told, in the order above, and the end is moved by the box of all their pushes.
- **Which squares** (`0x004A97F8`): it takes the numbers of the squares of both ends, x + 26 z, and from the lower on goes row by row, one before and one past, as wide as what is left of their difference after whole rows. That is right when both x and z grow, or both shrink, and only a long line is cut by the 99 then: from 8 squares across and 8 along, or 3 and 15. **When one grows and the other shrinks** what is left is
  nearly a whole row: 27 squares in each, going on in the next. As it ends at 99, the squares about the end with the higher z are left out once the ends are three rows or more apart: for a line one or two squares across and four along z none of the nine about that end is asked. What is wide or deep by more than 2, and all that was put in a room's list, is asked all the same.
- **The list of squares is one for all lines** (`0x007342FC`). A line asked by who is told of another leaves its own in it. Whether anyone does that was not looked at.
- **The collider that is asked now** is at `0x00709D30`; who reads it was not looked for.

**A collider** (`0x00589A8C`): its shape from a file first, when its box meets the line's, then the plain one, when the mask has the bit of its flags' low five (+0x28). So the plain one's box must have been made; one that has none yet (its least above its largest) is asked anyway.
- What is told of a plain shape: its flags as the kind, its own number at +0x2C, its actor, and the collider's +0x24.
- **One that is refused takes back the file's too**: when the listener doesn't want the plain shape, the answer is that nothing was met, though a face counted. The push that face gave stays.
- Whoever is at the collider's +0x28 is told of a line that was met, with whose it was and 0 (a ball gives 1, `0x00589A28`, read).

### A line against a plain shape

`src/game/collision/shape_line.h`, compared: each function by itself and through the collider.

| shape | met when | what is told | the end is moved |
|---|---|---|---|
| plane | the line goes through it, or runs along it (`0x0042CF00`) | where, and its direction | not |
| ball | the nearest place on the line is no further than its radius | that place, brought out to the ball's edge, and the way out | aside, out of the ball |
| turned box | it goes in by a side that faces it | where, and that side's direction | not |
| capsule | it is nearer to the middle line than the radius | see below | see below |

- **The end isn't brought back to a box or a plane**: they give a push of 0. Only who listens knows where they were met.
- **A line that starts inside** a box doesn't meet it, wherever it ends. In a ball or a capsule it does.
- **Of no length**: it meets no box; a ball or a capsule when it is in it; a plane as one that runs along it. The original doesn't write the direction then and reads what lies there, which is the difference of the two ends that `0x0049EE84` left a moment before. Ours takes that (docs/fixes.md).
- **A line along a side of a box** is in it, the side counts. A box that is flat (0 in some way) is met; one with a size below 0 as its numbers say.
- **The ball's depth is the whole line's**: when the nearest place is one of the ends, how deep it is still comes from the line as if it went on (`0x0042D3EC`), so it is told as deeper than it is.
- **A slip with capsules** (`0x0042D464`): the two nearest places are taken each from the start of its own line and not from 0, 0, 0. So the place that is told is near the middle of the world, and direction and push are wrong unless both start in one place. That it is met is right. Whether the game has a capsule that a line meets is not checked.
- **A number that does not compare**: a ball and a capsule count as met, as a rule; a box mostly not.

**For the next stories**, all in `shape_line.h`: C8 takes `lineMeetsTurnedBox` (`0x0042BD5C`), whose last number is how thick the line is: a ball's radius, moved along its way; `distanceToLine` (`0x0042D8F4`), a place and a line; and `turnAnswer` (`0x004363B4`), which turns an answer round for the other of a pair. Its answers are `LineAnswer`s. C9's `0x004A8930` gathers squares about a ball
by itself, but has the rooms' lists, `stop` and `sAsked` in common with `CollisionMgr::line`, and its two corners are added the same way; `0x005896AC` tells a `ColliderWatcher` with true. `CollisionMgr::gatherCells` is C12's and C13's too (`0x004AAD4C`, `0x004AAF44`). `distanceOfLines` (`0x0042DA98`) is for C10's capsules.

## A ball

`0x004A7620` moves a ball by a way, against the colliders of all the rooms asked. `0x004A9F98` does it for one room. Both are ported and compared (`moved_ball.cpp`, `CollisionMgr::ball` and `ballInRoom`):

1. **How long is the way?** The caller says from how many of the ball's radii to how many it is cut into steps, 2 and 4 nearly everywhere (read off the calls). A way no longer than the first is asked in one go, where it ends. **So is one that is longer than the second**: only what lies between is cut.
2. **A step** is one radius long, in a room of its own two, but never longer than the smallest depth of any file less 0.1. The last one ends just where the way does.
3. For each step **the layers from 5 down to 0**. In each: the lists of every room that is asked, in their order, then those of the squares about the ball (`0x004A8930`). With a room of its own: that room's list, the squares, then the list of what every room shares. A collider of the asker's own actor is passed over, and one that is off.
4. Each collider answers for itself (`0x005896AC`, below). What it pushes goes into one box: the least and the largest of each of x, y and z. So two walls in a corner push once each, not twice the same way.
5. **After the layers 2 and 1** the ball is moved by what has pushed it so far, for the layers after. With that it also forgets where it came from, for plain shapes: that is then where it is.
6. **The steps end at the first that meets something.** The caller's place is moved by both corners of the box, and back from the end of the way to where that step stood. What was left of the way isn't gone. When nothing is met the place stays.

- **Nobody can end it early.** `stop`, which a line's listener sets to be asked no more, isn't looked at here (compared).
- **From where**: each step gives the start of the whole way as where the ball came from, not the end of the step before.
- **A push without a touch** (a plain shape whose collider has a file's shape near too, below) stays in the box for the steps after, and moves nothing by itself.
- **The room** (`0x004A9F98`): the question's +0x10. 0xFF is its actor's room, or the one Link is in when it has no such actor or that has none. Below 0 it is `0x004A7620`, always with 2 and 4 radii, whatever it was called with.
- **A way that does not compare** is asked in one go. A step that comes out as 0 or less would never end; no file's depth is that small.

**What it takes and gives back**, for Link's balls (`0x00341D28`) and all others: a `LineQuery`. `to` and `from` are where his place is to be and where it was, `m30` the ball's middle from there, `m2C` its radius, `m29` whether only steep pushes of a file's faces count, `gathered` whether only the faces gathered before are asked, `mask` a bit for each kind of ground that is there,
`number` whose it is. `place`, when it isn't null, is **added to**: given a 0, 0, 0 it comes back as the push alone, and a way that was stopped short counts as push too. It isn't put to where the ball ends, so the caller moves by it himself. With `place` null no push is reckoned, but each is told all the same. `m24` comes back as the length of the way.
The listener is told of each thing that is met, a push along `normal` by `m1C`; what it refuses isn't met and doesn't push. The answer is whether anything was. The lists are bits, 0xFF for all. `to` may be the place itself.

### A collider and the ball

`0x005896AC` (`Collider::ball`), compared. A collider may have a plain shape and one from a file.

- **Near enough**: the shape's box meets the ball's, made larger on each side by the length of the whole way, in each step. A number that does not compare is never near; so a plane, whose own box is the empty one, is never asked.
- **The plain one first**, through `0x0042DD38`, when the mask has a bit for its kind. The listener may refuse it.
- **Then the one from a file**, through its slot +0x14 (`0x0042E4CC`, or `0x00433D60` when it can be turned), with the ball's place as the layers before left it. **When it is near it has the last word**: a plain shape that was touched and taken counts as not met when no face is. Its push stays in the box.
- **Who watches the collider is told** (its +0x28, with true) when either is touched, and of a plain shape that the listener refused as well.

**Order matters**: the pushes are taken in the order of the lists, so in the order things came into the world. docs/glitches.md has the clips that hang on it.

`0x0042DD38` knows six kinds of shape (docs/stages.md): point 1, plane 5, ball 6, cylinder 7 (which always stands upright), box 8, capsule 9. Two of a pair have one function, and `0x004363B4` turns the answer round for the other order.

### A ball against a plain shape

`shapesTouch` and `ballTouches...` in `src/game/collision/shape_pair.h`, compared. What is told: the way out for the first of the two, how far it is to go that way, and the place on it that is deepest in the other. Just touching doesn't count.

| the ball against | touches when | the way out |
|---|---|---|
| a point | it is nearer than the radius | away from it; up when the ball's middle is on it |
| a ball | the middles are nearer than both radii | away from the other's middle |
| a box | the nearest place on it is nearer than the radius | away from that place; from inside, by the side it came in by |
| a cylinder | as for a box, but past the rim by a rule of its own | up off the top, else aside |
| a capsule | its line is nearer than both radii | nearly right, see below |
| a plane | it is in front of it, however far | see below |

- **Where the ball was a step before counts** (+0x10 of a shape), and how far the other moved since. A ball that went past the middle of a ball or a cylinder in one step is put back on the side it came from. One whose middle is inside a box is followed back to the side it came in by (`lineMeetsTurnedBox`, from a radius further back); when that finds none, or it didn't move, it goes out by the nearest side, measured as a part of the box's half size and not as a length.
- **Two balls with their middles in one place don't touch**: closer than about 0.0003, neither pushes the other (`0x0042B640`).
- **The top and the bottom of a cylinder are not alike.** Within its width a ball above goes up. One below goes down only while it is on its way down; one that comes up from below is taken as inside and goes out aside. Past the rim it is always pushed from the upper rim, one at the lower rim too, so there what it is to move can be below 0: toward the cylinder.
- **Past the rim** it touches when distance squared less radius squared, plus height past the top squared, is less than the ball's radius squared. That isn't how far the rim is; it is less generous the wider the cylinder.
- **A slip with capsules** (`0x0042BA40`): the nearest place's part of the line, 0 to 1, is taken of a way of length 1 and not of the line. Whether it touches and how far it moves is right; the direction is so only for a line of length 1 or at its first end. For a longer one it leans toward the far end.
- **Two slips with planes** (`0x0042AD54`, `0x0042ADA0`): the radius is compared with the radius less the distance, so every ball in front touches, and one that is far is to be moved toward the plane; and the place comes out as far off again as the middle is. **It never shows with a moved ball**: a plane's own box is always the empty one (`0x00432374`, read), and `0x005896AC` leaves out a shape whose box doesn't meet the ball's (compared). Who else asks was not looked at.
- **A number that does not compare** counts as touching, as a rule.

### Two plain shapes, neither a ball

In the same files, compared. `0x0042DD38` gives each function its two in one order, and turns the answer round (`0x004363B4`) when they came the other way about. A point and a plane, two points, two planes, and a point and a capsule have no function: they never touch. Just touching doesn't count, but for a point on the edge of a box or a cylinder.

| the first | against | touches when | the way out for the first |
|---|---|---|---|
| cylinder | a point `0x0042D784` | it is inside | the nearer of its side and its end, away from the point |
| cylinder | a plane `0x0042B834` | its edge is behind it, see below | the plane's direction |
| cylinder | a cylinder `0x0042D064` | the middles are nearer than both radii, and the heights than both halves | always aside; along z when one stands in the other's middle |
| cylinder | a box `0x0042B128` | see below | aside, as the box is turned or not, see below |
| box | a point `0x0042CBE4` | it is inside | the nearest side; between two or three that are just as near, slantwise |
| box | a plane `0x0042E2E8` | the corner furthest behind it is behind it | the plane's direction |
| box | a box `0x0042E170` | see below | away from the other |
| capsule | a plane `0x0042ADDC` | the end furthest behind it is, see below | the plane's direction |
| capsule | a cylinder `0x0042C7B8` | the lines are nearer than both radii, by a rule of its own at the ends, see below | along the shortest way between the two lines |
| capsule | a box `0x0042A9F0` | its line meets the box made larger by its radius, from either end, or both ends are in that | by the side its line comes in by; with both ends inside by the way it came |
| capsule | a capsule `0x0042BB2C` | the lines are nearer than both radii | nearly right, see below |

- **A cylinder against a box** is judged in the box's own frame, and stands upright there however the box is turned: as deep as `size[0]` along the box's x and z, as high as `size[1]` along its y. Then its round side counts against the box's edge. With its middle beside the box the way out is aside, and **a slip** leaves it in the box's frame (`0x0042B2F0`):
  with a turned box it points elsewhere. The place is in the middle of the heights they share. With its middle inside it goes out by the way it came or by the nearest of the four sides, never by the top or the bottom. **A second slip** there (`0x0042B3A8`): where it was is compared with that same place at the height it has now, so only a rise or a fall counts as a way.
- **A cylinder against a plane**: **a slip** (`0x0042B8CC` to `0x0042B904`) compares each number of the plane's direction with 2^-23 and not its size, so on a way on which the plane leans to the minus side the middle counts and not the edge. A ceiling meets a cylinder at half its height.
- **Two boxes**: the first is taken as the ball round its corners, and that against the other box (`0x0042A260`). The place on the ball deepest in the other must then lie in the first box itself (`0x0042CBE4`). So a corner of one that sticks into the other's side is found or not by how the first lies to that way, and **which of the two is asked first counts**.
  How far is the first box's own depth at that place, the way is the ball's. **A slip**: the ball isn't told where the box was, so when its middle is in the other box it is taken to have come from the world's 0, 0, 0.
- **A place in a box**, just as near two sides, goes out over the edge between them, as far as both together; three, over the corner. **A slip** (`0x0042CDF8`): for the edges that lie along x how far is 0. The radius given (by a capsule; 0 for others) makes the box larger on every side, the corners square.
- **A capsule against a plane**: **a slip** (`0x0042AE94`). When its first end is the one further behind, the place taken is not that end but one as far past it as the capsule is long.
- **A capsule against a cylinder**: its line must be nearer than both radii to the cylinder's whole middle line, and also to that line cut short by the radius at each end (`0x0042C8B8`). So to a capsule **a cylinder has round ends**, and one that is lower than it is wide reaches up to its radius above its flat end, since there the second line is the longer one.
  When only the second is missed, the edge of the flat end is asked, and must be reached **on both sides** (`0x0042C97C` and `0x0042C9EC`). A capsule that does that is near enough to the second line too, so the question is never answered yes but for rounding and for sizes below 0 (worked out, and compared for those). An upright one is met there when either end is higher than the cylinder's end, for the lower end too.
- **A capsule with both ends in a box**: by the way it came since the step before, the box's own way counted, and as far as its place is to go. When it hasn't moved, its place in the box gives a plane, and the capsule against that plane the answer; with its place outside the box what the ends gave stays. It touches in every case.
- **Two capsules**: how far is right. For the direction the part of each line is taken of a way of length 1 (as with a ball), and for the other one it is counted on from its second end (`0x0042BC70`), so it is right by luck only. And the place is on the first one's far side (`0x0042BD1C` adds where the others take away).
- **On a miss** something may be written: by a capsule with one end in a box whose line then meets nothing, and by the line itself (`lineMeetsTurnedBox`). Nobody sees it: of the seven that call `0x0042DD38`, five want no answer (`0x001AB970`, `0x001D6660`, `0x004AB160`, `0x004AB2C0`, `0x00506898`) and two leave theirs unread after a miss (`0x005897E4`, and `0x004EDEDC` for `0x004EDD4C`). (Read.)
- **A number that does not compare** counts as touching, as a rule, as with a ball.

**Their own boxes**: a point's is 0.01 to each side and from -1000 to 1000 in height, wherever it is (`0x0043244C`); a capsule's goes round both ends (`0x00433020`); a plane's is the empty one (`0x00432374`), so whoever asks the boxes first never gets to a plane.

**The seven who ask**, by their calls: `0x001AB970`, `0x001D6660`, `0x004AB160`, `0x004AB2C0`, `0x004EDEF4` (C11, who is hit), `0x00506898` and `0x005897E4` (`Collider::ball`).

### A ball against a file

`src/game/collision/ball.h`, compared but for what it says of others. `0x0042E4CC` asks a shape that stands still, `0x00433D60` one that can be turned and stretched; `0x0068156C` and `0x00681D10` try one face.

- **Which faces**: a ball no larger than the file's radius (+0x38) asks the one cube its center is in at the end of its way, by `0x0042E990`. A larger one asks all the cubes the box round it reaches, by `0x0042EFB0`. The way isn't looked at: a face that is only in the lists of a cube it passed through isn't seen. So the mover cuts it into short steps.
- **The faces gathered before** are asked instead when the question wants it (+0x28) and the ball lies in the ball they were gathered for, or they were gathered for several. The difference of the two radii is squared, so one larger than theirs can pass too.
- **The shape's own way counts.** Where it has gone since its last step (+0x10 to +0x04) is put on the ball's start. So a platform that rises into someone who stands still pushes them as if they had fallen on it.
- **Only from the front.** A ball whose way starts behind the face goes through it. (A line does not care: "A line against a file".)
- **How deep**: its radius less its height over the plane. Touching exactly is not a touch. As deep as twice the radius and the length it is said to go (+0x24) together, or deeper, it is through and not pushed; or as deep as the smallest depth of any file, when that is more.
- **Beside the face** it is pushed only as far as an edge or a corner reaches it, still along the face's normal. Of the three sides the two it is furthest past count. Which of an edge and a corner it is depends on the angle between those two. When the two lie along each other, to 2^-23, there is no push.
- **Two ways to ask** (+0x29). With 1, `0x00681D10`: beside an edge or a corner it is pushed only if it is at least as high over the plane as it is out to the side, so at more than about 45 degrees the edge doesn't count. With 0, `0x0068156C`: always.
- **Past a side by more than its radius** it may still have come through the face. Then the place where its way went through the plane is looked at instead.
- **A quirk**: that place is worked out wrong. The face's corner is taken off the ball's start twice (`0x00681658` and `0x00681768`; `0x00681DFC` and `0x00681F04`), so it is right only when the face's plane goes through the file's own 0. Elsewhere the place comes out nearer the end of the way than it was, or further. The same ball at the same face, 0, 1, 2 and 8 from the file's 0, is pushed at 0 and not at the others (compared, made up). How often it shows in play is not checked: the steps are short.
- **What isn't there is read**: when that place can't be worked out, as both heights it comes from are 0 or one of them does not compare, the sides after the first it is out of were never measured, and the original compares what the registers held. It is past one side by more than its radius then, so there is no push whatever they held, unless a number does not compare. Ours has 0 there.
- **Which push counts**: every face that is met is told, in the order they are looked at, and each is tried against the ball as it was asked. The listener (+0x04) is given the direction, the place, how deep (+0x1C), the kind, whose it is and which part, and says whether it counts. The pushes of those that do go into a box from 0, 0, 0, so two in the same direction push once, the larger. Without a listener each counts.
- **The answer** is whether one counted (+0x6D). That one was met (+0x6C) is remembered even when the listener refused all. That there are enough (+0x6F) is never set by a ball.
- **A turned or stretched shape**: the ball stays a ball, its radius times 1 over the least stretch ("A shape from a file"). With a listener the push is the told direction times the told depth, both brought out of the file's space. Without one it is brought out with the matrix for directions (+0x84), as a line's is, and has the same fault: of a shape stretched by 2, a quarter as long as it should be.

**What C9 takes from it**: `FileShape::ball`, slot +0x14, with a `BallQuery` and a box for the pushes, null when nobody wants them. The box isn't begun here: who asks sets it to 0. `0x005896AC` gives it a copy of its own question whose +0x1C is the ball's place less the question's own +0x30, as that is added here again. The movers write the length of the whole way to +0x24. After the listener the original reads the answer's direction and depth again, so one that changes them would change the push; `LineListener` can't. Whether any does was not looked at.

## The faces gathered

`src/game/collision/gathered.h`, compared. Once a step Link has the faces about him put into each shape's list, and the balls and lines that follow are given those without going down the trees.

`0x004A8564` (a ball, the actor whose own are passed over, the lists) has one caller, Link's step `0x00342C24` at `0x003431B0`. It makes a ball of the engine (`0x00432F74`) where the move ends, of the question's radius, and goes through `0x004A8334`:

1. the lists from 5 down to 0, those it has a bit for;
2. in each, the colliders of every room asked, in the order of the list at +0xBF3C, then those of nine squares about the ball (`0x004A8930`: its own, the three before, the one to each side, the three after, in that order). It stops at the grid's two ends but not at the ends of a row, so beside one of those it takes a square at the other side of the room;
3. each that is on, is not the asker's own and has a shape from a file is asked by `0x004ED9F4`. A plain shape has no part in this, and nothing ends it early.

- **Which shapes** (`0x004ED9F4`): those whose box meets the box of the ball where the move ends, made larger by the length of the way. The start of the way isn't looked at. A number that does not compare leaves the shape out.
- **One shape** (`0x0042E7F4`): its list is begun anew, and the ball is asked of it (slot +0x14) with the byte at `0x007307DC` + 0x6E set, so nobody is told and nothing is pushed: the faces the ball reaches are put in the list, ended by a 0. For one ball the shape keeps where it goes and its radius, and a later question has the list only when it lies within that ball. For any other number of balls the list is for whoever asks; `0x004AA9FC` can be given several, but its one caller gives it one.
- **In one room** (`0x004AACA0`, which makes the ball as `0x004A8564` does, and `0x004AA9FC`): the lists of the room the question names (its +0x10) in place of those of every room asked, then the same nine squares. 0xFF names the asker's own room, or the one Link is in when it has none; with no room at all it is `0x004A8334`. Its two callers are the camera's when he is flat
  (`0x00670490` in `0x0066FA50`, `0x0067168C` in `0x00670D14`).
- **How long the list lasts**: until the shape is gathered for again. Nothing empties it at the end of a step. A shape whose box the ball no longer meets keeps the list of an earlier step; a question is given it only by the rule above.

## Who is hit

`src/game/collision/target.cpp` and `collision_mgr.cpp`, compared.

**A target is what hits**, and who asks is what may be hit: "which of these is touching me". A sword is a target, and the enemy asks. Link's body is one too, for what looks for him.

**A target** (`CollisionTarget`, 0x64 bytes) has a shape, whose it is, one who is told when it is touched (+0x1C), and at +0x20 **how it hits** (`HitInfo`):

| at | what |
|---|---|
| +0x01 | what it hits as, one of the eighteen kinds of hit; 0x1F as it is made: none, which every reaction lets touch |
| +0x02 | how hard: -1 a push, 0 to 2 the three sizes of damage, 3 to 9 the special ones |
| +0x04 | which way it hits, 0, 0, 0 for none |
| +0x10 | the damage |
| +0x12 | whom it may touch, a bit for each group; every bit as it is made |
| +0x14 | the push when a shield took the hit |

Beside it, +0x38 is a number told to all (`LineAnswer::part`), and +0x3C how much of a push is taken by one that asks with +0x20 set.

**The question** (`CollisionQuery`, 0x24 bytes): a place to be pushed or none, two listeners, whose it is, its reaction, its shape. Whoever makes one fills these in; all else stays as the struct has it.

**Three ways to ask**, each through the lists its mask has bits for, from 0 to 14:

- `0x004A8F40`, `CollisionMgr::query`: the lists of its actor's room, or of Link's when it has none, and those of every room after each.
- `0x004A9640`, `queryRooms`: the same for every room that is asked (+0xBF3C). **A quirk**: every room's own lists are in that list too, and are asked again after each. So with n rooms, **a target of every room is asked n + 2 times, and all are told as often**.
- `0x004A9BDC`, `queryAlong` (one caller, `0x00386EC4`, with a cylinder and list 9, the sword's): a ball as wide as the shape goes the way the shape has come, a radius at a time, and asks at each step until something is touched. A way longer than 3 isn't gone; the shape asks where it is.
  A shape that is no ball and no cylinder is a point: it never gets on and the original never ends (docs/fixes.md). One who ends the asking ends only that list here. The reaction found for the asker isn't given back.

**One target asked** (`0x004EDD4C`, `CollisionTarget::touchedBy`), in this order:

1. The two boxes must meet; just touching does. Numbers that do not compare don't.
2. The hit must be one the asker takes (`0x00589DFC`): the low byte of its reaction's number for this kind of hit isn't 0, and the target's groups have the bit of the asker's own (`ActorReaction::targetList`; past 31 there is no such bit). An asker without a reaction gets its actor's (+0x3A0), and **keeps it for the targets that follow**; with none there either, everything may touch it.
   **A quirk**: number 0x12, one past the kinds, is taken as kind 0; from 0x13 on nothing is looked up.
3. The two shapes must touch (`0x0042DD38`, the target's first).
4. Those who listen are told (`0x004EDEFC`), and a "no" from the first two means it was not touched:

| who | told of | the way in it | "no" |
|---|---|---|---|
| the asker's first (+0x08; Link's shield has one, others were not looked for) | the target, with how it hits | out, for the asker | not touched. **A quirk**: the place is pushed all the same, and **into** the target |
| the target's own (+0x1C) | the asker, with its reaction | out, for the target | not touched |
| the asker's last (+0x04) | the target, with how it hits | out, for the asker | **touched**, but no push |

- **A quirk**: when only the asker's first would listen, with no place to push, it isn't told.
- The pushes of all targets make one box, whose two corners are both added at the end, as with a ball.
- One who is told may end the asking (+0xBF4C).

**What a hit needs from others** (docs/enemies.md, B5 and B7; Link's own hits, docs/link.md, "What can hit Link"):

- **To hit**: a target with its shape, `number`, `hit` filled in and, to know that it hit, a `listener`; put in a list by `CollisionMgr::addTargetToRoom` (`0x004A8BFC`: its room's, its actor's room's with 0xFF, or every room's while Link is in none; it is taken as standing still) or `addTarget` (every room's), and out by `removeTarget`. The shape's `updateBox` is the owner's to call when it moves.
- **To be hit**: a question each frame, with its shape, `number`, its reaction or none for the one at +0x3A0, and a `LineListener`. `Actor006F64F4::touches` makes one for an actor.
- **What comes back** is `LineListener::met`, once for each target and more often by the quirk above, with a `LineAnswer`: `hit` (what, how hard, how much, which way), `number` (whose), `normal` and `m1C` (the way out and how far), `place`, `at` (where the target's shape stands), `kind` and `m24` (the shape's flags and mark). `hit` is the target's own and lasts as long as the target, not longer. The return says whether it counts.
- What is made of it, hearts, stun, being thrown back, is the listener's. Of Link's five one is ported; the others stop where they begin.

**The fifteen lists have names in the binary** (`0x00434C3C`, from the player's profile file): Unknown, MapObj, Enemy, EnemyItem, Npc, Object, Tag, Area, PlayerBody, PlayerSword, PlayerHammer, PlayerShield, PlayerItem, DoAction, PlayerFlatBody. That bears out docs/link.md: list 8 is Link's body, 14 is him flat on a wall.
**So have the kinds of hit** (`0x00433B08`): among them Sword, SwordBeam, Shield, Arrow, Hammer, Hookshot, Boomerang, Tornade, FirePillar, IcePillar, ShockWave, Kandelaar (the lamp), Insectnet, Bomber. An actor's reaction has a number for each of the eighteen; when its low byte is 0, that kind of hit doesn't touch it (`0x00589E40`, read). And the ways to be hit (`0x0043377C`): Normal, Middle, Big, Boyoyon, Boyoyon2, Piyori, BiriBiri, FireDamage, FireDamageBig, IceDamage.

## Faces near a place

`src/game/collision/near_faces.h`, compared. `0x004AAD4C` (`facesNear`) tells a visitor of every face near a place, one after the other. It is what someone asks who has to look at the faces himself: someone flat on a wall (`0x001E9098`), the search for a wall to go into (`0x001EA96C`), and fire that spreads (`0x00327C50`). Fire asks only for faces whose kind is 3 (its mask is 8).

It is given two distances: **the radius** picks the colliders, **the reach** picks the cubes. Fire and someone flat make them the same; the search for a wall doesn't (`0x001EB3CC`).

1. **The lists** from 0 up to 5, those it has a bit for: the other way round than the balls go. In each, first the squares about a box that goes the radius to each side (`gatherCells`, as for a line), then the rooms asked. A line and a ball do the rooms first.
2. **Each collider** (`0x004A9178`, `facesOfCollider`) that is on and has a shape from a file whose box meets that one. The place's owner isn't left out, for nobody says who asks, and a plain shape has no part in this.
3. **Its faces**: when the file's cubes are made for more than the reach (its +0x38), those of the one cube the place is in; else those of every cube reached by a box that goes the reach to each side. With the last argument not 0, only those the shape has gathered (`0x0042E8C8`), and none when it has none.
4. **The visitor** is told of each with the shape, whose `face` is the one. They are all the faces of the cubes: how near a face really is, the visitor finds out.

- **A face as it lies in the world** (`0x00434F68`, `WallTriangle::take`): corner, direction, the three sides' directions, how high and how deep it is, its kind. `0x004A9B88` (`askedFace`) gives it for the shape that is asked now; its one caller is `0x001DA438` (at `0x001DA530`; not read whole).
- **Nothing ends the asking.** The byte that ends a line's isn't looked at. A visitor that says it has enough (`FileQuestion::enough`) ends the box's way through one shape, and since the byte is cleared only by a line, a ball or a question for faces gathered, the box's way through every shape after it too; the way through one cube, and the faces gathered, don't look at it.

**Quirks, kept:**

- **The box has no height.** It reaches to both sides but is as flat as the place, so a face above or below is told only when it is in a cube at the place's height.
- **On a stretched shape the box is of the wrong size.** The reach is brought into the file's space to choose between one cube and the box, but the box is made with the reach of the world.
- **The depth isn't stretched**: a face of a stretched shape is as deep as in its file.
- **The matrices may be old.** `0x004342CC` and `0x00434418` make them anew when the shape changed; `0x00434F68` takes them as they are. For the faces gathered nobody makes them anew, so a shape turned since then is told as it lay before.

**A visitor that asks for faces itself** while it is told of some writes over the squares that are still to be asked (`gPlaceCells`, 0x00734498). When it leaves fewer, the original reads through null, and ours stops at the same place.

**The plain shapes near a place** (`0x004AAF44`, `shapesNear`) are asked for in the same way, in the same lists and order, with a list of squares of its own (0x00734634). A collider counts when it is on, has a plain shape of a kind the mask has, the shape's box meets the box the radius to each side, height too, and a ball of that radius touches the shape itself. The visitor gets the shape and the number of the collider's actor.

## Flat on a wall

What the start makes ready: the 256 numbers at `0x00733E3C`, each its own; the memory at `0x00709C78`, 0x14858 bytes; and the triangles that stand for plain shapes (`0x00734884`): two for a plane, 1000 each way, and twelve for a box, which also stand for a cylinder and a capsule. A ball, a point and the others have none, so there is no wall on a ball.

### The walls round him

`src/game/player/flat_walls.h`, compared. **`0x001E9098`** (`flatAhead`, from `0x00342C24`, Link's step) answers which way is out of the wall a little ahead of him, 3 units along it, corners and all:

1. **Past a corner** (its third argument not 0) the answer is already there: one of two directions kept in the contacts, +0x3B88 or +0x3B94.
2. **The memory is emptied**, and his two lists. What he was on is kept as two numbers: whose it was and which face.
3. **A box** about his place: `far` along the wall ahead of him and as far to both sides of the wall. Half its longer side is how far he looks from its middle (+0x94, +0xA0).
4. **The faces, then the plain shapes** near that middle go to `0x001E98DC` (`addFace`) and `0x001E9E40` (`addShape`), for the lists 0 to 3 and every kind.
5. **The wall he was on is looked for again** among those he can go along. When it isn't there, there is no answer.
6. **The way is followed** by `0x00649E18`, or by its mirror image `0x0064B4A0` for the other direction. They aren't ported (`gFlatWallParts`; L11 in docs/link.md). They say how long the way is on each wall they pass.
7. **The answer** is the walls' directions, each counted for as long as the way on it is. Shorter than 0.001 before it is made long 1, it is no answer.

**One wall** (`add`): it must reach to within the distance of the middle: across each of its three sides, in front and behind. Then:

- **He can go along it** when its kind is 0 or 3 and it leans no further than 45 degrees back (0.707) and 17 over (-0.3). It goes into the first set. All else goes into the second, what is in the way.
- **Left out**: kind 4 with 0x260 in its next bits, kind 4 at all while the contacts' +0x3DC3 is set, and what is level (over 0.999999), unless its collider is in list 0 or 2.
- **Whose kind**: the shape's own (+0x64), unless that is 0x1F; then the face's.
- **A set holds 256.** The second takes no more when it is full; the first is written through null, where ours stops.
- **A plain shape** counts by the triangles that stand for it, stretched, turned and put in place (`0x004352FC`, `WallTriangle::put`): planes and boxes always, cylinders and capsules only when their kind is 4, so nobody goes along those.

**Quirks, kept:**

- The triangles that stand for shapes are made once, with the smallest depth known at that moment. The start comes before any file is read, so theirs is the largest number there is.
- A capsule's box is as high as its length and one radius. Both round ends would make it two.
- Whether a wall leans too far is asked of the number's bits, so one that is no number leans too far whatever its sign.

### The memory at `0x00709C78`

| at | what |
|---|---|
| +0x00, +0x14 | two sets of 256 walls (`NearWall`, 0x80 bytes): those he can go along, and what is in the way |
| +0x28 | how many faces there are, of 256 |
| +0x30, +0x34 | where they are, and the faces (0x148 bytes each) |

A search of the whole program for that address finds nine functions: the start's two, `0x001E9098`, `0x001EA96C`, and five that only empty it (`0x0015D6F4`, `0x001FF628`, `0x002F08B0`, `0x0033C524` and `0x00342C24`). A wall lies in up to two lists of the contacts too (+0x08 and +0x18, by its nodes at +0x70 and +0x78), so those are emptied with it.

**For `0x001EA96C`** (read):

- **It writes the contacts these read**: the axes +0x48 (along), +0x54 (up) and +0x60 (out of the wall), whose and which face he is on at +0x3BA4 and +0x3BA8, +0x3DC3, and +0x3BB0, whose walls don't count: a pointer into its own question, at +0x74, or null when that list is empty. Ours is `ActorNumbers`; `WallSearch` has the same three numbers but not as one.
- **It gives `facesNear` two different distances**, and has the faces gathered when its question's +0x97 says so.
- **`PlayerContacts::on` is set by `add`** only while it is null, and points into the memory: it is good until that is emptied.
- The 256 faces are its own; `0x001E9098` only sets their count to 0.
- `0x00649E18` and `0x0064B4A0` read the second set as well, the contacts' +0x3DC2, +0x3DC4 and +0x74, and take walls out of the lists.

**For C14**: `0x0043285C` starts from the 256 numbers and is called from `0x001FE46C` in `0x001EA96C` alone, so nothing here waits for it. What it joins are corners of the 256 faces, not of the walls.

## Who needs what

| who | functions | what they need |
|---|---|---|
| Link put at his door (H9, docs/link.md) | `0x0052E454` | a line: C6 |
| Link back to safe ground (H11) | `0x001DC4C8`, `0x003418E0` | a line on layer 1, and a ball: C6, C9 |
| Link's own step | `0x00342C24`, and under it `0x00341D28`, `0x003408B4`, `0x0034097C`, `0x003405D8` | a ball and a line on every layer, the faces near him, the walls when he is flat: C9, C12, C13 |
| the action button, what can hit him | `0x00361A20`, `0x00362104`, `0x003617B0`, `0x00361910` | who is hit: C11 |
| the camera (W13, docs/world-frame.md) | `0x0036F6C8` | a line on layers 0 and 1: C6 |
| the camera when he is flat | `0x0066FA50`, `0x00670D14`, `0x0034E4B0`, `0x0034F08C` | a line, a ball, faces and planes: C9, C10, C12 |
| the world's step | none found | nothing: each actor asks for itself |
| a room or a block made | `0x001349D4`, `0x0016FD34`, `0x001BA1EC`, `0x0027E0C8`, `0x0035A3B8`, `0x004D1114`, `0x004D1E9C`, `0x004D2F20` | a wall put into the world: C2 |
| a stage made, a room entered (L8, docs/stages.md) | `0x002761A0`, `0x002769DC` | the rooms that are asked: `0x004A872C`, `0x004A8610` of C2 |
| actors that walk or fly | `0x001DA898`, `0x0018DC1C`, `0x00192FC4`, `0x00511A40` and the rest | C9, and C6 for what flies |
| actors that hit | `0x0014F510`, `0x0014FEBC`, `0x00386CA8` | C11 |
| particles that bounce | none | they have their own height (docs/effects.md) |

## The stories

In the order the game reaches them. The points are for size and difficulty together, 3 to 8.

| story | what it is | bytes | fns | points | for players | the test that tells | needs |
|---|---|---|---|---|---|---|---|
| C1 | What an actor's own file says, and the names of the lists and of the kinds of hit | 6,904 | 11 | 6 | an enemy gets its own shapes and weaknesses from its file | each name and some that are none; then every file of the player's profiles through `0x00324AC4`, the profile compared | nothing. **Ported** ("What is ported") |
| C2 (ported) | Walls and floors put into the world | 3,016 | 14 | 4 | the rooms' walls and the doors, blocks and platforms are there to be touched (nothing asks for them yet) | a still and a moved shape from the player's files, turned and stretched by drawn matrices, every byte; the rooms' lists on the player's stages. `0x004A8610` came before it, with the way into the next room | nothing |
| C3 | Which faces of a file are near a point | 7,468 | 3 | 5 | nothing to see yet; every question below starts here | the tree walked for drawn points in every one of the player's files, and for made-up trees: the lists of faces compared | C2. **Ported** ("What is ported") |
| C4 | Which faces of a file are near a box | 4,872 | 1 | 4 | the same for what moves far in a step | as C3, with drawn boxes, thin, wide and outside the file | C3. **Ported** ("What is ported") |
| C5 | A line against faces | 4,048 | 7 | 5 | the first wall between two points | drawn lines through the player's files as still and as turned shapes: where each ends, and at which face | C4. **Ported** ("What is ported") |
| C6 | A line against everything | 5,832 | 10 | 7 | Link stands on the floor at his door, the camera isn't behind a wall, and what flies or looks finds what is in its way | `0x004A8030` on a made-up room with every kind of shape in it, then on the player's stages; the answer and the collider compared | C5. **Ported** ("What is ported") |
| C7 | A ball against faces | 5,980 | 4 | 7 | Link and the enemies are kept out of walls and on the floor | drawn balls, at rest and moved, against the player's files; how far each is pushed out | C4; `0x00433ABC` of C5. **Ported** ("What is ported") |
| C8 | A ball against plain shapes | 5,696 | 7 | 6 | the same for pots, signs, people and blocks | each pair with drawn places, sizes and turns, touching, apart, one inside the other, numbers that do not compare | `0x0042BD5C`, `0x0042D8F4` and `0x004363B4` of C6. **Ported** ("What is ported") |
| C9 | A ball moved through the world | 6,752 | 5 | 7 | **things walk, fall and slide along walls**: the step of everything that moves | `0x004A7620` and `0x004A9F98` on the player's stages with drawn moves, short and long, with and without a room; the place each ends at | C7, C8. **Ported** ("What is ported") |
| C10 | The other pairs of plain shapes | 7,688 | 16 | 8 | swords, doors and areas that are no balls | as C8 | C8. **Ported** ("What is ported") |
| C11 | Who is hit | 4,088 | 9 | 6 | **hits land**: a sword on an enemy, an enemy on Link, a step on a switch | targets of every pair of shapes and of drawn reactions in drawn lists; who is told, with what, in which order | C8, C10. **Ported** ("What is ported") |
| C12 | The faces near a place, one by one | 5,268 | 14 | 6 | what looks at the ground itself: fire that spreads, Link by the edge of a wall, the camera when he is flat | the faces handed over for drawn places in the player's stages, in order | C4; `0x00433ABC` of C5. **Ported** ("What is ported") |
| C13 | The walls round someone flat | 7,552 | 6 | 8 | Link can go into a wall | `0x001E9098` at walls of the player's stages; the memory at `0x00709C78` compared | C12, C10. **Ported** ("What is ported") |
| C14 | Corners that lie together joined | 2,636 | 4 | 4 | he goes round a corner without a gap | drawn sets of triangles, corners a little apart, the numbers at `0x00733E3C` compared | C13 |
| **all** | | **77,800** | **111** | **83** | | | |

- **C1 is done.** Part of it is not collision: what else the file says of an actor went with it. **So are C2 to C13. Next C14.**
- **C6 was W13's `0x004A8030` and `0x004A97F8` too.**
- **Floats decide it.** Every one of these is long chains of multiplying and adding whose order shows in the last bit, and compares that tell a number from no number. A face touched or missed by one bit is a clip that works or doesn't.

## Left out, with why

| what | bytes | why |
|---|---|---|
| `0x001EA96C` | 80,724 | looks for a wall to go into, at every step, and makes what is drawn of someone flat, over corners: docs/link.md, "Link's own frame", L7 and L10 to L15. Link's step `0x00342C24` calls it. Its other callers `0x0015D6F4`, `0x001FF628`, `0x002F08B0`, `0x0033C524` are the actors' |
| the questions "what class is this" of the shapes (`0x005706BC` to `0x00570BF0`) | 1,512 | one line each in ours |
| `0x00435610`, `0x00436700`, `0x0043672C` | 252 | stand among these and are not collision: a drawn model, and a list of names |
| `0x00589A58`, `0x00589A74`, `0x00589EF8` to `0x00589FB4` | 564 | one or two lines each for certain actors; come with them |

## What is ported

| what | function | where |
|---|---|---|
| the rest of the object's constructor, and the loader's end | `0x004AB3EC`, `0x004A99E0` | `collision_mgr.cpp`, `CollisionMgr::makeLoader`, `dropLoader` |
| a file as a resource: made, read, let go, ended | `0x004335D4`, `0x004331F4`, `0x004331CC`, `0x00433684`, `0x00689510` | `collision_file.cpp`, `CollisionFile` |
| a file asked for by name | `0x004A8EB4`, `0x004A8D80` | `CollisionFile::load` |
| an actor's own file, and the names of the lists, of the kinds of hit and of the ways to be hurt (C1; docs/stages.md, "The player's profiles") | `0x00324AC4`, `0x00393508`, `0x0011F890`, `0x00436758`, `0x00436824`, `0x0043377C`, `0x00433944`, `0x00433B08`, `0x004349EC`, `0x00434AB8`, `0x00434C3C` | `src/game/actor/profile_file.cpp` |
| a shape from a file | `0x0043227C`, `0x00431F28`, `0x004302B8`, `0x0043422C` | `file_shape.cpp`, `FileShape`, `MovedFileShape` |
| how it is stretched and turned | `0x0043610C`, `0x00435ED0`, `0x0043625C`, `0x00435C2C` | `ShapeTransform` |
| a collider given one, and its place and part | `0x004EDC5C`, `0x004EDB28`, `0x004EDAB0`, `0x004EDB1C` | `collider.cpp`, `makeStill`, `makeMoved`, `setPlace`, `setPart` |
| the rooms that are asked, as a stage is made and as Link goes on | `0x004A872C`, `0x004A8610` | `CollisionMgr::startRooms`, `addRooms` |
| a collider put first in its room's list | `0x004A9510` | `CollisionMgr::addToRoomFirst` |
| which faces of a file are near a place: in its cube, in a whole cube, in the part of one a box covers, in all a box reaches | `0x0042E990`, `0x004317D4`, `0x0043081C`, `0x0042EFB0` | `file_tree.cpp`, `visitCubeAt`, `visitWholeCube`, `visitCubePart`, `visitBox` |
| a line against a shape from a file: one that stands still, one that can be turned and stretched; against one face; a face taken out of the file | `0x00431F44`, `0x00434558`, `0x0043033C`, `0x00433ABC` | `line.cpp`, `FileShape::line`, `MovedFileShape::line`, `FaceLine`; `file_face.cpp`, `FileFace` |
| a line and a box, the box between two corners | `0x0049EE84`, `0x0049F090`, `0x0068B2DC` | `line.cpp`, `lineMeetsBox`, `wayMeetsBox`, `boxBetween` |
| a line against everything; the squares about it; against one collider | `0x004A8030`, `0x004A97F8`, `0x00589A8C` | `CollisionMgr::line`, `gatherCells`, `Collider::line` |
| a line against a plain shape: which, a ball, a capsule, a turned box; a place and a line, two lines, an answer turned round | `0x0042AFC4`, `0x0042D218`, `0x0042D464`, `0x0042BD5C`, `0x0042D8F4`, `0x0042DA98`, `0x004363B4` | `shape_line.cpp` |
| two plain shapes, which function; a ball against a plane, a ball, a box, a capsule, a cylinder, a point | `0x0042DD38`, `0x0042AD18`, `0x0042B5DC`, `0x0042A260`, `0x0042B9C8`, `0x0042C2DC`, `0x0042D668` | `shape_pair.cpp` |
| the other pairs: a cylinder against a point, a plane, a cylinder, a box; a box against a point, a plane, a box; a capsule against a plane, a cylinder, a box, a capsule | `0x0042D784`, `0x0042B834`, `0x0042D064`, `0x0042B128`, `0x0042CBE4`, `0x0042E2E8`, `0x0042E170`, `0x0042ADDC`, `0x0042C7B8`, `0x0042A9F0`, `0x0042BB2C` | `shape_pair.cpp` |
| the boxes of a point, a plane and a capsule; a plane of four numbers | `0x0043244C`, `0x00432374`, `0x00433020`, `0x004323A0` | `shape.cpp`, `shape.h` |
| who is hit: one target asked, whether the hit may touch, whether the shapes do, who is told | `0x004EDD4C`, `0x00589DFC`, `0x004EDEDC`, `0x004EDEFC` | `target.cpp`, `CollisionTarget` |
| all targets asked, in every room and along a way; a target put in its room's list and taken out | `0x004A9640`, `0x004A9BDC`, `0x004A8BFC`, `0x004A9120` | `collision_mgr.cpp`, `CollisionMgr::queryRooms`, `queryAlong`, `addTargetToRoom`, `removeTarget` |
| a cylinder's constructor | `0x004336CC` | `shape.h`, `CylinderShape` |
| a listener to whom everything counts: the last part of nine kinds of actor, at +0x40C or +0x478 | `0x00433018` | `line.h`, `CountsAll` |
| a ball against a shape from a file: one that stands still, one that can be turned and stretched; against one face, in each of the two ways | `0x0042E4CC`, `0x00433D60`, `0x0068156C`, `0x00681D10` | `ball.cpp`, `FileShape::ball`, `MovedFileShape::ball`, `FaceBall` |
| the faces gathered about a ball: the squares about a place, one shape, one collider, all in the rooms asked | `0x004A8930`, `0x0042E7F4`, `0x004ED9F4`, `0x004A8334`, `0x004A8564`, `0x00432F74` | `gathered.cpp`; the last is `BallShape`'s constructor |
| the same in one room | `0x004AA9FC`, `0x004AACA0` | `gathered.cpp`, `gatherInRoom`, `gatherAroundInRoom` |
| the faces near a place: in all the lists, of one collider, those gathered, the one that is asked now | `0x004AAD4C`, `0x004A9178`, `0x0042E8C8`, `0x004A9B88` | `near_faces.cpp` |
| a face brought out of its file; a place and a length brought into it; how large a ball its cubes are made for | `0x00434F68`; `0x004342CC`, `0x00434418`; `0x005706B0` | `wall_shapes.cpp`, `WallTriangle::take`; `file_shape.cpp`, `MovedFileShape::intoFile`, `lengthIntoFile`; `FileShape::mostAtPlace` |
| a ball moved through the world, and in one room; against one collider | `0x004A7620`, `0x004A9F98`, `0x005896AC` | `moved_ball.cpp`, `CollisionMgr::ball`, `ballInRoom`, `Collider::ball` |
| what someone flat needs | `0x0043283C`, `0x001E8E70`, `0x00435920`, `0x00434E18` | `wall_shapes.cpp` |
| the plain shapes near a place | `0x004AAF44` | `near_faces.cpp`, `shapesNear` |
| a triangle that stands for a plain shape, turned, stretched and put in its place | `0x004352FC`; `0x0043627C` | `wall_shapes.cpp`, `WallTriangle::put`; `file_shape.h`, `ShapeTransform::refresh` |
| the walls round someone flat, and what is out of them ahead of him | `0x001E9098`, `0x001E98DC`, `0x001E9E40`; `0x001FE680` | `src/game/player/flat_walls.cpp`, `flatAhead`, `addFace`, `addShape`; `flat_walls.h`, `FlatWay` |

**A file that ends too soon** stops ours with the address of the instruction that would read past it (docs/fixes.md). The original reads on in the archive. The numbers of the kinds are not looked at here.

**Tests** (`tests/differential/test_collision.py`, `tests/objects/collision_read.py`):

- `collision_start`: the object with its loader made and ended, with room for all, for nothing, and for each part of it; triangles of drawn corners, among them numbers that do not compare.
- `collision_files`: every collision file of five of the player's archives, the smallest and the largest there are among them; 400 made up; and files cut short before each thing that is read. Every byte of the object and its places.
- `collision_load`: files asked for by name, once, twice, one that isn't there, and with no loader.
- `collision_shape`: still and moved shapes of the player's files (rooms, a door, a floor that moves, a beam) and of made-up ones, stretched, turned and put elsewhere by drawn numbers, flat ones, ones with no inverse, ones that do not compare and ones on the edge of what counts as a change. Every byte of the shape after each, and a sum over the bytes its file leads to.
- `collision_lists`: the rooms that are asked on ten of the player's stages, wherever Link is; shapes of the player's put first, last and in the squares, and taken out: every list from both ends.
- `collision_tree` (`tests/differential/test_collision_tree.py`): made-up trees of drawn triangles, gone down in the three ways, told and gathered, with the fissures and without, for drawn places, balls and parts of cubes, some of their numbers and the files' ones that do not compare or are without end;
  what is there from before; and a list of gathered faces that is full. After each: the faces told of and those gathered, in order, the room for them, the list of the touched from both ends, and what else is written.
- `collision_tree_drawn`: more of the same, in deeper trees with longer lists.
- `collision_tree_ends`: words that lead past the file's end, one by one, in each of the twelve loops; no room for the nodes; no file; cubes that lie in themselves.
- `collision_tree_files_0` to `_3`: every collision file in the player's archives, by its corners, on the edges of its cubes and outside on each side.
- `collision_box`, `collision_box_drawn`, `collision_box_ends` and `collision_box_files_0` to `_3`: the same for a box. Drawn ones are about a ball, thin, wide, across the edges of the cubes, on one, outside on each side or the wrong way round; each of a box's numbers is one that does not compare or is without end; one is taken past each side of
  a file by halves; and each finds or leaves faces that were touched before it. The words that lead out are tried in its own six loops.
- `collision_line` (`tests/differential/test_collision_line.py`): drawn lines through made-up files, still and moved, turned and stretched: through a face from both sides, beside it, along it, on its sides, through its corners, of no length. On one face, each compare a step of a float at a time; faces and lines with a number that does not compare or is without end;
  the faces gathered; listeners that take some, want no more, or straighten the shape meanwhile. After each: every answer told, how far back the end goes, what is written of the question, and the shape.
- `collision_line_drawn`: more of the same, and files whose words lead out. `collision_line_box`: a line and a box, the box between two corners.
- `collision_line_files_0` to `_3`: every collision file in the player's archives, still and as a moved one.
- `collision_line_shapes`, `collision_line_shapes_drawn` (`tests/differential/test_collision_shapes.py`): each plain shape's own function, and each through its collider: drawn sizes, places and turns, flat ones, lines that start inside, just touch, run along a side, of no length, each number a step of a float at a time or one that does not compare; a collider with a file and a ball.
- `collision_line_world`: every kind of plain shape in a room of one of the player's stages, in its lists and squares, some off or the asker's own: what is told, of which collider, in which order, where the end lies; and the squares about lines from all sides.
- `collision_line_water`, `collision_line_ice`: the player's collision files of two dungeons, still and turned, put in a room of each with plain shapes among them. Where the game itself puts them is not used: the places are drawn.
- `collision_pairs`, `collision_pairs_boxes`, `collision_pairs_drawn` (`tests/differential/test_collision_pairs.py`): a ball and each kind, either first, with and without an answer: drawn sizes, turns, places and places before, one inside the other, in one place, just touching a step of a float at a time, sizes of 0 and below, numbers that do not compare.
- `collision_solids_upright`, `collision_solids_boxes`, `collision_solids_capsules` (`tests/differential/test_collision_solids.py`): the pairs without a ball, either first, with and without an answer: made ones that stand along the axes, turned and tilted, a step of a float at a time about each compare; each number of a shape, its place and its place before one that does not compare, is without end or
  loses itself; then drawn ones, on each other's edge, apart, inside one another, middle on middle, of no size and flat, some of their numbers special ones.
- `collision_solids_own`: the boxes of a point, a plane and a capsule, the plane of four numbers, and the listener to whom everything counts.
- `collision_ball` (`tests/differential/test_collision_ball.py`): drawn balls at made-up files, still and moved, turned and stretched, with a shape that has moved itself: over a face, beside an edge, a corner, at rest, on their way, from behind. On one face, each compare a step of a float at a time, and each number of the question one that does not compare; faces with such numbers, and with sides along each other; one face further and further from the file's 0; the faces gathered; listeners. After each: every answer told, the box of the pushes, what is written of the question, and the shape.
- `collision_ball_drawn`: more of the same, and files whose words lead out. `collision_ball_files_0` to `_3`: every collision file in the player's archives, still and as a moved one.
- `collision_gather` (`tests/differential/test_collision_gather.py`): made-up files; one ball, several and none; a list that is full; each compare of the box, a step of a float at a time and with numbers that do not compare; the squares about places all over a stage's room.
- `collision_gather_world`: all of `0x004A8564` in a room of two of the player's stages, with their files still and turned and plain shapes among them: every byte of each shape, then lines and balls asked with what was gathered and without.
- `collision_gather_files_0` to `_3`: every collision file in the player's archives, still and turned.
- `collision_moved` (`tests/differential/test_collision_moved.py`): balls against one collider, with a plain shape, with one from a file, with both: how near is near enough, a step of a float at a time on each side; listeners that refuse; the watcher; the faces gathered. **What a file's faces answer is the test's own**, here and in the other `collision_moved` tests: met or not, with a push or without.
- `collision_moved_world`: drawn ways, short and long, in a room of one of the player's stages with every kind of plain shape in its lists and squares: where each ends, and who is told and asked of what, in one order. Where the cutting begins and ends, a step of a float at a time; the length of a step by the smallest depth; pushes from one layer to the next; whose room it is;
  the order of the nine squares; a list cut short and an end taken away meanwhile. `collision_moved_stops`: what is not there.
- `collision_moved_water_0`, `_1`, `collision_moved_ice_0`, `_1`: ways through the faces of the player's collision files of two dungeons, put in a room of each at drawn places with plain shapes among them.
- `collision_rooms_water_0`, `_1`, `collision_rooms_ice_0`, `_1` (`tests/differential/test_collision_rooms.py`): **a ball run whole, with nothing answered.** The rooms' own files where they lie, those of a door, a platform or a girder turned among them, and plain shapes: balls at the faces, over the floors, against walls, in one go and in steps, for all rooms and for one, most with
  a listener, a third with only the faces gathered before. After each, what was told in which order, the place, and every byte of the files' shapes. `link_rooms` (docs/link.md) runs it under Link.
- `collision_hits` (`tests/differential/test_collision_hits.py`): one target asked: every pair of kinds of shape, drawn, some of their numbers special ones; every kind of hit against drawn reactions, every group against every bit; whose reaction an asker without one gets; every way of who listens with what each says; boxes a step of a float at a time.
  After each: who was told, in order, all each was told with the bytes its pointers lead to, the push, and the reaction the question has afterwards.
- `collision_hits_player`: the reactions of the player's own actors.
- `collision_hits_world`: many targets in rooms' lists and in every room's, some in two, asked in each of the three ways for actors in rooms and in none, ended at each of those who are told; the way a ball goes, how far is too far a step of a float at a time; targets put in lists and taken out, with every list from both ends. `collision_hits_stops`: what is not there, and a way that never ends. `collision_hits_tube`: a cylinder as it is made.
- `collision_near_face` (`tests/differential/test_collision_near.py`): faces of made-up files, some of their numbers special ones, of shapes still, turned, stretched and both, before and after their matrices are made anew: every byte that is said of each; places and lengths brought into the file's space, with every byte of the shape; stretched least in each direction; and nobody asked, or no face.
- `collision_near_one`: one collider, still and moved, in each of the ways: every face told in order; the boxes and the choice between one cube and many a step of a float at a time, and each number one that does not compare; the faces gathered; a visitor that says it has enough, or that it took one, at each of the first few.
- `collision_near_world`: shapes in squares, rooms and in every room, some beside each other in one square: who is told of in which order, for each list, near and far; a list cut short meanwhile; and what is not there.
- `collision_near_gather`: `0x004AA9FC` and `0x004AACA0` for each kind of room, for actors in rooms and in none, for one ball and several: every byte of every shape after it.
- `collision_near_water_0`, `_1`, `collision_near_ice_0`, `_1`: places at the faces and on the floors of the rooms of two dungeons, with the player's own files, some of them turned and stretched, and plain shapes among them; half of them once more with the faces gathered in one room.
- `collision_flat_triangle` (`tests/differential/test_collision_flat.py`): drawn triangles as they are, turned, stretched and both, some of their numbers special ones: every byte that is written; and the turn from one direction into another (`0x00115B68`), by which a capsule is turned.
- `collision_flat_face`, `collision_flat_shape`: one face of a made-up file, and one plain shape of each kind, put among the walls: each compare a step of a float at a time and with numbers that do not compare; every kind, in every list; whose are left out; the one he is on; and the memory full. After each: every wall in order, every byte of it, and the memory's free places.
- `collision_flat_shapes`: `0x004AAF44` in a room with every kind of plain shape: who is told of, in which order; a list cut short meanwhile; and what is not there.
- `collision_flat_ahead`: `0x001E9098` in a made-up room, both ways, past a corner, with the wall he is on gone, near and out of sight, and with drawn answers from the two ways along the walls, for which the test stands in: what they are given, both lists, the memory, his contacts and the answer.
- `collision_flat_water_0`, `_1`, `collision_flat_ice_0`, `_1`: the same at the walls of two dungeons' rooms, with the player's own files, some turned and stretched, and plain shapes among them.

## Not checked

- The faces near a place, in play: the visitors are the tests' own, for those of the game are not ported. Whether the game stretches any shape that is asked this way.
- Someone flat, in play: nothing sets a wall yet, for `0x001EA96C` isn't ported, and the two ways along the walls are the tests' own answers. What sets +0x3DC3 is in play, and which walls have 0x260.
- Who is hit, in play: what the tests ask with is made up but for the reactions, and the listeners are the tests' own.

- A place whose cube lies in itself: the original never ends there, so only ours was read for it (docs/fixes.md).
- Everything said here of the questions themselves, past the tree: none of it ran. The six lists by who uses them are read off the calls; for a few the number comes from elsewhere and was not followed.
- What a file's bits 11, 14 and what is left of 0xB000 mean, and what the table of grounds says of each number.
- What each story flag is in play: 0x1FE is called the fissures here because of what it shows and hides.
- What `0x0042A124` and `0x00581A08` are for.

## The functions

Address and size, by story.

| story | functions |
|---|---|
| C1 | 00324AC4 1344, 00393508 316, 0011F890 204, 00436758 204, 00436824 2336, 0043377C 456, 00433944 376, 00433B08 600, 004349EC 204, 00434AB8 388, 00434C3C 476 |
| C2 | 004EDB28 308, 004EDC5C 64, 0043227C 248, 00431F28 28, 004302B8 132, 0043422C 160, 00435C2C 676, 00435ED0 572, 0043610C 336, 0043625C 32, 004EDAB0 32, 004EDB1C 12, 004A872C 112, 004A9510 304 |
| C3 | 0042E990 1568, 0043081C 4024, 004317D4 1876 |
| C4 | 0042EFB0 4872 |
| C5 | 00431F44 824, 00434558 1172, 0043033C 1248, 00433ABC 76, 0049EE84 88, 0068B2DC 76, 0049F090 564 |
| C6 | 0042AFC4 356, 0042D218 588, 0042D464 332, 0042BD5C 1408, 0042D8F4 420, 0042DA98 672, 004363B4 116, 00589A8C 880, 004A8030 724, 004A97F8 336 |
| C7 | 0042E4CC 808, 00433D60 1228, 00681D10 1988, 0068156C 1956 |
| C8 | 0042DD38 1080, 0042AD18 196, 0042B5DC 600, 0042A260 1936, 0042B9C8 356, 0042C2DC 1244, 0042D668 284 |
| C9 | 005896AC 940, 004A8930 716, 004A7620 2272, 004A9F98 2660, 00432F74 164 |
| C10 | 0042A9F0 808, 0042ADDC 488, 0042B128 1204, 0042B834 404, 0042BB2C 560, 0042C7B8 1068, 0042CBE4 796, 0042D064 436, 0042D784 368, 0042E170 376, 0042E2E8 484, 00432374 44, 0043244C 88, 00433020 384, 004323A0 172, 00433018 8 |
| C11 | 004EDD4C 340, 00589DFC 252, 004EDEFC 1416, 004EDEDC 32, 004A9640 440, 004A9BDC 956, 004336CC 176, 004A9120 88, 004A8BFC 388 |
| C12 | 004A9178 920, 004AAD4C 504, 004342CC 332, 00434418 320, 0042E8C8 200, 00434F68 916, 004A9B88 84, 005706B0 12, 004ED9F4 188, 0042E7F4 212, 004A8334 560, 004A8564 172, 004AA9FC 676, 004AACA0 172 |
| C13 | 004AAF44 1028, 001E9098 1856, 001E98DC 1380, 001E9E40 2296, 004352FC 728, 0043627C 264 |
| C14 | 004324A4 920, 0043285C 1428, 00432DF0 104, 0042D5B0 184 |
