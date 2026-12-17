# The game's known glitches and speedrun tricks

A catalog of what players do to *The Legend of Zelda: A Link Between Worlds* that the designers did not plan, how the community thinks each trick
works, which part of the game's code it depends on, and how we will show our port keeps it. A trick the port breaks is a port that is not
play-identical (CLAUDE.md, section 1). Written for players and for whoever ports the subsystem.

## How to read this

- **Only what the sources say.** "According to X" marks a community explanation; none is ours until our code shows it. Where a source gives no
  explanation the entry says "no explanation given".
- **Sources.** Three kinds, each linked per entry:
  - Written guides: ZeldaSpeedRuns (**ZSR**, `zeldaspeedruns.com/albw/...`, pages last updated 2022 to 2023 per their footers) and the TASVideos
    submission 9905 page (**TASV**, <https://tasvideos.org/9905S>).
  - Three public speedrun videos, cited with a timestamp: the 2026 100% run, 2:58:07 (**V100**,
    <https://www.youtube.com/watch?v=fABmfv9q1rY>), the 2023 any% run, 1:28:52 (**V23**, <https://www.youtube.com/watch?v=8RJZriioahY>) and the 2025
    commentated any% TAS premiere (**VTAS**, <https://www.youtube.com/watch?v=qX2ZNhRlce0>; TASV calls this link the "commentated version" of
    submission 9905, 1:12:35, its own embed being a different video). The timestamps come from transcripts of the videos; **they have not been
    checked against the videos' pages**. Entries taken from a video where no written guide was found say "no written source found". Speakers'
    words are theirs and mostly guesses.
  - Not read: the Zelda Wiki glitch page, Zelda Dungeon's glitch articles and speedrun.com's guides all refused the automated fetch (HTTP 403), so
    **nothing here comes from them**. Their lists may hold tricks missing here; a person with a browser should compare.
- **Our code.** Where a first look finds the function, by address in this US build. "not traced" is the honest default: most of these tricks live in
  code we have not ported yet. `python3 tools/ref.py <address>` (docs/reference-tools.md) shows what is known about any address.
- **Check.** How we will show the port reproduces it once the code is ported: a scripted input replay compared with the original's behavior (the original
  in the differential harness, or a recorded 3DS replay) from a named save state. The replay's inputs are listed per frame; frame counts are the ones the
  sources give.
- Credits are given only where the written source credits a discovery. Game files and images are not copied; descriptions are summaries.

## Which subsystems carry the most tricks

Counts are entries in this file; an entry can touch more than one subsystem, so rows overlap. They inform the porting order and the object model
(ALBW-104).

| Section | Entries | Why it matters to the port |
|---|---|---|
| Collision and out of bounds | 10 | Almost every clip is "Link ends inside or on a collision shape": the order of pushes, the shapes' extents and how the world is split into loaded areas decide them. Port the collision resolver exactly. |
| Story flags, cutscenes and the shop | 9 | The Ravio chain, the item-use gate, the cutscene overwrites and the skips are all flag and trigger logic. Flags must be set and read in the original's order. |
| Actors and enemy AI | 9 | Pushes, stun, aggro, sleep timers, escorts, boss cycles. |
| RNG | 9 | Own section above: the generator is traced; the order and count of draws is the spec. |
| Wall merging and moving platforms | 8 | Merge start and end freezes, merging through room changes and platform timing. |
| Item use, animation state and menus | 8 | Equip cancel, animation storage, fake flippers and the quick-equip list read the item and animation state machines. |
| Damage, knockback and invincibility | 7 | Damage boosts are the most used tool of all (most entries in other sections use one). They need the exact knockback, invincibility timing and what damage ends (rods, merges). |
| Death, respawn and loading zones | 7 | Where Link respawns is a saved position the original does not always update. |
| Camera, text and input timing | 4 | The camera feeds spawns and enemy behavior per the TAS author, so it is game state, not presentation. |

Counts are the entries filed under each section (the R-n, G-D, G-C, G-M, G-R, G-F, G-I, G-A and G-T items); an entry can touch more than one subsystem and
is counted once, where it is filed. Damage and collision are the two most shared: nearly every clip and skip combines a damage boost with a collision rule.

Porting order they suggest: the RNG (done in part: see below), collision, knockback and the item state machines first (most tricks need them), then the
flag and cutscene system, then merging and platforms, then respawn and loading zones.

## RNG (its own section)

What the sources say, collected as the spec for whoever ports the generator.

**Traced in our code** (Dispatch note #851, checked in `code.bin`, plus `docs/discoveries.md`):
- The generator is `sead::Random`, xorshift128 with four 32-bit words: draw `getU32` at `0x00111A64`; seeding with a number at `0x0049BB30` (each word
  is `0x6C078965 * (prev ^ (prev >> 30)) + i + 1`); seeding from the system tick at `0x0010FD28`, which reads the 3DS tick (`svc 0x28`, via `0x0010DA24`).
- The tick seed is called from 7 sites (`0x10D620`, `0x110C0C`, `0x19AF70`, `0x237634`, `0x30F258`, `0x4D7BFC`, `0x605B48`), the number seed from 4
  (`0x19B030`, `0x1ACB44`, `0x4D7D18`, `0x605B58`); `getU32` is called from 902 sites. The shared generator's creation at start-up (`0x0010D5C8`) is
  ported (ALBW-113). Which generator each caller uses and when each is seeded: not traced.

**What the community says** (all their words, none traced):
- **R-1. The seed and what feeds the draws.** The TAS author says RNG depends on Link's position when an enemy dies, "a couple other things" and the
  initial tick of the 3DS, and calls these the only things that affect it, unsure of the start-up part (VTAS
  [3:35](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=215s)). TASV's notes agree: the seed comes from the starting tick, deleting a save file named
  "Link" before the run matters, Link's position when an enemy dies changes drops, the author suspects a grid whose squares matter, and breaking pots and
  enemies advances RNG; the sync settings list "Initial Tick Count 0" (<https://tasvideos.org/9905S>). *Our port:* a replay seeds every generator
  explicitly; play seeds from our clock. The "position at a kill" claim means either a position-mixed draw or extra draws; **not traced**.
- **R-2. Drops change with a step after the kill.** A rat drops nothing if Link keeps walking, and drops with a side step first (VTAS
  [7:02](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=422s)); hitting exactly four pots gives a blue rupee in one room (VTAS
  [23:38](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=1418s)); the author gets hearts from pots on purpose in two boss fights (VTAS
  [45:57](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=2757s)). *Check:* a replay that kills the same enemy with and without the side step gives the same
  drop each time as the original.
- **R-3. The lamp changes enemy behavior.** Having the lamp equipped changes the enemy pattern in a Skull Woods room; the author does not know whether
  it is the flame or "an object on Link that has RNG" (VTAS [55:43](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=3343s)); TASV's forum summary says
  the same (unverified there). *Our code:* not traced; first look: whatever consumes the generator when an item is equipped.
- **R-4. The camera position changes enemy spawns** (VTAS [1:08:14](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=4094s), the author's words). See G-C1.
- **R-5. Bosses.** The author says the bosses' cycles "can be manipulated independent of RNG, it is just placement in the room" (VTAS
  [35:54](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=2154s)); a bomb gave "bad RNG" with the turtle boss (VTAS
  [49:44](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=2984s)). In a 100% run the Yuga clones' wall moves are called random (V100
  [49:12](https://www.youtube.com/watch?v=fABmfv9q1rY&t=2952s)).
- **R-6. What is random and what is fixed**, per the 100% run: random: the Rupee Rush rupees, the desert chest game (V100
  [1:01:09](https://www.youtube.com/watch?v=fABmfv9q1rY&t=3669s)), how long sleeping Thieves' Hideout enemies take to wake (V100
  [54:03](https://www.youtube.com/watch?v=fABmfv9q1rY&t=3243s)), the small enemies' moves in the Treacherous Tower. Fixed: the Tower's starting positions
  and rupee-enemy spawns (V100 [2:11:07](https://www.youtube.com/watch?v=fABmfv9q1rY&t=7867s)). Lost Woods ghosts: see G-A1 (the runs disagree).
- **R-7. The sound library's own generator** starts the same every game start (`0x004137E4`, state `0x007164D8`, `docs/discoveries.md`); that one is traced.
- **R-8. Frame counts.** None for RNG itself. A replay compares the sequence of values drawn (count and order) with the original's, then drops, spawns and
  boss moves follow.
- **R-9. A trick that needs "luck":** a bush hit can send Link across a gap early; the runner calls it luck based (V23
  [17:41](https://www.youtube.com/watch?v=8RJZriioahY&t=1061s); the ZSR Flippers Early page describes a bee doing the same,
  <https://zeldaspeedruns.com/albw/overworld/flippers-early>).

## Damage, knockback and invincibility

Common ground: ZSR calls taking damage on purpose to get out of bounds "Damage Boosting"
(<https://zeldaspeedruns.com/albw/techniques/damage-boost>), with sub-pages for each source. **Our code for all of these: not traced.** First look:
the knockback and invincibility handling in Link's damage code and the enemy/bomb/rod damage callers; the TAS and ZSR pages tell what to look for (an
invincibility window that ends, a push when two bodies overlap).

### G-D1. Tornado rod lifting (ZSR: discovered by Faschz)
- **Steps.** Lure an enemy that has a body (Armos, Gargoyle statues) next to the target, usually a corner. Take damage from it. Use the tornado rod as
  the invincibility runs out while the enemy moves toward you.
- **Happens.** Link goes up and is pushed onto ledges, railings, platforms or walls, or out of bounds; the Eastern Palace boss-key skip, the Hyrule Castle
  version, a Death Mountain mine dash and many more use it.
- **Explanation.** According to ZSR: damage gives brief invincibility; when it ends and Link's body overlaps the enemy's, he is pushed aside, and this
  also works in the air. A commentator in V23 says the same thing in other words: the enemy pushes Link into the wall, Link "occupies the same space"
  and pops out ([39:09](https://www.youtube.com/watch?v=8RJZriioahY&t=2349s)). In V23 the runner adds that the Eastern Palace one is finicky and "doesn't
  work sometimes" ([12:26](https://www.youtube.com/watch?v=8RJZriioahY&t=746s)).
- **Subsystems.** Knockback, invincibility, collision pushes, the rod's state.
- **Timing.** "Very precise" at Eastern Palace (V100 [47:17](https://www.youtube.com/watch?v=fABmfv9q1rY&t=2837s)); no frame count in ZSR; the Armos "ability
  frames" must line up (VTAS [11:31](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=691s)).
- **Sources.** <https://zeldaspeedruns.com/albw/techniques/tornado-rod-lifting>; V23 12:26; VTAS 11:31; V100 [15:40](https://www.youtube.com/watch?v=fABmfv9q1rY&t=940s).
- **Check.** From a save in the Eastern Palace boss-key room, a replay with the damage taken on frame N and the rod on frame N+k for a range of k
  gives the same position, damage state and rod state as the original on every frame.

### G-D2. Fire rod boost, bomb boost, lemon boost, recoil jump, enemy boosts (the damage-boost family)
- **Steps and what happens (ZSR).** *Fire rod boost* (found by Weegeechan): a fire pillar floats off a ledge and hits Link as he jumps; "the most popular
  form of damage boosting"; three setups (in a corner, off a ledge, against a wall with the Nice rod); timed "as your invincibility is wearing off".
  *Bomb boost* (Weegeechan): place a bomb, jump off at the last instant before it explodes; very precise, rarely used. *Lemon boost* (RickWithAnH): pick
  up a Nice Bomb, walk to the ledge holding it, throw it away from the ledge at the 3rd or 4th flash, jump off at once. *Recoil jump* (Linkshot): charge
  a spin attack against an object near a ledge; the sword's recoil knocks Link back and, near a ledge, makes him jump high. *Enemy boost* (Crow
  boost): jump off at the last instant before an enemy hits.
- **Explanation.** ZSR gives no mechanism beyond the timing windows; the recoil jump page gives its own theory (the sword's recoil plus a ledge).
- **Subsystems.** Knockback, invincibility, bomb timing (the red flashes), ledge jumps.
- **Timing.** "3rd flash", "4th flash", "last instant", "as invincibility wears off"; no frame counts anywhere in ZSR. Regular bombs are "frame
  perfect" for the Lorule Castle trial skip and the Turtle Rock boss skip and much easier with the Nice bomb (V100
  [2:57:11](https://www.youtube.com/watch?v=fABmfv9q1rY&t=10631s), [2:37:29](https://www.youtube.com/watch?v=fABmfv9q1rY&t=9449s)).
- **Sources.** <https://zeldaspeedruns.com/albw/techniques/fire-rod-boost>, `/bomb-boost`, `/lemon-boost`, `/recoil-jump`, `/enemy-boost` (all under
  `zeldaspeedruns.com/albw/techniques/`).
- **Check.** For each boost: a save at the ledge, replay the inputs with the bomb or pillar placed on frame 0 and the jump on frames N-2 to N+2; the final
  position must match the 3DS result for each N (the window's edges are what the community means by "precise").

### G-D3. Bombrod: a bomb ends the tornado state so a floor change fires
- **Steps.** Find elevated ground beside a plain loading zone (no staircase). Place a bomb, step near it, use the tornado rod at the right moment; the bomb
  hit ends the tornado state; if the height was enough, Link enters the loading zone for the floor above. In Hera, a room-stack version through ceilings.
- **Explanation.** According to ZSR: some floor changes are plain loading zones, tornado height can reach one without loading, and damage ends the tornado
  state so the zone triggers. Tower of Hera, per V23: the rooms are "genuinely stacked on top of each other" (commentator) (V23
  [21:28](https://www.youtube.com/watch?v=8RJZriioahY&t=1288s)); the TAS author says a bomb hit "makes Link actionable" so the rod can go up a room, "I guess"
  (VTAS [19:02](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=1142s)).
- **Timing.** The Hera version has "a two frame window at 60 fps" (V100 [37:03](https://www.youtube.com/watch?v=fABmfv9q1rY&t=2223s); V23 22:11). ZSR: "soon
  after the 4th red flash" on a raisable wall.
- **Subsystems.** Item state (the tornado rod's flight), bomb damage, loading zones (trigger volumes), the rod as "inactionable" state.
- **Sources.** <https://zeldaspeedruns.com/albw/techniques/bombrod>; V100 37:03; V23 21:28; VTAS 19:02.
- **Check.** The Hera room replay: the bomb on frame 0, the rod on frame N for N around the window; the zone must fire for the same N as the original and
  fail for N±1 outside it.

### G-D4. Early cave over the rocks: a bird's hit carries Link over (Power Glove skip)
- **Steps.** Lure a bird to attack from the southwest, then jump off the diagonal ledge toward it at the last moment, so that the damage lands just after the
  jump. Stay in the leftmost quarter of the ledge.
- **Happens.** The knockback carries Link over the small rocks into the Death Mountain cave entrance; the rocks are the only ones the game requires, so
  the Power Gloves are skipped. Triggering the eruption cutscene opens Ravio's full shop (G-F1).
- **Explanation.** TASV: "the 3D world allows the height gain". ZSR gives no mechanism. Reported from a watched speedrun, not in any source read: a thrown bush wakes
  the bird so that it attacks.
- **Subsystems.** Knockback direction and distance, whether the blocking rocks' collision is ignored in the air, bird aggro, carrying and throwing.
- **Sources.** <https://zeldaspeedruns.com/albw/overworld/power-glove-skip> (discovered by TDutchNick96 and thohill); <https://tasvideos.org/9905S>;
  VTAS [3:13](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=193s); V23 3:46 (a "bird lure" into the Moldorm tunnel, a different early skip).
- **Our code.** not traced.
- **Check.** From the save before the ledge, a replay that takes the hit on frames N..N+3 ends in the same cave-entrance state as the 3DS; N outside
  the window must fail the same way.

### G-D5. Boss and enemy damage rules that runners rely on
- **Full health gives sword beams** and keeping the hearts matters in the Tower and the Lorule Castle mini-boss (V100
  [2:15:44](https://www.youtube.com/watch?v=fABmfv9q1rY&t=8144s); VTAS [1:07:37](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=4057s)). *Code:* the sword-beam
  condition: not traced.
- **The hammer on the Thieves' Hideout boss.** V100 says a full animation "does double damage" ([58:50](https://www.youtube.com/watch?v=fABmfv9q1rY&t=3530s));
  V23 says a double hit and "quadruple damage for some reason" ([1:19:21](https://www.youtube.com/watch?v=8RJZriioahY&t=4761s)); the TAS author says two or
  four times the sword and two hits on a full swing, unsure of the number ([1:05:35](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=3935s)). **The runs disagree**;
  the code will settle it. *Check:* damage per hit with the hammer cancelled and not cancelled, compared with the 3DS.
- **The bow does twice the sword's damage** in the Hera boss fight, per the TAS author; in the final fight a run says the sword does 2 and arrows 2
  (VTAS [20:50](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=1250s); V23 [24:16](https://www.youtube.com/watch?v=8RJZriioahY&t=1456s)). **Disagree again.**
- **The great spin** does four times a gold sword's damage and hits through walls (V100 [2:35:49](https://www.youtube.com/watch?v=fABmfv9q1rY&t=9349s), the
  runner's stated figure). **Super lamp** does not recoil on Yuga (V100 [2:57:44](https://www.youtube.com/watch?v=fABmfv9q1rY&t=10664s)).
- **Subsystems.** Damage tables, sword beams, recoil. *Our code:* not traced.

### G-D6. Respect for invincibility and "eye frames"
- A Skull Woods floor master's grab lands on Link's tornado rod use with "maybe only a few frames of leeway"; the runner calls it "a good example of enemy eye
  frames" (V100 [1:50:50](https://www.youtube.com/watch?v=fABmfv9q1rY&t=6650s)). A hit enemy is invulnerable for a short time (V100 46:52). *Code:* not traced.
  *Check:* the number of frames of invulnerability after a hit, per enemy kind, compared with the original.

### G-D7. Damage refunds and refills stamina
- Taking damage during the tornado rod refunds its stamina; a void out refills stamina (TASV; V23 [30:21](https://www.youtube.com/watch?v=8RJZriioahY&t=1821s)).
  See G-S2.

## Collision and out of bounds

**Our code for all: not traced** unless stated. First look: the collision resolver, the "stand on top" logic for moving objects, and the trigger-volume
tests. ZSR calls the world a set of connected maps in places (below).

### G-C1. Camera position changes spawns (and may bound loading)
- The TAS author pans the camera down for "better enemy spawns" (VTAS [1:08:14](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=4094s)) and up to stop a
  bomb-throwing enemy at the first Lorule Castle mini-boss (VTAS [1:07:28](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=4048s)), "for some reason".
- *Why it matters:* the camera is game state that feeds spawns and AI, not just a view. Our one-screen view and wider view (ALBW-14) must not change it.
- **Check:** a replay with two different view widths gives identical spawns.

### G-C2. Ice rod clip: the floating ice block pushes Link through walls (found by Bunnybie per ZSR)
- **Steps.** Near water and a wall close to a corner, put an ice block floating in the water near the corner, cancel the rod's animation early
  (quick-equip cancel), walk off the ledge and swim under the block so it lands on Link; mashing B helps.
- **Happens.** Link is pinned between the block and the wall and pushed out of bounds; sometimes he can then walk under water.
- **Explanation.** According to ZSR: ice blocks gain a hitbox while floating in water, "similar to tornado rod lifting". The TAS author: "when it touches
  the water, it gets a big hit box ... and it pushes you through walls" (VTAS [51:54](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=3114s)).
- **Uses.** Swamp Palace entry and boss skips, the Desert Palace skip (G-C3), Flippers dungeon without the Titan's Mitt.
- **Sources.** <https://zeldaspeedruns.com/albw/techniques/ice-rod-clipping>; V23 [1:00:19](https://www.youtube.com/watch?v=8RJZriioahY&t=3619s); V100
  [1:59:53](https://www.youtube.com/watch?v=fABmfv9q1rY&t=7193s). A Swamp Palace first-room clip has two variants, one needing Link to face directly sideways (TASV).
- **Check.** Replay the clip's inputs; compare Link's position, the block's position and the collision push on every frame.

### G-C3. The Desert Palace skip (three glitches in a chain)
- **Steps (ZSR, discovered by Weegeechan, refined by Bunnybie and Zandergoth).** (I) Ice rod clip under the bridge south of the arena portal, then
  tornado rod up. (II) Fire rod boost off an open ledge onto the south wall. (III) A dash slide near the north of the arena that slides Link over the
  tower-sand gap onto the Heart Container and Irene's painting. An alternate two-damage-boost route exists (Roadagain, Anwonu, Koffingrockz).
- **Happens.** The whole dungeon, boss included, is skipped; the Titan's Mitt is not obtained (small and ice rocks can still be lifted); Desert Palace can
  be done before Thieves' Hideout; the fight, if skipped, leaves the boss silent ("the sound glitches and he is mute"; the north portal restores it, per
  ZSR). Doing Thieves' Hideout last then plays a different cutscene (G-F5).
- **Subsystems.** Collision, ice/fire rods, dash slide, sound state after a skipped boss, room loading.
- **Sources.** <https://zeldaspeedruns.com/albw/overworld/misery-mire> (section "Desert Palace Skip"); V23 [1:03:08](https://www.youtube.com/watch?v=8RJZriioahY&t=3788s);
  V100 [1:04:49](https://www.youtube.com/watch?v=fABmfv9q1rY&t=3889s); VTAS [52:38](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=3158s).
- **Check.** The three-step replay from a save at the bridge; every frame's position; the sound state of the arena when the boss is skipped.

### G-C4. Portal clipping and Hookshot clipping (ZSR: Kazooie; Chubfish)
- **Portal clip.** Lure an enemy in front of a Hyrule-Lorule portal, take damage as its stun wears off so Link is pushed from the portal, re-stun with the
  Hookshot, walk into the enemy while invincible, then into the portal. Usually Link falls into the void and reappears in front of the portal; if the wall
  is thin and there is ground on the far side, he clips onto it. Used for the Desert Palace entrance (Misery Mire portal). ZSR also notes the Hookshot and
  Sand Rod cost the same energy and have different stun phases.
- **Hookshot clip.** Take a hit that pushes Link halfway through a fence-like object, then fire the Hookshot; the chain takes an odd path and grabs at an angle
  it normally cannot. Used in one version of Rosso's Ore Mine skip and in skipping the 200-rupee Big Bomb payment (V100
  [2:08:35](https://www.youtube.com/watch?v=fABmfv9q1rY&t=7715s), where a runner says the enemy's collision "gets me stuck in the corner").
- **Sources.** <https://zeldaspeedruns.com/albw/techniques/portal-clipping>, `/hookshot-clipping`, `/overworld/rossos-ore-mine-skip`, `/overworld/big-bomb-flower`.
- **Check.** Replay from the portal with the enemy's position pinned; Link's void-or-clip result must match.

### G-C5. Thieves' Hideout: clipping through the B1 floor with a statue (ZSR: found by Zandergoth and MasterBacon)
- **Steps (the two-statue version).** In the west room of B1, put one Gargoyle statue on the raised bars, a second beside it, a bomb near the bar switch;
  hold the second statue, drop the first as the bomb blows. The first rises with the bars, slides onto the second and drops onto Link, pushing him down
  into B2 (or onto the top of a wall, using the rightmost bars). Falling into B2 is useless for finishing: the Thief Girl cannot pass the blocked doors
  when backtracking.
- **A one-statue version** was found "somewhat recently" per V100 (V100 [53:18](https://www.youtube.com/watch?v=fABmfv9q1rY&t=3198s)); a statue is also timed
  onto a switch with one statue (VTAS [1:01:08](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=3668s), credited in the video to G Chan).
- **Explanation.** The statue's slide onto Link's head, "pushed down". The project's own example of this family: standing on a rising object and the
  raise pushing Link out of bounds.
- **Subsystems.** Moving platforms (the bars), pushing objects (statues), collision resolve when an object lowers or rises onto Link.
- **Sources.** <https://zeldaspeedruns.com/albw/dungeons/thieves-hideout>; V23 [1:12:37](https://www.youtube.com/watch?v=8RJZriioahY&t=4357s); V100 53:18.
- **Our code.** not traced.
- **Check.** A replay from the save with the statues placed: Link's position on each frame after the bomb, compared with the original.

### G-C6. A wall pass as a Skull Woods enemy rears up; the boss pushes Link through a wall
- A speaker says walking through the wall as an enemy rears up was "the first glitch that was found" before the game's release (V23
  [1:10:33](https://www.youtube.com/watch?v=8RJZriioahY&t=4233s)); the TAS author calls "the boss pushes Link right through the wall into the end-of-fight
  loading zone" one of the oldest tricks (VTAS [58:41](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=3521s)). No written source found for either.
- **Check.** The replay from the boss room with the rod on frame N.

### G-C7. Secret loading zones (ZSR; discovered by RickWithAnH and Greenalink for two)
- Lorule Castle: a hidden zone far right of the entrance to the top of Hyrule Castle, reachable with an enemy clip and a bombrod; ZSR calls it "the only
  known way from Lorule to Hyrule without merging or dying". Misery Mire: a one-way zone to the Swamp Palace area. Golden Bee Cave: needs a modified game;
  the hidden exit is 2 game units south of the normal one. Stylish Woman's House: two identical zones stacked, "a developer oversight" per ZSR.
- **Lorule Castle gate clip** (Faschz, AJC868): a Red Hinox boost onto the railing and a walk at an angle clip past the door into a small room with no
  loading zone; exits only by Irene's Bell or a death warp (<https://zeldaspeedruns.com/albw/overworld/lorule-castle-gate-clip>).
- **Sources.** <https://zeldaspeedruns.com/albw/misc/secret-loading-zones>. **Check.** The positions of the hidden volumes against the 3DS, by walking
  Link into each from a scripted start.

### G-C8. Out-of-bounds collision is inconsistent
- A runner: collision out of bounds is "interesting"; "sometimes it is not there, sometimes it is, and there is no good indicator", worse on screen
  transitions (V100 [1:05:59](https://www.youtube.com/watch?v=fABmfv9q1rY&t=3959s)). Ice Ruins: thought impenetrable because of invisible walls until a
  method was found (V23 [47:06](https://www.youtube.com/watch?v=8RJZriioahY&t=2826s)).
- *Why it matters:* this is a statement about how areas load collision. Our loader must load exactly the original's collision sets, in the original's order.

### G-C9. Areas that are not loaded from the other side
- ZSR (Turtle Rock portal skip): some Lorule sections are one connected map; Dark Palace and Turtle Rock share one. A runner says some Lorule areas load
  only from certain sides (V100 [51:17](https://www.youtube.com/watch?v=fABmfv9q1rY&t=3077s), [1:27:35](https://www.youtube.com/watch?v=fABmfv9q1rY&t=5255s)).
- **Sources.** <https://zeldaspeedruns.com/albw/overworld/turtle-rock-portal-skip>. *Our code:* the area lookup at `0x004AD7A0` (docs/map.md) is the
  place to start: not checked against these claims.

### G-C10. Dungeon skips that are chains of the above (summary)
Ice Ruins' dungeon skip (ZSR, Mamgar, refined by AJC868, Lortwogo, Anwonu; "pause buffering helps the clip"; V23 [47:06](https://www.youtube.com/watch?v=8RJZriioahY&t=2826s);
V100 [1:43:58](https://www.youtube.com/watch?v=fABmfv9q1rY&t=6238s); VTAS [40:58](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=2458s)); Dark Maze skip (ZSR,
CloudMax); Rosso's Ore Mine skips; Swamp Palace entry; Turtle Rock; Thieves' Hideout miniboss and Big Key skips (ZSR, Rheault and AJC868). The three
videos disagree on methods in places (V100 moves a platform and uses a chest respawn; VTAS moves a platform during the room transition). Pages:
`zeldaspeedruns.com/albw/dungeons/ice-ruins`, `/overworld/dark-maze`, `/overworld/rossos-ore-mine-skip`. **Check:** each is a chain of the entries above and
gets its replay when the chain's parts are ported.

## Wall merging and moving platforms

**Our code for all: not traced.** First look: the merge state machine (wall detection, entry, travel, exit) and the platform/riser update.

### G-M1. The merge freezes the game briefly (a mechanic runners plan around)
- Runners say the game "freezes for a tiny bit when you start a merge and when you come out of one" (V100 [1:39:53](https://www.youtube.com/watch?v=fABmfv9q1rY&t=5993s)).
  The estimates differ: about a quarter of a second on an autoscroller (V23 [45:19](https://www.youtube.com/watch?v=8RJZriioahY&t=2719s)), about half a second
  in the final room (V23 [1:27:57](https://www.youtube.com/watch?v=8RJZriioahY&t=5277s)); the TAS author says about a second and a half, a garbled line.
  **No source gives a frame count.** In a tornado-rod jump the game "pauses for half a second or a second, I guess" (VTAS
  [39:33](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=2373s)).
- **Check.** Count the frames from the merge input to the first frame of travel, and from the exit input back to control, on the 3DS (hardware capture or the
  emulator that runs the original). Only then can the port be compared; until then the length is "not measured".

### G-M2. Merging through a room transition (a Zora does not talk)
- A runner keeps merging across a gap until the screen changes; the Zora on the far side then does not speak (V100
  [20:00](https://www.youtube.com/watch?v=fABmfv9q1rY&t=1200s); VTAS [15:52](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=952s): "if you merge out in that room, he talks to you").
  **No written source found.** *Subsystems:* merging, text triggers, room loading.
- **Check.** Replay both routes; the NPC's dialogue flag must match.

### G-M3. Skip merging with the bow, or with the tornado rod (ZSR; the TAS)
- Thieves' Hideout B1 west room: shoot the bow diagonally at the rising bars to pass them without merging (ZSR, no discoverer); a tornado-rod merge skip on
  the retracting platform saves only a few frames because equipping costs about a second (TASV). A Thieves' Hideout merge replaced by a tornado rod push
  to the floor is "about even" (VTAS [1:04:31](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=3871s)). Sources: <https://zeldaspeedruns.com/albw/dungeons/thieves-hideout>.

### G-M4. Merging into the wrong wall
- Lorule Castle second floor: a precise merge sticks Link into "a completely different wall"; the runner says it is frame and position perfect, with no
  practical use (V100 [2:56:22](https://www.youtube.com/watch?v=fABmfv9q1rY&t=10582s)). No written source found.

### G-M5. A hand falls early when Link merges under it (Skull Woods)
- The floor master falls when Link merges and tries to grab him; the TAS author uses it (VTAS [57:06](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=3426s);
  V100 1:50:50, G-D6).

### G-M6. Moving platforms and respawn (Ice Ruins)
- See G-R2: the respawn is not updated while Link is on a moving platform's neighbor.

### G-M7. A platform "slides out at pretty much the exact time" (House of Gales boss)
- With the tornado rod on top of the boss, a platform slides out and Link lands on a railing about two frames sooner (VTAS
  [26:34](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=1594s)); a bombed route up the pancake boss instead (V23 [30:37](https://www.youtube.com/watch?v=8RJZriioahY&t=1837s)).
- **Check.** The same-frame timing of the slide against Link's rod.

### G-M8. Merging does not always work
- "Sometimes merging does not let you merge" (V100 [35:31](https://www.youtube.com/watch?v=fABmfv9q1rY&t=2131s)); merging costs stamina (V23 14:43, see G-S2).

## Death, respawn and loading zones

**Our code for all: not traced.** First look: where the respawn position is saved on entering a safe tile.

### G-R1. Respawn abuse (ZSR: "the underlying mechanic" of several tricks; mechanics section "TBA")
- ZSR lists the tricks that exploit where the game places Link after a void out, drowning or lava: Fake Flippers, the Ice Ruins stamina scroll, Ice Ruins B4 key
  chest, the Lorule Castle 1F key timesaver, Sandcastling, the Skull Woods B2 key and the Hera 7F silver rupee chest (<https://zeldaspeedruns.com/albw/techniques/respawn-abuse>).

### G-R2. The respawn point is not updated on a chest, under a platform or against a wall
- A runner: "when you're standing on top of a chest or if you're hugging a wall, the game does not update where you should respawn" (V100
  [1:43:58](https://www.youtube.com/watch?v=fABmfv9q1rY&t=6238s)), and "on or under those platforms" (Skull Woods, V100 [1:51:53](https://www.youtube.com/watch?v=fABmfv9q1rY&t=6713s)).
  A V23 commentator guesses "a layer on top of you" ([1:09:00](https://www.youtube.com/watch?v=8RJZriioahY&t=4140s)). The TAS uses a bottom platform to set the
  respawn there (VTAS [57:39](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=3459s)).
- **Check.** From the save at the platform, a scripted void out; the respawn position must match the 3DS for each starting position.

### G-R3. A grab takes Link back to the last overworld entry, not the dungeon start (V100 [1:50:50](https://www.youtube.com/watch?v=fABmfv9q1rY&t=6650s)). Not traced.

### G-R4. Dying loses rented items (V23 [24:54](https://www.youtube.com/watch?v=8RJZriioahY&t=1494s)): the rental state resets on death.

### G-R5. Bell and weather vane skips (ZSR: Irene Bell Triggers; Flippers Early)
- After Eastern Palace four overworld spots trigger Irene's Bell cutscene. ZSR says the game can be finished without the Bell by avoiding them (flippers early,
  or the Road Skip, found by Roadagain: damage plus the tornado rod over a ledge). Not traced: what the triggers check.
- **Sources.** <https://zeldaspeedruns.com/albw/overworld/irene-bell-triggers>, <https://zeldaspeedruns.com/albw/overworld/flippers-early> (discovered by 5311216gnik).

### G-R6. Dark-water recovery
- Falling into out-of-bounds water is hard to recover from; a commentator says Link must use the tornado rod while falling out of it, "only a frame maybe" (V23
  [49:31](https://www.youtube.com/watch?v=8RJZriioahY&t=2971s)); ZSR's Dark Maze page: dive into the void boundary and use the rod "for a few frames" (RickWithAnH).
  Source: <https://zeldaspeedruns.com/albw/overworld/dark-maze>.

### G-R7. Fake flippers (swimming without the item)
- A runner: hit a screen transition the moment you enter water and the game puts you in the swimming state without the flippers; most flipperless
  Maiamai rely on it (V100 [34:05](https://www.youtube.com/watch?v=fABmfv9q1rY&t=2045s), "the speaker's explanation, not checked"). ZSR lists it under respawn abuse.
  Subsystems: room loading, water state. Check: replay the transition frame N.

## Story flags, cutscenes and the shop

### G-F1. The early Ravio chain (one trick: the early Death Mountain visit and the second Ravio are the same sequence)
1. Go to Death Mountain before getting the sword (the Power Glove skip, G-D4).
2. The eruption cutscene plays; the community says this sets a world flag that moves Ravio's shop into Link's house.
3. Die. Link respawns at the house and Ravio is already there.
4. Later, when the story's normal point comes (after the sword and the rest), a second Ravio appears; there are two for the rest of the game.
- **What the sources say.** ZSR (Item Rental Early; discovered by TDutchNick96): renting unlocks after any one of the eruption cutscene, the Flippers from
  Oren by returning the Smooth Gem (needs Ravio's Bracelet), or activating the weather vane in front of House of Gales. Even with rented items you cannot equip
  them until you get the Lamp from the Sanctuary grave, which unlocks the Y slot. Oddities: the shop moves into the house, leaving **two Ravios** and
  blocking the Bow slot (ZSR gives a workaround); Kakariko NPCs are duplicated; the pouch does not work if the Sanctuary is not beaten; the Zelda visit is
  altered. V23: a possible **third** Ravio, and the two answer differently by state ([9:18](https://www.youtube.com/watch?v=8RJZriioahY&t=558s)). V100: other
  early cutscenes "would crash the game", so the duplicate cannot be fixed (runner's belief) ([7:15](https://www.youtube.com/watch?v=fABmfv9q1rY&t=435s)).
  VTAS: the second Ravio sells only the bow at first, then the full shop opens after the bow is used ([4:02](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=242s)).
- **Explanation.** The runners say the cutscene sets "a world flag" (V23 [10:00](https://www.youtube.com/watch?v=8RJZriioahY&t=600s)). For the code: two separate triggers place Ravio (the cutscene's and the story point's); the normal one apparently does not check whether he is
  already there. **Not traced:** which flags, and whether the actor is spawned twice or the layout picks its actors from two flags that are both set.
- **Subsystems.** Event flags, actor spawn per flag, the shop and house layouts, death and respawn.
- **Our code.** not traced. Flags live in the save (docs/saves.md); the stage actor spawner is `0x00279C14` (docs/map.md).
- **Check.** From the save at the Power Glove ledge, replay steps 1 to 4 and then the story point; the actors in the house and shop on each load must match the
  3DS, and so must the shop's item list.

### G-F2. What lets you use items: three sources, three claims (a discrepancy to settle by the code)
- V100: the lamp ([10:01](https://www.youtube.com/watch?v=fABmfv9q1rY&t=601s)); V23: after the Sanctuary scene "I can now use items"
  ([8:58](https://www.youtube.com/watch?v=8RJZriioahY&t=538s)) and, later, Ravio's bracelet ([13:57](https://www.youtube.com/watch?v=8RJZriioahY&t=837s));
  VTAS: the lamp, got at the Sanctuary, and until the unlock cutscene plays rented items cannot be used ([5:33](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=333s),
  [6:08](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=368s)); ZSR: the Lamp unlocks the Y slot. A player's note: equipping is unlocked by getting the lamp. These may
  be steps of one chain. **Not traced.** *Menu rule for ALBW-89:* the Items page refuses equipping until the same flag is set.

### G-F3. The hidden stamina meter and the Stamina Scroll freeze (one chain)
- Getting Ravio's bracelet early means it is "never properly displayed", so the purple meter is not shown although the game tracks it; the runner counts item
  uses ([V23 13:49](https://www.youtube.com/watch?v=8RJZriioahY&t=829s)); skipping the early Ravio cutscenes also hides the bar but Link can tell when he is out
  because items stop working (VTAS [19:19](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=1159s)). Taking the Stamina Scroll in the Ice Ruins "fixes the bar" until the next area
  loads, then it freezes (V100 [1:45:05](https://www.youtube.com/watch?v=fABmfv9q1rY&t=6305s): "many mysteries on why it works that way"). The two are one chain on the project's reading (a speaker says the bracelet is "never properly
  displayed" and the scroll "fixes the bar"; no speaker states the whole chain in one sentence).
- **Subsystems.** HUD state, the energy gauge's visibility flag, area loads.
- **Our code.** The HUD's gauge is `Gm_HangonGauge`; its value is not in `save_progress` and is not traced (docs/hud.md). *Rule for our HUD (ALBW-91):* the
  meter is hidden whenever the original's is, and it freezes the same way.
- **Check.** Replay: Ice Ruins entry without the bracelet display flag, then the scroll, then an area change; the meter's state on each frame.

### G-F4. Cutscene overwrite and skips ("success skip", "cutscene succession skip")
- Leave a room on the same frame an event fires and the new cutscene overwrites the old one (the TAS author, who does not know exactly how it works): a bomb
  placed and the room left on the frame it explodes skips the hammer cutscene (VTAS [43:37](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=2617s)). TASV: a
  "success skip" (walk through a transition after an objective but before its cutscene; the cutscene plays about 2 frames after the trigger) and a partial
  success skip. Hitting switches so that the last is near the exit skips two cutscenes at once (VTAS [44:58](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=2698s)).
- A soft lock: if the chest cutscene and an item-get cutscene trigger at the same time (V100 [1:14:45](https://www.youtube.com/watch?v=fABmfv9q1rY&t=4485s), "very
  niche", hearsay). Walking a Thief Girl past the Thieves' Hideout door trigger twice skips its locking cutscene and its music (ZSR, Weegeechan).
- **Our code.** Not traced. *Check:* the same-frame replays, comparing the cutscene queue each frame.

### G-F5. Thieves' Hideout last: the sand rod cutscene replaces the Triforce stairs cutscene
- With the Desert Palace skipped, the sand rod is not needed there; finishing the Hideout last plays the item's cutscene and the long Triforce one is skipped
  ("the game gets confused", V100 [2:39:44](https://www.youtube.com/watch?v=fABmfv9q1rY&t=9584s); V23 [1:21:08](https://www.youtube.com/watch?v=8RJZriioahY&t=4868s);
  VTAS [59:14](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=3554s): "the cutscene to give you the item overwrites" the ending one). ZSR: the stairs remain but lead
  nowhere; the Sage cutscene plays instead of the Triforce stairs cutscene. <https://zeldaspeedruns.com/albw/dungeons/thieves-hideout>.
- **Check.** The cutscene queue and the world flags after the Hideout boss, with and without the earlier skip.

### G-F6. Hyrule Castle entered early: two world flags at once
- Entering early sets two flags, so the game thinks Link is in the second half; the guards and music are those of the earlier part; the soldiers cannot be
  passed without watching Zelda's cutscene (V23 [36:28](https://www.youtube.com/watch?v=8RJZriioahY&t=2188s); V100 [44:29](https://www.youtube.com/watch?v=fABmfv9q1rY&t=2669s);
  VTAS [31:41](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=1901s)). Zelda gives a "fake" pendant already owned; a runner believes the Master Sword checks only the
  other two (V100 [18:14](https://www.youtube.com/watch?v=fABmfv9q1rY&t=1094s), his belief). **Not traced.**

### G-F7. Pendant spawn skips
- Changing rooms or floors before a dungeon pendant's cutscene spawns skips it (TASV; V100 [33:28](https://www.youtube.com/watch?v=fABmfv9q1rY&t=2008s);
  VTAS [21:07](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=1267s)).

### G-F8. Fish skip and other cutscene-trigger skips
- ZSR Fish Skip (PatrickBolter): reach Oren without the stairs; walking into the trigger later plays the cutscene "glitched" because Oren already returned
  to normal size. ZSR's Dark Palace entry cutscene skips; a bomb rod up a ledge still fires the stairs trigger (V100 [27:06](https://www.youtube.com/watch?v=fABmfv9q1rY&t=1626s)).
- <https://zeldaspeedruns.com/albw/overworld/fish-skip>.

### G-F9. Shop and economy rules
- Ravio gives one item free if you cannot afford it (VTAS [4:43](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=283s); V23 [6:09](https://www.youtube.com/watch?v=8RJZriioahY&t=369s)).
  Gold bees only spawn after the bee-guy sequence (V100 [2:27:56](https://www.youtube.com/watch?v=fABmfv9q1rY&t=8876s)). Hero mode multiplies damage by four (V100 1:02:43).
  The pouch's second slot is limited to 100% in V100 and unrestricted in V23 ([35:19](https://www.youtube.com/watch?v=8RJZriioahY&t=2119s)): **disagree**; ZSR: the pouch
  does not work if the Sanctuary is not beaten. *Our code:* not traced; the economy and the pouch check are flags and a save field.

## Item use, animation state and menus

### G-I1. Quick-equip cancel (QEC)
- Ravio's gift lets Link equip from the touch screen without pausing; opening and closing the menu during an item animation skips the item's end lag, about a second
  per use (V100 [52:48](https://www.youtube.com/watch?v=fABmfv9q1rY&t=3168s); V23 [38:18](https://www.youtube.com/watch?v=8RJZriioahY&t=2298s); VTAS
  [11:24](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=684s), TASV "Equip cancel" and "Quick Equip Cancel"). The same item can be used again at once.
- **Subsystems.** Menus, item animation state, input. **Not traced.** *Check:* the frames from the first item press to the second use with QEC on frames N, compared.

### G-I2. The quick-equip list keeps scrolling and reverses
- Pressing quick equip faster than the list scrolls leaves it scrolling after the presses stop; held long enough it "starts going backwards" (VTAS
  [40:01](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=2401s)). A menu behavior our paged menus must reproduce when quick equip is ported. **Check:** the cursor index per frame.

### G-I3. Animation storage (ZSR: found by Powerstar9)
- **Steps.** Stand in water facing a dock, hold the stick toward it and B, release both once Link touches the dock but before he climbs out, then swim with the
  stick toward a wall: Link jumps when he touches it.
- **Happens.** The stored jump plays on contact with another surface, reaching low ledges; skips saving the Turtles. "If you are going to meet any trick in this
  game casually, it will be animation storage" (V100 [1:20:38](https://www.youtube.com/watch?v=fABmfv9q1rY&t=4838s)).
- **Explanation.** According to ZSR: stopping before the jump stores the animation; any other animation cancels it.
- **Sources.** <https://zeldaspeedruns.com/albw/techniques/animation-storage>; V23 [56:21](https://www.youtube.com/watch?v=8RJZriioahY&t=3381s); VTAS
  [48:03](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=2883s); TASV ("animation storage glitch", Turtle Rock). **Check.** A frame-by-frame replay of the dock release.

### G-I4. Dash slide, dash cancels and dash timing
- With the Pegasus Boots a dash then a slide crosses gaps; ZSR and the videos say the page "has no frame counts". The TAS author: "high horizontal speed, you
  lose less air time" (VTAS [17:39](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=1059s)); a dash can be kept across a drop by touching a wall (VTAS 53:42); a
  dash can start in mid-air "not following a big distance" (VTAS [1:01:40](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=3700s)); runners did not know a dash
  slide was unneeded at a stairs (VTAS 47:34). A boulder on Death Mountain can kill Link mid-slide (V23 [20:10](https://www.youtube.com/watch?v=8RJZriioahY&t=1210s)).
- **Subsystems.** Movement, collision, item state. **Not traced.**

### G-I5. One-frame and two-frame item windows (from the TAS author)
- Sword charge starts on the button step: 1 frame; a dash between two animations: 1 frame; an item used in the first two frames after a ledge fall to reach a
  platform; landing on a railing about 2 frames sooner; the Hyrule Castle balcony skip loses a couple of frames; the ending walk saves about 7 frames; a
  frame-perfect press before falling in water keeps momentum, "ice physics without pressing a direction" (VTAS [10:58](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=658s),
  [24:13](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=1453s), [1:03:10](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=3790s), [1:12:11](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=4331s)).
- *These are the game-loop checks the story asked for.* **Check:** each is a scripted input replay that must succeed on frame N and fail on N±1, as on the 3DS.

### G-I6. Bomb despawn at switches (V100 [1:14:26](https://www.youtube.com/watch?v=fABmfv9q1rY&t=4466s)): "for some reason sometimes your bombs will just despawn"; the runner does not know why. Not traced.

### G-I7. Equip/swap: a bomb hit makes Link "actionable" for the tornado rod
- A bomb hit during the rod's flight lets the rod gain height ("inactionable" otherwise, per the TAS author's guess) (VTAS 19:02, G-D3); an enemy hit that
  interrupts the rod gives height without using stamina (VTAS [19:47](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=1187s)). **Not traced.**

### G-I8. Items usable while merged
- A runner says the Bow of Light is "the only item you can use while merged" and using it elsewhere "will crash the game" (V100 [2:58:50](https://www.youtube.com/watch?v=fABmfv9q1rY&t=10730s)).
  A hit while merged unmerges Link automatically (VTAS [1:10:11](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=4211s)). **Not traced;** our port must not crash where the
  original does, but the behavior it falls back to is the original's.

## Actors and enemy AI

**Our code for all: not traced.** First look: the actor update loop and each enemy's state function; the object model (ALBW-104).

### G-A1. Lost Woods ghosts: fixed or not? (the runs disagree)
- V100: the ghosts' movement is predetermined, so only the end of each shuffle matters ([41:46](https://www.youtube.com/watch?v=fABmfv9q1rY&t=2506s)); V23: the
  start of the shuffle is always the same, the final direction is "different every time" ([32:25](https://www.youtube.com/watch?v=8RJZriioahY&t=1945s)). ZSR (Lost
  Woods, strategy by Hitaka): the patterns are "not as random as they seem" (<https://zeldaspeedruns.com/albw/overworld/lost-woods>): follow the single ghost that ends on the right; then the two that end north and south; the south path last.
- **Check.** Record the ghost end directions over 20 loads on the 3DS; compare the port's under the same seed. Whether the direction draws from the RNG: not traced.

### G-A2. Enemies follow the stick even when Link has no control (Treacherous Tower)
- Void out with the stick pointed at a corner; the enemies walk there; Link respawns next to them (V100 [2:19:11](https://www.youtube.com/watch?v=fABmfv9q1rY&t=8351s)). *Subsystems:*
  enemy aggro reading the stick state, death and respawn. *Check:* replay with and without the stick held while falling.

### G-A3. The Thieves' Hideout escort (Thief Girl) and the boss that needs her
- The boss does not spawn unless she is taken to the boss room; she can be left in a jail cell or stuck on a door frame; starting a dash makes her stop
  following at once (V100 [55:14](https://www.youtube.com/watch?v=fABmfv9q1rY&t=3314s); V23 [1:15:23](https://www.youtube.com/watch?v=8RJZriioahY&t=4523s); VTAS
  [1:02:02](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=3722s)). ZSR: the locking cutscene plays only when Link enters the trigger while leading her.

### G-A4. Eyeball duplication (Skull Woods)
- Throw the eye into the socket, pick it up again as it lands (the pick-up hitbox stays in front of Link): one eye serves both switches; the throw must be "in
  front of the thing"; the A press right before it goes in counts as placing it (V100 [1:52:29](https://www.youtube.com/watch?v=fABmfv9q1rY&t=6749s); V23
  [1:09:47](https://www.youtube.com/watch?v=8RJZriioahY&t=4187s); VTAS [58:07](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=3487s)). Explanation: the speakers' own; V23's
  commentator says the statue throw "makes no sense". **Check:** the object's holder and switch flags frame by frame.

### G-A5. Sleeping enemies wake at random times (V100 [54:03](https://www.youtube.com/watch?v=fABmfv9q1rY&t=3243s)); a boss that waits before its second phase (Swamp Palace, V100
  [2:02:08](https://www.youtube.com/watch?v=fABmfv9q1rY&t=7328s)); a guard's vision (V100 1:11:20).

### G-A6. Boss placement and cycles
- Bosses' cycles depend on Link's placement (VTAS [35:54](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=2154s), see R-5); the Thieves' Hideout boss can be stun-locked
  by the first hit (VTAS [1:05:18](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=3918s)); the final boss's tennis orb changes speed every hit and "trolls you" if matched (V23
  [1:25:57](https://www.youtube.com/watch?v=8RJZriioahY&t=5157s)); the final boss skips its long laser if shot at the bottom of the screen (VTAS 1:09:32); an unmerge while
  the arrow flies makes it turn and take the hit (VTAS 1:11:01, "I don't really know how it works"). **Check:** boss state per frame for the same inputs.

### G-A7. Pushing an enemy into a corner traps Link; stun items cannot repeat (V100 [2:08:35](https://www.youtube.com/watch?v=fABmfv9q1rY&t=7715s); ZSR portal-clipping page).

### G-A8. Weird NPC and item behaviors
- A man backs away at Link's walking speed (VTAS [33:05](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=1985s)); a gold-bee, Maiamai and heart-piece spawn appear "for no reason" in a
  place found by accident (V100 [1:06:35](https://www.youtube.com/watch?v=fABmfv9q1rY&t=3995s), and "somehow under the sand" 34:34); apples and heart drops can be netted into bottles
  (V100 [2:40:17](https://www.youtube.com/watch?v=fABmfv9q1rY&t=9617s)). Unexplained; not traced.

### G-A9. A few more actor facts the runners state
- A Lorule Castle enemy is stun-locked by an arrow every fourth hit (V23 [1:22:39](https://www.youtube.com/watch?v=8RJZriioahY&t=4959s)); knocking Treacherous Tower enemies into the
  void is faster than killing them (V100 [2:21:57](https://www.youtube.com/watch?v=fABmfv9q1rY&t=8517s)); the Yuga clones can swap places when paths cross (V100 49:12).

## Camera, text and input timing

### G-T1. Prompt cooldown
- A text prompt has a cooldown before A is accepted, so the cursor can be moved without losing time (VTAS [59:55](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=3595s)). TASV: text
  mashing alternates 12 and 14 frames per text box. *Check:* the first frame A is accepted, per prompt.

### G-T2. Input specifics
- TASV: the walk-straight-up input uses X 9 to 13 and Y 127 in the author's notes (the author calls X a range). The author's 3DS circle pad is off-center
  (VTAS [2:14](https://www.youtube.com/watch?v=qX2ZNhRlce0&t=134s)): **hardware, not game behavior; do not model it.** A runner says Link's movement is "slightly offset from the stick
  input" and is very noticeable on an emulator with a keyboard (V100 [2:19:48](https://www.youtube.com/watch?v=fABmfv9q1rY&t=8388s)): **not traced**; the stick-to-movement mapping (including its
  dead zone) is the thing to compare.

### G-T3. Swim timing
- TASV: one swim input can be used every 30 frames for the maximum swim speed; the author presses B one frame before a room transition. *Check:* swim speed by input frame.

### G-T4. Auto-scrollers
- ZSR's Death Mountain climb: boulder cycles are fixed by cave order, and a failed skip "changes the boulder cycle for the later half"; "roughly a half second"
  slower for a merge across the 3rd gap than the dash slide (<https://zeldaspeedruns.com/albw/overworld/death-mountain-climb>). Not traced.

## Tricks named by the sources but not explained

"Boosting" to reach the Zora cutscene early; ice shard flipping; one-cycling a Hera enemy; a "visual glitch in Skull Woods"; a possible Sand-rodless Titan's
Mitt route; "hookshot hang", "pixel perfect swim", "stalblind" teleport (TASV's forum summary, not verified); the Golden Bee Cave exit (needs a modified
game, ZSR); a Skull Woods skip to the Desert Palace painting that nobody has found (V23 1:05:14); the Maiamai "flipperless outside House of Gales" ("worst trick
in the game", V100 [29:29](https://www.youtube.com/watch?v=fABmfv9q1rY&t=1769s)). Entries will be added when a source explains them.

## Where the sources disagree (to settle in the code, not by choosing)

1. What enables item use: the lamp, the Sanctuary scene, or Ravio's bracelet (G-F2).
2. The Lost Woods ghosts: fixed, or a fixed start with a varying end (G-A1).
3. The hammer on the Thieves' Hideout boss: double damage, a double hit, quadruple damage (G-D5).
4. The pouch's second slot: 100% only, or unrestricted (G-F9).
5. The merge's freeze: about a quarter, half or a second and a half of a second, nobody counted frames (G-M1).
6. Bow against sword damage in the final fight (G-D5).

## Not yet done

- The Zelda Wiki, Zelda Dungeon and speedrun.com guides (blocked to the automated fetch) are not compared; a person with a browser should read them and add what is
  missing.
- The three videos' timestamps are the transcripts' and are unchecked against the video pages.
- Every "our code" line that says "not traced" is a to-do for the story that ports that subsystem; this file is the checklist.
