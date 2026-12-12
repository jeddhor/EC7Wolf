# GitHub #60 to #73

Fourteen reports against 1.0-beta322, opened together on 3 December 2026.
Baseline: EC7Wolf 1.0-beta322. Engine base: ECWolf 1.4.2-9-g1bff92d
(18 February 2026), on the upstream 1.5.0pre line. Addresses follow
[github-issue-verification-2026-11-17.md](github-issue-verification-2026-11-17.md):
segment:offset is the Ghidra export's, five-digit numbers are physical
addresses in the memory image.

| # | Report | Finding | Change |
| --- | --- | --- | --- |
| 60 | Map errors on floors 19, 20, 21, 27, 30 | 19, 21, 27 are errors in the shipped maps, 20 is the map display, 30 is by design | Fixed under Original Map Errors (floors 19, 20, 21, 27) |
| 61 | The floor 30 vortex can be shot | DOS: it is an object, and destroying it wins | Fixed: shootable, ends the game |
| 62 | Solrac stun-locks | DOS gives the bosses no pain | Fixed |
| 63 | Semaj does no damage | Port bug: the bite never reached | Fixed |
| 64 | Floor 32's Otrebor never wake | DOS behaves the same | Explained; the sight rule from #68 makes it exact |
| 65 | Floor 31 transporters put you in walls | Port bug | Fixed |
| 66 | Stuck in a force field closed on you | Port bug (movement granularity) | Fixed |
| 67 | Charge pack behaves oddly | Matches DOS, except firing on an empty capacity | Fixed: an empty capacity cannot fire |
| 68 | Secret floor 2's Bandors all wake | Port bug: sight ignored sound areas | Fixed |
| 69 | No reaction delay before aliens fire | Several port differences | Fixed |
| 70 | Probes look slightly sideways | Mostly the original's eight-way movement | Rotation bearing corrected |
| 71 | Plasma rifle too weak | Port bug: wrong splash, and it hurt the shooter | Fixed to the original's splash |
| 72 | Soundfont support | Corridor 7's music is OPL, not MIDI | Not planned; see below |
| 73 | Sharp menus and screens option | New option | Added |

## #60: map errors

Each finding was checked against the map data and against what CORR7CD.EXE
does with it; none of these differ from DOS, so each fix sits under
Options > Gameplay > Original Map Errors, whose default (Classic) plays the maps
as shipped.

Every floor's perimeter corridor is reached the same way: from the room, a
door (251) between two lift panels (wall 28), with an ordinary moving wall
(plane-1 101) behind it. The native PushWall (2353:0c54) refuses to move into
any cell whose actorat word is set, and a door's is, so the wall is pushed
from the doorway into the room, never from the room outward. A search that
follows those rules reaches the perimeter on every floor but 29 and 30.

- **Floor 19.** The south exit at (25,61) has wall 131 where every other floor
  has door 251. Fixed makes it the door.
- **Floor 20.** The room at (58-59,4-13), and (55-57,11-13) beside it, is floor
  word 259, which the map setup draws grey on the inset map as it does every
  hidden alcove. Fixed draws the 25 cells of that room as floor. The cells, and
  the sound area, are unchanged.
- **Floor 21.** One orange crate (wall 138) stands in the corridor at (48,34).
  It is the only wall in all 46 maps with a floor code (260) in its object
  plane, which is what a crate stamped over a corridor leaves. Fixed makes it
  floor.
- **Floor 27.** The exit's moving wall at (57,60) sits between the corridor at
  row 59 and the door at (57,61). It can be pushed only from the door side,
  which cannot be reached, and pushed from there it would block row 59. Fixed
  makes it floor.
- **Floor 30.** The perimeter cannot be reached in DOS either; nothing is
  placed in it. Unchanged.

Tested in `tools/test_corridor7_health_energy.py`: each of floors 19, 21 and 27
walked with the rule off (stopped, as in DOS) and on (through).

## #61: the floor 30 vortex

Plane-1 268 is spawned by 16a2:080a through 2454:251c as an object of class 30:
shootable, counted with the floor's aliens, with hit points from column 23 of
the rank table (1500, 2000, 4000, 7000, 10000). The gun routine (2163:17c6)
takes any shootable object, so it can be shot and killed. KillActor (1ef0:127b)
gives class 30 5000 points and its death state (2b9e:02ac): C742 with sample 1,
C743, C744, then C745, whose think (2454:2497) sets the victory playstate. The
game loop (16a2:143d) treats that as the end of the game whatever the floor, so
destroying the floor 30 vortex ends the campaign: SEQFOUR, the floor report,
MISSION HIT/MISS RATIO, the high scores. Walking into a live vortex (TryMove's
actor pass) ends the floor instead, and on floor 40 that is the victory.

The port made the vortex a pickup, which cannot be shot. It is now an object
with the original's hit points, pain frame and death; touching it while it
lives takes the floor exit, and its last death frame ends the game. Tested by
shooting it on floor 30 (5000 points, then the status report and the mission
page) and by walking into it (floor 31). It has a new class name, C7EndVortex:
a save stores each actor under its class, and the old C7ExitVortex's saved
fields are an inventory item's, so the old pickup stays defined and a game
saved on floor 30 or 40 by an earlier beta loads with it.

## #62: Solrac's pain

DamageActor (1ef0:17ee) ends with a switch on the alien's class. Classes 20 to
29 -- Solrac, the Eniram Boss, the Mechanoid, Tymok and the rest -- go to a bare
return: no pain state. Tebazile (19) changes form at fixed hit-point thresholds
instead. The port gave Solrac a pain frame with a pain chance of 256, so every
hit cancelled his attack's 15-frame wind-up. All five bosses now have pain
chance 0. Solrac's pain frame is kept, never entered: a save records an
actor's frame by its index in the class, and removing the frame moved every
death frame after it, so a game saved by beta322 with a dead Solrac in it
crashed on load (the reporter's floor 30 save in #61 did). Loading now also
stops with a message, rather than reading past the list, if a save names a
frame a class no longer has.

## #63: Semaj

Semaj attacks only from T_Chase's adjacent case (chance 300: the next tile,
diagonals included). Its bite is the think of frame 566 (185b0):
`TakeDamage(US_RndT >> 4)`, 0-15, with no range, sight or accuracy test, on
every frame drawn. The port had the bite as a missile attack, started from any
distance, through A_MeleeAttack's range test, so every bite missed. Semaj now
attacks only from beside the player and the bite cannot miss. In a lab corridor
an unarmoured player standing beside Semaj lost 100 health in about 120 tics;
before, none.

## #64: floor 32's Otrebor

The two Otrebor (object 314, rank 3 only) stand in a six-cell pocket of floor
word 262 at (12-15,13), facing east into a wall. MAP32 has no doors, so their
sound area is never joined to the player's, and in DOS neither sight nor
hearing gets past that (see #68). They wake only when shot, or when the player
walks into their pocket. That is what the report describes, and it is the
original's behavior.

## #65: transporters

The eight channels (floor words 279-286) pair two cells each. When the player
steps on one (2163:0ae9-0b28) the original puts them on the centre of the other
pad, facing the channel's fixed direction (DS:1656: east, north, west, south,
twice over), freezes them for 30 tics and plays sample 13. The port kept the
player's offset from the pad they entered, and its crossing trigger fires a
step early, so they landed beside the far pad on the side they came from --
inside a wall for 56 of the game's pad entries. The port now lands on the pad
centre with the channel's facing, freezes for 30 tics and plays sample 13.
Tested on floor 31's channel 2, entered from the east and from the north: both
arrive at (26.5,28.5) facing north.

## #66: force fields

The original's toggle (2f28:1622) refuses to close a field only when actorat is
set for its cell: an alien or object there. The player is never in actorat, but
moves a whole frame at a time and nearly always steps clear. The port moves one
tic at a time and tested only the centre of each body, so a player whose
shoulder was still in the doorway was sealed in by a field that thought the
cell was empty. A field now refuses to close while any part of a living player
or alien is in its cell. Tested on secret floor 2's field: a player standing
half in the doorway who closes it now walks on; before, they could not move.

## #67: the charge pack

Every write to charge (DS:80de) and capacity (DS:80f0) was traced. The pack
(140f6) adds 100 capacity, up to 999, and never touches charge; recharge
(219a8) adds two a frame while charge is below capacity; the HUD gauge draws
`charge >> 2` and stops at 25 segments, so it never shows more than 100. Both
saves attached to the report have capacity 0 -- fired down -- with charge 164
and 80. A pack then raises capacity to 100: with 164 charge nothing visible
happens, and with 80 the gauge refills to exactly 100. DOS does the same.

The difference is the empty capacity itself: the original will neither fire
nor select an alien weapon whose capacity is spent (2163:1a30, from the fire
paths at 1550a, 15534 and 15659 and the select paths at 13a04, 15447 and
1549f), however much charge is left. The port fired on. It no longer does.
Remaining difference: firing can take the original's capacity below zero, so a
pack after a Disintegrator shot gives less than 100 there; the port stops at 0.

## #68: secret floor 2

This is MAP42, "Corr7 Secret 32", reached from floor 5: 47 Bandors in a room
whose floor is sound area 0, and a laser maze whose safe path is area 1, never
joined to it by a door. In the original no alien notices the player from an
area not joined to the player's -- not by sight and not at point-blank range:
SightPlayer (1374b) and CheckSight (13072) test the area first. The port tested
it only for hearing, so the Bandors watched the player across the boundary.
The laser trap (2f28:06d3) zaps the player when their own tile holds one of
the beams, and sets madenoise, so touching a beam wakes every alien in an area
joined to the player's. The port tested body overlap, which zapped the player
from the safe path, and made no noise.

Aliens now notice the player only from a joined area; a zap is noise and is
taken by tile; the Bandors' hearing is the original's (their four-tile sight
stays, as a port decision); and the call a dying Bandor makes to its neighbours
does not cross into an area that is not joined. Tested on MAP42: walking out of
the elevator onto the path, no Bandor wakes in 400 tics (before: two did, and
more over time); stepping onto the beams wakes them all.

## #69: reaction delay

The reaction delay was there, but what follows it was not the original's:

- **Fire chances.** Tenaj, Rodex, Solrac, the Mechanoid and Tebazile fired at a
  flat 16 in 256 a tic from any range. Their chase is Wolf3D's T_Chase, whose
  chance falls with distance; at six tiles the port fired about six times as
  often. The Eniram Boss and Tymok do fire at a flat rate (2454:0ed8, 1068),
  8 in 256, backing away within four tiles; Tymok had 16 and the Eniram Boss
  the distance rule. All now follow the original.
- **Sighting sounds.** FirstSighting (1ef0:2043, table cs:258f) plays a sound for
  every class but Semaj, Tebazile and the ordinary Eniram. Tenaj, Nerraw and
  Eitak (sample 54), Otrebor (57), Solrac (51), the Eniram Boss (68), the
  Mechanoid (40) and Tymok (21) had none, so the first warning was the shot.
- **Delays.** SightPlayer's table (cs:270c): 1 + `US_RndT`/6 frames for most
  classes, /4 for the Ailoprobe, /8 for the Eitak, a flat 2 for the Animated
  Probe, 1 for Semaj and the bosses. The port used /5 for all.
- **Group alerts.** An alien called in by an Ailoprobe, an Eitak or a dying
  Bandor went straight to its attack, skipping its delay; it now waits it out.

Not reproduced: Ailoprobe, Tenaj, Ttocs and Rodex sometimes start in a
non-firing state that backs away from a close player (more often the better
the player's weapon), which needs a new state machine.

## #70: Animated Probes

An alien's facing is one of eight directions, the way it is walking, so one
that flies at the player along a line more than 22.5 degrees off its heading
shows the neighbouring frame. The original does the same. The rotation's
bearing also used the sprite drawer's depth, which is pulled an eighth of a
tile toward the eye, and close up that swung it by a few degrees -- enough to
tip a heading already near a boundary. It now uses the true depth.

## #71: the plasma rifle

The bolt's blast (2f28:266f) rolls `US_RndT + 25`, 25-280, and hits whatever
stands in each tile from two west and north of the impact to one east and
south of it (the loop stops short of +2), shifted right by the Manhattan
distance: the impact tile takes it all, a tile away half, two tiles a quarter.
It walks actorat from past the player's slot, so the player who fired it is
never hurt. The port used a one-tile blast at about two thirds next to the
impact, nothing two tiles out, and it hit the shooter as hard as the aliens.
It is now the original's. A further rebalance, as the report proposes, would
be a new option; this change is the DOS weapon.

## #72: soundfonts

Corridor 7's soundtrack is OPL (AdLib) music, which soundfonts do not affect;
a soundfont is used only to play MIDI. A music pack that replaces the songs
with MIDI files does play, through SDL_mixer, which on Linux is pointed at the
system's FluidR3 soundfont when one is installed. A soundfont selector would
only matter for such a pack, and none exists for Corridor 7.

## #73: sharp menus and screens

Options > Display > Advanced Graphics > Menus & Screens. *Filtered* (the
default) is unchanged. *Sharp* turns xBRZ off for every frame that is not the
game -- title and credits, menus, the loading, intermission, status and score
pages, and the cinematics -- and puts the upscaled pack's pictures (which
include the status bar art) back to the originals while its walls and sprites
stay upscaled. Tested under both renderers at 1280x800 with xBRZ Auto: the
title, credits and menu frames carry only palette colours when Sharp (90-101
colours, against 2715-3448 filtered), and gameplay is filtered either way.
