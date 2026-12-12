# Corridor 7 single-player support

ECWolf can detect the supplied Steam/CD release of **Corridor 7: Alien
Invasion**, read its original files directly, and play its 40-floor
single-player campaign plus all six bonus floors through final victory. The
remaining archived maps also load, but multiplayer is outside this support
target. ECWolf does not include commercial Corridor 7 data; provide files from
a legally owned installation.

Keep these files together in one game-data directory:

- `CORR7CD.EXE`
- `MAPTEMP.CO7`
- `GFXTILES.CO7`
- `VGADICT.CO7`, `VGAHEAD.CO7`, `VGAGRAPH.CO7`
- `AUDIOHED.CO7`, `AUDIOT.CO7`
- `AUDIOMUS.CO7` — optional, and the only optional one: the game starts without
  it and falls back to the AdLib effects in `AUDIOT.CO7`, but it holds the 100
  digitized sounds that are most of what Corridor 7 sounds like.

Nothing else from a Corridor 7 installation is read — not `GFXINFOV.CO7`, not
`SETUP.EXE`, `CORR7.BAT`, `CONFIG.DAT`, `CONFIGD.DAT` or `AUTOSAVE.DAT`. The
required set is the one `LookForGameData` insists on (`wl_iwad.cpp`), verified
by running the game from a directory holding those files and nothing else.

The recognized CD executable is 250,776 bytes, and it is required rather than
merely useful: the game's palette is embedded in it and is read out at runtime
as the `C7PAL` lump, which `iwadinfo.txt` lists in `MustContain` — without the
executable the data is not recognized as Corridor 7 at all. The palette and
other commercial resources are not embedded or redistributed.

### The CD soundtrack

The disc's music is redbook audio and is not in any of the files above. To use
it, rip your own disc into a `cdaudio` directory beside the game data, naming
each file for its physical track number:

```sh
tools/make_cdaudio.py Corridor7.cue /path/to/game-data/cdaudio
```

That writes `track02.ogg` … `track09.ogg`; the game plays tracks 3, 5, 7 and 9,
which are the four pieces of music. When they are present the AdLib songs are
not used at all, exactly as on the disc — including at the title screen and
between floors, where the CD release plays nothing and lets the current track
run on. Without the directory the game says so on startup and uses the AdLib
soundtrack. See the notes at the top of `src/c7_cdaudio.cpp` for how the disc
chose tracks.

### The CD cinematics

The disc also carries three animations the floppy release does not, and the DOS
installer leaves them on it — so they are in nobody's installed game directory.
Extract them once:

```sh
tools/extract_c7_video.py Corridor7.cue /path/to/game-data/video
```

That writes `SEQONE.CO7` (the Capstone logo), `SEQTHREE.CO7` (the opening
cinematic) and `SEQFOUR.CO7` (the ending). The first two play at startup before
the title, the third on final victory; any key skips one. Without the directory
the game says so on startup and behaves exactly as it did before.

`SEQFOUR.CO7` is why the victory page was listed under known deviations as an
"evidence-based reconstruction because the installation does not contain the
external cinematic files": it never left the CD. See
[corridor7-video.md](corridor7-video.md). What follows it is now the original's
too; see "The ending" below.

### The floor objective banner

"Eliminate Aliens To Secure Floor" is drawn as a solid stencil in **(255,255,0)**,
measured from a DOSBox capture of the CD release on MAP01 rather than chosen.
Palette entry 3 — (215,215,0) — was used here previously and reads as dull olive
over the bright ceiling gradient MAP01 opens on, while looking right over the
darker walls most floors start on. `tools/test_corridor7_topmessage.sh` pins it.

### The infrared laser barrier

The "Infrared Invisible Barrier" traps (map objects 28 and 84) have no drawing
code of their own, and adding some is how they get worse. Their artwork — C006,
three floor-to-ceiling rods, and C062, a speckled energy ring — is painted
**entirely in palette indices 232-239**, one of the four eight-entry ramps the
released game rotates in the DAC. That single fact is the whole effect:

* Those eight entries are **(0,0,0) in the base palette**, so the barrier is
  black-on-black in normal vision. It is not hidden by a rule; it has no color.
* Under infrared they become a **32 / 69 / 105 / 142 / 178 / 219 / 255 / 0 red
  sweep** (`Corridor7InfraredPal`), so the artwork lights up.
* The ramp **rotates continuously**, and the artwork's indices already climb it:
  C006's two outer rods run position 0→7 top to bottom and its center rod 7→0,
  so the bright band travels down the outer rods and up the middle one at the
  same time. C062's ring is a random scatter of all eight positions, which
  reshuffles into crackling static.

Nothing there is barrier-specific. `C7ShadeWorldSpriteColor` already cycles and
full-brights indices 208-239 for every Corridor 7 world sprite, and the GL
shader's `c7Cycle` does the same, so the traps come out right by being drawn
like anything else. The port previously replaced them with a hashed white
dissolve; that lost the traveling sweep, lost the ring's shape, and could not
have looked like the original because the original never draws over the sprite.

The remaining special case is visibility: the statics are skipped outside
infrared (`C7VisorCanSeeActor`), and that is **confirmed against the DOS
release** — the barrier is visible under infrared and nowhere else. The artwork
explains most of it on its own: under night vision the whole ramp collapses to a
flat (0,40,0) in `Corridor7NightVisionPal`, so there is no sweep to reveal, and
in normal vision the beams are black. The gate covers the remainder, which is
the small gray mount at each end of a rod (indices 21/25/29/30/32, the only
non-ramp texels in C006).

`tools/test_corridor7_laserbarrier.sh` pins the result in both renderers: all of
the ramp's distinguishable levels present, no single level dominating, the
pattern moving between frames, and not one ramp pixel in normal vision.

### The Invulnerability Sphere

Two things about it were wrong, and they are worth separating because they had
different causes.

**It was invisible.** The sphere runs for 2100 tics — thirty seconds — and there
is no counter for it anywhere on the status bar, so the strobe is the only thing
that tells the player it is still going. There was none. `UpdatePaletteShifts`
now blends yellow over the frame for eight tics in every sixteen: strong enough
to read as a strobe, clear on the off beat so half of every second gives back an
untinted view of the level, and well under the health chamber's alpha because
this is on screen for half a minute rather than a quarter second.

**It did not protect against everything.** `player_t::TakeDamage` checked it,
but not every Corridor 7 damage source goes through `TakeDamage`. The energized
walls (IDs 6/14) subtract from the health counter directly — which is what the
released executable does, and why the code is written that way — so they went on
hurting a player who was supposed to be immune. `C7IsInvulnerable` is now shared
between the two paths, and the energized walls skip their sound and shock
palette along with the damage: none of the three is anything but a reaction to
being hurt, and the shock DAC was also stamping over the sphere's own strobe
twice a second.

`tools/test_corridor7_invulnerability.sh` pins both, using the laser barrier as
the damage source because it is the one a headless run can stand in. A control
run without the sphere loses a quarter of the LIFE gauge over the same frames.

### Confirming a new mission

Starting a new mission throws away the one in progress, and the released game
asks first. The port did not — the C7 main menu wires "New Mission" straight to
the rank screen, bypassing the episode listener that carries Wolf3D's version of
this check.

Both prompts are the executable's own wording rather than Wolf3D's, and both are
strings sitting in it: **"Quit current game (Y/N)?"** (4557:0de6) for starting a
new mission over a running one, and **"End current game (Y/N)?"** (4557:0dac)
for Abort Current Mission, which had been showing Wolf3D's much wordier
`ENDGAMESTR`. Their placement in the data segment is what assigns them — the
first sits with the rank-selection strings, the second with the save/load and
F-key cluster.

### Bonus floors and the floor report

A bonus floor is a score run. CORR7CD.EXE sets aside health, bullets, armor,
visor charge, alien weapon energy and the owned and selected weapons when the
player takes a bonus elevator, and hands them back when the floor ends -- by
its exit, or by the player's health running out, which the original counts as
finishing the floor rather than dying. Ammo capacity and mines are not in that
set: a capacity pack found on a bonus floor is kept, and mines dropped there
stay spent. Score is the point of the floor and is kept. The next floor's setup
then puts the health maximum back to 100 and caps health at it, resets
alien-weapon capacity to 100 (keeping the charge itself, even above it) and
ends an invulnerability sphere, as on any floor; the port now does those on every floor change, where it used to carry
some of them over.

The entry state is taken on arrival by whatever route -- elevator, warp, or a
new game started on the floor -- and travels in saves. A save made on a bonus
floor by a build from before this has no entry state to give; loading it takes
the loaded inventory as the run's baseline and says so in the log, rather than
guessing an earlier one.

Every floor ends on the status report. Its BONUS is the efficiency rating times
100, and the rating is the average of aliens eliminated and restricted areas
found (a floor with none of either scores zero for it); a bonus floor shows
N/A for restricted areas and is rated on aliens alone. A bonus floor then shows
a second page, **BONUS LEVEL HIT/MISS RATIO**: a block per shot fired and per
shot hit, the accuracy, and an award of the accuracy percentage times ten for
each started hundred shots. The port used to pay that accuracy award on every
floor, under the status report's name, and never paid the status report's own.
Both pages are laid out from the executable's own drawing code and compared
against DOS captures glyph for glyph, drop shadows included. A player who fires
enough shots on a bonus floor pushes the page's results off the bottom of the
screen; that is the original's layout, reproduced on purpose -- see "The
hit/miss page runs off the screen" under known deviations.

`tools/test_corridor7_bonus_floor.sh` covers the restore, its exceptions, the
lethal route, save/load and all six bonus routes.

### The ending

Leaving MAP40 ends the campaign as CORR7CD.EXE ends it: the `SEQFOUR` cinematic,
MAP40's status report, then **MISSION HIT/MISS RATIO**, then the high scores
-- and only if the score ranks; otherwise straight back to the attract loop.
There is no victory page. The port used to show one ("CONGRATULATIONS! You have
destroyed the vortex" over floor, kill and secret ratios and a rating), built
from strings the executable carries in a routine nothing calls and from the
labels of the death report.

The mission page is the bonus floors' hit/miss page over the whole game's
shooting: every floor's shots and hits, bonus floors included, are added to the
mission's totals when the next floor starts, and the last floor's are added on
the page itself. A block stands for a hundred shots, rounded down; the award is
the same formula. The totals start at zero with a new game or a warp and travel
in saves. A save from before them loads with zero totals and says so, so its
ending counts from that floor on.

A map pack's last floor ends the same way, and gets its status report whether or
not its MAPINFO asks for a tally, because every floor gets one in the original.

The high-score table now has the original's black drop shadows, and the row
being earned is its navy bar in a yellow frame with the name typed in the row's
colour. The table stays up for six seconds or a key after a name is entered, on
the death path as well. Evidence, addresses and the DOS comparison are in
[corridor7-ending-verification-2026-11-14.md](corridor7-ending-verification-2026-11-14.md);
`tools/test_corridor7_ending.sh` covers it.

### Combat damage

Weapons and aliens hit as hard as they do in CORR7CD.EXE, which the port did
not until beta301. Every roll is Wolf3D's `US_RndT`, 0..255. A player's gun
does a quarter of it point-blank (0-63) and a sixth farther out, the shotgun
adding 100, 50 or 25; the Taser is a short-range gun through the same routine.
The M-343 and assault cannon fire three rounds a cycle on three frames, the
dual blaster two. Alien gunfire is Wolf3D's `T_Shoot` -- 0-63 beside the
player, 0-31 at two or three tiles, 0-15 beyond, with classes 8 and up shooting
as if a third closer -- and every alien's attack sequence follows its released
state chain, shot for shot. Nerraw and Eniram shoot, and the Semaj bites, on
every frame drawn in their attack pose, five times at the period-correct rate.
The plasma rifle's bolt goes off for 25-280, halved for every tile of Manhattan
distance, over the original's 4x4 tiles -- two west and north of the impact,
one east and south -- and never hurts the player who fired it (2f28:266f). The
port's blast reached one tile, at two thirds of the roll next to the impact,
and hit the shooter as hard as anything else (GitHub #71). Alien
charge refills by two per frame, not per tic. Before, the guns did four times
the original's damage and the aliens about a fifth of it. Evidence and
measurements are in
[github-issue-verification-2026-11-15.md](github-issue-verification-2026-11-15.md).
A released state's action runs as its frame ends, so each shot lands as the
following frame appears, never on the tic an alien decides to attack; and an
alien's rotation frame follows the line from the eye to it, not the view
direction, at any aspect ratio. See
[github-issue-verification-2026-11-16.md](github-issue-verification-2026-11-16.md).

### How aliens notice the player

No alien notices the player from a sound area that is not joined to the
player's -- not by sight, and not even at point-blank range. SightPlayer and
CheckSight in CORR7CD.EXE both test the area first; the port tested it only for
hearing, so on secret floor 2 (MAP42) the Bandors watched the player through
the boundary of the laser maze and all came for the elevator (GitHub #68).
The same rule keeps the two Otrebor in their pocket on floor 32 (#64).

Once an alien has noticed the player it waits out its reaction delay, plays its
sighting sound, and only then starts its chase (GitHub #69). The delays are the
original's: 1 + `US_RndT`/6 frames for most aliens, /4 for the Ailoprobe, /8
for the Eitak, a flat 2 for the Animated Probe and 1 for Semaj and the bosses.
Tenaj, Nerraw and Eitak (sample 54), Otrebor, Solrac, the Eniram Boss, the
Mechanoid and Tymok had no sighting sound, so the first thing the player heard
was the shot. An alien called in by an Ailoprobe, an Eitak or a dying Bandor
waits out its own delay too, and the call does not cross into an area the
caller's is not joined to; it used to make a whole group open fire at once.

Most aliens' chance to fire falls with distance, as Wolf3D's T_Chase has it.
Tenaj, Rodex, Solrac, the Mechanoid and Tebazile used to fire at a flat rate
from any range: at six tiles, about six times the original rate.
The Eniram Boss and Tymok do fire at a flat rate, as in the original, but at 8
in 256 a tic, half what Tymok had, and both back away from a close player.

Solrac, the Eniram Boss, the Mechanoid, Tymok and Tebazile take no pain
(DamageActor gives classes 19-29 none; Tebazile changes form instead). Solrac
had a pain frame, and every hit cancelled his wind-up, so steady fire held him
in place (GitHub #62).

Semaj bites only from beside the player, and once the bite has started it
cannot miss: 0-15 on each of the five frames of the bite, with no range test
(185b0). It used to start biting from across the room and miss every time
(GitHub #63).

The Bandor's disguise keeps its four-tile sight range, a port decision; its
hearing is the original's, so a gunshot or a laser zap in a joined area
unfolds every Bandor in it.

### The vortex

The vortex on floors 30 and 40 is an object in the original, not a pickup:
shootable, counted among the floor's aliens, with 1500 to 10000 hit points by
rank. Walking into it while it lives ends the floor (on floor 40, the game).
Destroying it ends the game on either floor, with the full ending -- 5000
points, its death frames, then SEQFOUR, the reports and the high scores --
because C745's think sets the victory with no floor check. The port made it a
pickup, which could not be shot (GitHub #61). A game saved on floor 30 or 40
by an earlier beta loads with the old, unshootable vortex; the floor played
afresh has the new one.

### The Intruder Alert

The wrong terminal sounds the alarm, and in the original that is all it does:
it raises the same one-frame noise a gunshot raises. Who reacts is decided the
way gunfire is -- an alien in an area connected to the player's through open
doors comes after its usual reaction delay, an alien behind a closed door hears
nothing, and an ambush alien (floor word 278, bosses included) usually stays
put: each frame of noise it hears is a 25-in-256 chance of coming looking after
a delay of half a second to two minutes, and sight still brings it at once.
That ambush rule now applies to gunfire as well, which used to leave ambushers
completely deaf. The port used to wake every alien on the floor at once instead.

Options > Gameplay > Intruder Alert keeps that as a choice: **Classic** is the
DOS behavior and the default; **Map-wide** lets the alarm through every door
and wall and changes nothing else, so ambushers and bosses are still judged by
the ambush rule. It follows the shotgun setting's rules: it applies to new
games, the host decides in multiplayer, saves keep their own, and demos and
older saves play Classic.

`tools/test_corridor7_intruder_alert.sh` covers both rules, the ambush draw and
the saved rule in a purpose-built map.

### The pause label

Corridor 7 has its own pause picture — VGAGRAPH chunk 72, 64×32, the word
"paused" in chrome — and it is now named `PAUSED` in `co7map.txt` and drawn
through the same path as Wolf3D's. It used to be stencilled out of the small
font, because the chunk was still under its numeric name and `TexMan("PAUSED")`
found nothing. A DOSBox capture of the CD release matches that picture at
exactly (128, 64), which is where the stock call already put it.

Rebuilding an upscaled asset pack after this change is worth doing: a pack built
earlier carries the picture under the old name `c7g0072`, which no longer
matches anything the game draws. The game says so on startup and leaves the
pause label at its original resolution.

### Upscaled assets

The game can draw a neural-network upscale of its own art instead of the
original 64×64 pages. Build the pack from your own data files — nothing derived
from the commercial release is distributed, so there is no pack to download:

```sh
tools/make_c7_upscaled_pk3.py --dir /path/to/game-data
```

That runs every wall, sprite and picture through Real-ESRGAN (downloading the
ncnn/Vulkan build on first use) and writes `c7_assets_upscaled.pk3` beside the
data files. The game finds it there, or beside the executable, and uses it
automatically; **Advanced Graphics → Upscaled Assets** switches between the two
copies without a restart, because both stay loaded. Deleting the pack is not
required to go back, and the original art is still needed either way.

The pack is all-or-nothing. It carries a manifest of every image the build set
out to write, and the game checks each one against what actually arrived — an
upscaler that dies partway through still leaves a loadable pk3, and half an
upscale looks worse than none. A pack that fails the check is refused whole,
named in the startup log, and shown in the menu as *Pack Incomplete*.

Upscaled assets and xBRZ are mutually exclusive: xBRZ looks for staircases to
smooth, and there are none left in art a network has already enlarged four
times. Turning either on turns the other off.

xBRZ enlarges the frame into the window, so it needs the frame to be smaller
than the window. *Auto* picks the factor that fills the window from whatever
Render Resolution is set. A fixed factor (2x to 6x) is a ceiling: it never
enlarges past the window, and choosing one at Native also lowers Render
Resolution to match (1/2 to 1/6), which is what makes it do anything. Until
GitHub #30 a fixed factor at Native enlarged every frame past the window and
shrank it back, which cost enough per frame to look like a frozen picture.

**Advanced Graphics → Menus & Screens** decides where both of them apply
(GitHub #73). *Filtered*, the default, is how it has always been. *Sharp* keeps
the title and credits, the menus, the loading, intermission, status and score
pages and the cinematics at their original pixels: xBRZ is skipped for those
frames, and the pack's pictures (which include the status bar art) go back to
the original while its walls and sprites stay upscaled. The game itself is
filtered either way. The config key is `C7FilterScreens`.

**Choosing a model matters more than anything else here**, and no single choice
is right for the whole game. Measured on Corridor 7's own art:

| | `realesrgan-x4plus` (default) | `realesr-animevideov3` |
|---|---|---|
| Flat color, hard geometry | keeps it — the SECURITY OFFICE sign stays yellow and legible | washes out, desaturates toward orange |
| Fine line work (stripes, drips) | crisp | smeared |
| Small bitmap text | rewrites it — ACCESS GRANTED became ACCE55 GRVNITED | survives, legible |
| Flat walls | invents film grain, which quantises to speckle | cleaner |

So the model is per group: `--model-walls`, `--model-sprites`,
`--model-graphics`, each defaulting to `--model`. Sprites and the full-screen
pages are what `realesrgan-x4plus` is good at, and they are the parts that come
out best.

**Nothing rescues five-pixel-tall bitmap text.** Any generative model guesses at
glyphs that small, and two automatic ways of detecting which tiles it ruined
were tried and both failed — they measure how much the model *changed* a tile,
which ranks a detailed tile it handled well above a sign it destroyed. So the
judgment is yours:

```sh
tools/make_c7_upscaled_pk3.py --dir /path/to/game-data --compare /tmp/c7compare
```

`--compare` writes an original-beside-upscaled strip for every image. Browse the
folder, note the names that came out worse, and rebuild with
`--keep c7w0009,c7w0030,...`. Kept lumps are left out of the pack *and* out of
its manifest, so the game keeps its own art for exactly those and still sees a
complete pack.

That review has already been done once for the default model, and its result is
`tools/c7_upscale_keep.txt` — 24 lumps, used automatically: the ACCESS GRANTED
and INTRUDER ALERT signs, the keypad panels, the status bar, the large HUD
digits, and the menu's LOAD/SAVE labels. Build with `--keep-file /dev/null` to
upscale everything anyway, and re-check with `--compare` if you change model,
because the list is specific to one.

Two notes for anyone rebuilding the pack:

* The upscaled art is quantised back into the 256-color palette on load. That
  is not a limitation to work around — Corridor 7 rewrites the palette for the
  infrared visor and for damage flashes, and art that had left the palette
  would stop responding to either. What survives quantisation is the resolution
  and the reshaped edges, which is the part that matters.
* Switching the pack on also raises **Texture Filter** to *Smooth* if it was on
  *Sharp*. Nearest sampling is right for the game's own 64×64 art, which the
  renderer nearly always magnifies, and wrong for art four times that size,
  where every wall is being reduced instead — point-sampling a reduction throws
  away most of the texels and picks different ones as the view moves, which is
  what turns the pack's detail into crawling speckle. A deliberate *Bilinear*
  choice is left alone.
* Wall pages that use index 255 as a transparency key (grates, force-field
  frames — 50 of the 256) are written as RGBA so their holes survive; the engine
  reads a hires wall's transparency from the PNG's alpha channel.

Launch through the normal IWAD picker or directly from the data directory:

```sh
ecwolf --data CO7 --nowait --tedlevel MAP01 --skill 2
```

To create a self-contained local release directory containing an optimized
ECWolf build and a copy of a legally owned installation:

```sh
tools/package_corridor7_release.sh /path/to/ecwolf-build \
    /path/to/CORR7CD /path/to/builds/release
/path/to/builds/release/run-corridor7.sh
```

The release directory contains commercial game data and must not be committed
or redistributed. The launcher keeps its configuration and saved games in the
release directory.

The packaged startup path (title/credits, menu, and starting MAP01) can be
tested with:

```sh
tools/test_corridor7_release_startup.sh /path/to/builds/release
```

For a repeatable development smoke test:

```sh
tools/test_corridor7.sh /path/to/ecwolf-build /path/to/CORR7CD
```

For the whole gate suite in one command — which is also what CI runs, see
[ci.md](ci.md):

```sh
tools/run_gates.sh -b /path/to/ecwolf-build -d /path/to/CORR7CD
```

For a representative campaign/bonus/archive-map validation:

```sh
tools/validate_corridor7_maps.sh /path/to/ecwolf-build /path/to/CORR7CD
```

Append an output directory and `--all` to load-check every map in the archive.

## Implemented support

- Bounds-checked, self-contained TED5 map loading for all 60 archived maps.
- Direct GFXTILES, VGAGRAPH, AUDIOHED/AUDIOT, executable-palette, wall,
  sprite, font, HUD, menu-cursor, sound-effect, and music resource exposure.
- Zero-based wall pages (`map wall ID - 1`) across the complete solid-wall
  range, including marker-104/105 masked overrides,
  Corridor 7 wall depth ramp and native-resolution-independent plane gradient
  (three-row shade progression with alternating four-pixel VGA groups), exact
  six-bit VGA palette expansion,
  solid and passable masked-wall behavior, collision-safe index-255-to-0
  normalization with freshly traced geometry behind transparent wall and door
  pixels, four-side transparency detection for auto-oriented doors (so masked
  faces remain transparent on either map axis while jambs remain opaque),
  unshaded C010 floor lamps, dedicated full-bright wall-lamp indices 15/254 and
  animated 208..239 light ramps and static 240..253 red/yellow indicators
  (applied in texture space at every output
  resolution), all four native wall/force-field palette cycles, four-frame
  in-place force-field and animated-wall openings, four sliding door types with
  automatic orientation,
  red/blue access cards, one-shot secret and utility pushwalls with correct
  secret accounting, four-frame retracting barriers, paired intralevel
  transporters, floor exits, ordinary and marker-99 bonus elevators, and the
  level-30/40 exit vortex.
- The executable's complete plane-1 dispatch table, including static objects,
  pickups, difficulty/direction actor variants, bosses, ignored markers, and
  the original sprite families.
- A Corridor 7 player, the released eight-weapon arsenal (including the
  Ithaca shotgun's secondary animation), persistent proximity mines with the
  executable-selected silver floor sprite, dropped under the player (GitHub
  #42), owner-safe arming (beyond 0xc350 of the owner on either axis, with the
  menus' beep, sample 33), triggering by the player, an alien or a projectile
  such as a plasma bolt within 0x9c40 (sample 1; GitHub #37, #49) -- hitscan
  weapons pass a mine by, as in DOS, where mines are not objects -- and
  the original's explosion (23720): three passes a frame apart, each rolling
  100 to 610 and halving it for every tile away, out to three tiles; the alien
  that set the mine off takes each roll in full on top, and the player who laid
  it is not spared (GitHub #56). All weapon pickups,
  ammunition/charge/health/armor items, non-wasteful health and ammunition
  pickup rules, monster combat, projectile attacks, score, event sounds, and
  native first-person weapon scaling. The original W+A+X equipment cheat and
  full-floor-plan pickup are supported.
- All eight weapons preserve the executable's 70 Hz frame cadence and support
  held-trigger refire. The Taser repeats its complete C746-C749 attack cycle.
  Refire branches occur after their visible frame instead
  of suppressing it, so the M-24 jiggle, M-343 barrel cycle, alternating alien
  muzzle flashes, and complete shotgun/disintegrator recovery sequences remain
  visible and repeat smoothly. Zero-duration movement/return pages are not
  inserted into firing sequences: the M-24 and most automatic alien weapons
  loop their final two firing pages, while the M-343 rapidly cycles all four.
  The plasma rifle emits the blue C706 traveling
  bolt from GFXTILES chunk 962 and its C707-C709 impact sequence, without
  borrowing the C738-C744 exit-vortex art. The native movement-pose table
  is separate from continuously rotating palette ramps. Walking and running
  alternate only each weapon family's base+4 moving pose and base+7 stationary
  pose, while the Taser scanner, plasma rangefinder, energy effects, and other
  instrument pixels continue animating at full brightness in dark rooms.
- The original status bar art, number placement, segmented color gauges,
  aliens-remaining counter, M-16 start selection and native weapon anchoring,
  stable full-bright timed notifications with their original one-pixel drop
  shadow, the clean opening splash,
  a Corridor 7-native text pause overlay (the game has no Wolf `PAUSED` art),
  original pixel-dissolve title transition, and paced fading credit sequence;
  episode and five rank choices (including randomized President placement),
  the documented 10/75/100/100-percent alien objective gate, body armor,
  normal/night/infrared visor modes and charge (the menu resets the visor
  palette on the way in — the modes rewrite the whole DAC rather than tinting
  the 3D view, so without that the menu came out green or red), infrared-revealed
  laser barriers and cloaked enemies, and electric wall IDs 6/14
  with their original palette shock, MAP01-MAP40 progression and victory, six routed bonus maps,
  the released per-floor hit/miss award, original loading/death/high-score
  pages, the rare non-counting C718-C725 red-skull taunt and its original
  ominous sound, and ECWolf save/load.
- The original graphical main menu: the full-screen menu picture (VGA chunk
  12) with its painted-in entries, the released 24x8 blinking arrow cursor at
  the original coordinates (x=56, item text tops 58/74/83/101/110/128/137/
  155/172), and the original entry wiring — NEW MISSION starts a game,
  ADJUST AUDIO/ADJUST VISUAL open the sound and display options, RETRIEVE/
  STORE MISSION load and save, RESUME/ABORT CURRENT MISSION return to or end
  the running game, HIGH SCORES shows the table, and EXIT BUILDING asks
  "Exit building?" in the original gray prompt window. Menu sounds follow a
  controlled DMA capture of the released game: every cursor move plays
  sample 9, activating an entry is silent, escaping back to the main menu
  plays 33, and the quit/confirm prompt announces itself with 31 with a
  silent cancel.
- Full-screen picture pages draw their text and cursor in the same stretched
  320x200 mapping as the picture itself, so the layouts hold at every window
  size. The menu arrow, the per-floor status report (values seated on the
  painted label rows at the colon column), the high-score page (large archive
  font, title/headers/all seven rows and the name-entry line at the executable's
  original positions), and the death report (large-font title, labels at x=80 every
  ten rows, values at x=240) were all verified against screenshots of the
  released game running in DOSBox.
- The executable palette is captured in memory when the game data is opened;
  palette changes across death, high scores, and title pages therefore do not
  depend on reopening `CORR7CD.EXE` through a later relative path.
- The executable's released campaign music selector, including its randomized
  late/bonus-floor behavior, with all 34 AdLib music chunks exposed directly
  from the original archive.
- Released per-rank enemy health tables and executable-derived object/state
  mappings for the complete CD bestiary. Unique behavior includes local
  Alioprobe/Eitak alerts, vulnerable Bandor camouflage morphs, the Eniram
  Boss and Tymok backing away from a close player, the melee-only Semaj, the Mechanoid's four-round volleys and
  footsteps (sample 2, heard only where the player's sound area is joined to
  its own, GitHub #33), permanently visible C653-C664 Eniram Boss versus cloaking
  C665-C689 ordinary Eniram, fast-dodging Tymok, Solrac's six-round volleys,
  and Tebazile's five fully animated forms. Sight and gunfire follow the
  original's line check: they pass marker-105 screens -- the electric fences,
  the girder trusses and some glass -- in both directions, and stop at
  marker-104 glass and closed force fields (GitHub #31). Active alien-world
  enemies can cross paired transporters. Audible projectiles, alien energy regeneration/capacity,
  persistent mines, and the level-30/40 exit-vortex behavior are retained.
  A transporter puts the player on the centre of the paired pad, facing that
  channel's fixed direction, and plays sample 13; it used to keep the player's
  offset from the pad they walked into, which landed them beside the far pad on
  the side they came from -- inside a wall for 56 of the game's pad entries
  (GitHub #65).
- Stateful access/alarm computers, health and ammunition dispensers, the
  single-use visor battery station (wall 93 becomes 94, adding 100 charge),
  the med bay whose blast shield sounds as it opens and whose medic pack
  flashes like a pickup (GitHub #35),
  and health chambers that turn the player toward the
  exit, immediately show their green-to-red meter, close the chamber door,
  heal from a persistent 100-point reservoir up to the current health
  maximum, and retain any unused charge.
  The remaining-power gradient fills the complete 42x5 recessed well in the
  original 48x32 panel and shares the panel's virtual-screen scaling.
  Electric contact comes from the released wall IDs 6 and
  14; the C010/C011 lightposts do not create an inferred beam or an elevator
  hazard. Secret walls visibly slide but, as in the original executable, do
  not play sample 46.
- Visor-dependent hazards: the wall-ID 6/14 energized barriers are visible
  in every visor mode, stay solid, and zap the player on contact — and again
  on every repeated contact — with sample 13, the DAC shock, and a flat 2
  points roughly twice per second while pressed against them (the executable
  subtracts those points directly, before rank and armor scaling). The
  strategy guide's "Infrared Invisible Barrier" is the laser barrier
  static pair, map objects 28 and 84 (the three-rod C006 sprite and the
  C062 energy ring; on MAP01 both traps are object 28, planted in the
  corridor pinch beside each yellow health-unit door). The executable's
  10-point invisible-barrier routine (`2f28:06d3`) keys on exactly those
  two object IDs. In the port, as in side-by-side DOSBox captures of the
  released game, the statics are drawn only under the infrared visor, and
  they never block movement; walking through the hidden beams deals the
  10-point damage through the standard rank/armor path roughly once per
  second while the player stays in the beam. The beam is the tile, not the
  sprite: the zap comes when the player's own tile holds one, and every zap is
  as loud as a gunshot (`mov [b3d7],1`), so it brings every alien in an area
  joined to the player's (GitHub #68). That includes standing still in
  one: the barrier is a volume, not a wall to lean on, so contact is retested
  every tic from the player's own Tick rather than only from TryMove — which
  is reached from Thrust and therefore only runs while an input is moving the
  player. Both paths share one cooldown, so the rate is the same either way.
  `tools/test_corridor7_laserdamage.sh` pins it by reading the LIFE gauge. The wall-73 family remains an ordinary always-visible marker-106
  retracting doorway. All decorative statics (the C010 posts, C011 rods,
  and C012 strands) and the 57/61 glass panes are plainly visible in every
  visor mode, exactly as a controlled DOSBox run of the released game
  shows; a diagnostic-mode probe of that run also reads runtime tile 0
  inside the wall-237 glass-assembly core, so the port erases that cell at
  load just as the DOS engine does. The wall-16 vertical bars remain an
  ordinary visible fence, and wall tiles 28/84 (unrelated sign/decor
  pages that merely share the objects' ID numbers) stay ordinary walls.

## Known deviations

This is a source-port compatibility implementation, not a cycle-accurate DOS
reimplementation. Released enemy health, weapon and alien damage, attack
sequences, weapon resource costs, music routing, map dispatch, and campaign
rules are reproduced; several movement, pain-chance and frame-timing
constants remain evidence-based reconstructions where the executable did not
yield an unambiguous value. Known combat differences: the original's pain
states can lead Ttocs, Otrebor and Eitak straight into an attack, where the
port returns them to the chase; its hit/miss page counts a long-range miss as
a hit; its alien plasma also splashes nearby actors; and its damage flash
flickers on a large hit, where the port's fades steadily. See
[github-issue-verification-2026-11-15.md](github-issue-verification-2026-11-15.md).
Known pickup differences: an Alien Charge Pack in the original also switches
back to the best alien weapon; and a health chamber drains its reserve a
little each frame where the port heals in one step. (A duplicate human weapon
with its ammunition full, refused here until GitHub #48, is now taken as in the
original.) See
[github-issue-verification-2026-11-17.md](github-issue-verification-2026-11-17.md).
Masked screens preserve collision while transparent columns
are composited with walls and actors at their actual depth. Native 104/105 glass
retains perpendicular corner faces and selects the first glass cell per view
ray, including its transparent texels; more distant glass does not show through
that cell. See `github-issue21-glass-review.md` for the native comparison and
current visual-review scope. Plane-1 masked-wall
configuration markers 86..88 are preserved distinctly, but their exact DOS
state differences remain unresolved. The ending, once listed here as the port's
own victory page with the original's MISSION HIT/MISS RATIO page missing, is now
the original's; see "The ending" above. Plane 2 contains
editor grouping values
on two released maps and has no observed runtime effect. Original demos,
network protocol, multiplayer rules, and other executable editions are
deferred. Support is limited to the supplied 250,776-byte CD/Steam executable
family.

### Not deviations: oddities the original has too

Some things in the port look like bugs and are not: they are what CORR7CD.EXE
does, kept because this is a reproduction. They are listed here so nobody
"fixes" them by accident.

**The hit/miss page runs off the screen.** After a bonus floor, BONUS LEVEL
HIT/MISS RATIO draws one 3x3 block per shot fired and per shot hit, 53 to a
row. The original's drawing routine (a552) has no limit: each full row moves
everything below it four pixels further down, and nothing checks the result
against the 200-line screen. With few shots the score line sits at y=120, so
there is room for 17 full rows between the two tallies -- the number of shots
fired over 53 plus the number of hits over 53, each rounded down. At 18 the
score line starts to leave the bottom of the screen, at 20 it is gone, at 25
the bonus line goes, and at 30 the accuracy line. In practice:

| Accuracy | Score line cut off from | Score line gone from |
| --- | --- | --- |
| 100% | about 480 shots | about 530 shots |
| 50% | about 640 shots | about 740 shots |
| 0% | about 950 shots | about 1060 shots |

The award is still paid in full; only the drawing is lost. The tallies
themselves never overlap the text, because each label is drawn twenty pixels
below the last row of the tally above it. The port draws the page from the same
arithmetic and simply does not draw what would fall below line 200. The layout
was matched against a DOS capture at 113 shots and 66 hits; the overflow is read
from the routine's code rather than from a DOS run at hundreds of shots, but the
code leaves no room for anything else. Rearranging the page -- smaller blocks,
a block per ten shots, or results moved up -- would be an invention, so none
of it is done. (The end-of-game MISSION HIT/MISS RATIO page avoids the problem
by drawing a block per hundred shots: it would take tens of thousands of shots
to push its results off.)

**The tallies count up only while a direction is held.** On both hit/miss pages
the original redraws the screen after every block and then calls Wolf3D's
`TicDelay(50)`, which returns at once unless a direction is held. So the page
normally appears complete, but a player holding an arrow key watches the tally
grow a block every 50 tics, and the rest appears the moment they let go. A DOS
run holding Right showed exactly that, and the port does the same.

**There is no victory page.** CORR7CD.EXE contains a "CONGRATULATIONS! You have
destroyed the vortex" screen, but nothing in it ever calls that routine. A won
game goes from MISSION HIT/MISS RATIO to the high scores, and skips even those
when the score does not rank. See "The ending" above.

**No menu music with CD audio.** See "On a CD there is no menu music, and that
is correct" below.

## The songs outside a level

Level music comes from the exact 36-entry schedule at `4557:0bd0`, and has
since that table was read out of the executable. Everything *else* -- the
title pages, the menu, the intermission, the high-score page -- pointed at
`C7MUS00`, all five of them, which is a placeholder rather than a finding.

The archive holds thirty-four songs. Measured out of AUDIOT by summing the
IMF delays at 700Hz:

| lump | seconds | used for |
| --- | --- | --- |
| C7MUS21 | 13.7 | intermission (the ending's report pages too), high scores |
| C7MUS19 | 16.5 | the menu |
| C7MUS03 | 21.9 | -- |
| C7MUS00 | 65.8 | the title and credit pages |
| (thirty others) | 30 – 173 | levels, by the schedule |

The three short ones are unmistakable: a minute-and-six title theme, a
seventeen-second menu loop and a fourteen-second intermission loop, matching
what the game is remembered as having. Nothing else is within eight seconds of
any of them -- the next shortest song is 21.9s and most run past a hundred, so
these are the only candidates for a screen you sit on briefly.

The fourteen-second loop covers the intermission -- the ending's report pages
included -- and the high scores. It was identified from its length; a guess that it was `C7MUS04` did not
survive measurement, that song running 153.6 seconds.

The title theme also started too early: before the Capstone logo and the story
cinematic rather than after them, so it played over their own dialogue from the
moment the game opened. It begins with the title pages now, which is what a
minute of music for a credits loop is for.

### On a CD there is no menu music, and that is correct

The song-start routine at `19f8:2769` has its whole body wrapped in
`if(cd_present == 0)`. With a disc in the drive the title, menu, intermission
and high-score songs simply do not play -- the routine returns immediately. The
CDPlay table has five entries, one zeroed and four real ones, and those four
are the in-game songs on physical tracks 3, 5, 7 and 9.

So silence in the menu under CD audio is the original's behavior, not a gap.
The short even-numbered tracks between the songs (six to eight seconds, track 2
among them) are lead-ins to the song that follows, not menu music.

### The floor's song does not follow you out

`StopMusic` deliberately leaves the disc playing: the soundtrack runs straight
through a floor change, the control panel and the pause key, and stopping it
there would restart the playlist every time somebody opened a menu. Leaving the
game entirely is the one place that has to say so outright, and did not -- so a
level's track played on underneath the menu, and then underneath the next
game's.

### Optional HUD and shotgun settings

In Options > Graphics, Full-screen Mini HUD supplies compact status at 100%
view size. Mini HUD Style selects Modern or Classic. Classic restores the
original view-21 layout, whose availability in DOS depends on free conventional
memory. Turning the mini HUD off restores the full status bar and its normal
view area immediately; turning it back on restores the full-screen compact
view. Deliberately smaller view sizes stay unchanged. Disabled-mini-HUD
settings from older configurations also restore the full bar on startup.
Mini HUD Score independently hides the compact score/frags field. It defaults
on, like a fresh DOS game; the original S key toggles that field. This setting
is available for both Classic and Modern compact styles.
Numeric Status Bar independently overlays exact health, armor,
ammunition, mines and visor values on the colored meters, including over-max
totals. It defaults off. These settings persist. Holding Show Status works at
full-screen view size in software and OpenGL.

Options > Gameplay > Shotgun Damage selects Classic, Minimum 50 or Minimum 100.
Classic remains the default and preserves native distance-dependent damage.
The optional minimum applies after distance calculation, to new games; the
menu shows the current mission's rule. The host decides in multiplayer, and
saves restore their own rule. Earlier enhanced saves/settings retain Minimum
50. Saves without a rule and legacy demos use Classic. Music/effects balance
remains unchanged pending original-game testing.

Options > Gameplay > Intruder Alert selects Classic or Map-wide, under the same
rules; see "The Intruder Alert" above.

Options > Gameplay > Alien Weapon Capacity selects Classic or Keep Higher, under
the same rules. Classic is DOS: picking up any alien weapon puts energy
capacity back to 100, even from above it (GiveWeapon, 13ec1). Keep Higher only
raises a capacity below 100 (GitHub #40).

Options > Gameplay > Original Map Errors selects Classic or Fixed, under the
same rules. Classic plays the shipped maps as they are. Fixed corrects known
errors in them, each of which is the same in DOS:

* floor 17: a lone wall block stops the secret pushwall at (13,2) a tile short,
  where it plugs the way to the secret (GitHub #51);
* floor 19: the perimeter exit at (25,61) is a wall (131) where every other
  floor has a door between the two lift panels (GitHub #60);
* floor 21: one orange crate (138) stands in the corridor at (48,34), the only
  wall in the game with a floor code under it (#60);
* floor 27: the perimeter exit's pushwall at (57,60) can only be pushed from the
  door side, which cannot be reached, and pushed from there it would block the
  corridor; Fixed makes it floor (#60);
* floor 20: the room at (58-59,4-13) is drawn grey on the inset map, because
  its floor uses the hidden-area code 259 the map setup greys; Fixed draws its
  25 cells as floor. Display only (#60).

Floor 30's perimeter cannot be reached in DOS either, and holds nothing; that is
the map, not an error. Fixed changes nothing until a new game starts.

A health chamber needs only its use panel (wall 35): CORR7CD.EXE registers
every such panel as a chamber when a floor loads, and closes an aperture door
only if one is there. Floor 16's corridor panels have none; the port used to
require one, and they did nothing (GitHub #53). A doorless chamber keeps its
reservoir on the panel's cell, turns the player away from the panel and heals
at once.

A force field will not switch back on while any part of a player or an alien is
in its doorway -- the body, not just its centre. The original refuses only for
aliens and objects, but its player moved a whole frame at a time and nearly
always stepped clear of a field closing on their shoulder; the port moves one
tic at a time, so the field sealed them in place until they opened it again
(GitHub #66).

A force-field door's state is its plane-1 marker, 106 while the barrier is up
and 107 once the aperture is open, and shots and sight pass only 107. Saves now
keep it. They used not to, so a reloaded open door came back drawn open and
walkable but stopping every shot, and using it opened it again rather than
closing it; older saves are repaired as they load (GitHub #58).

F8 saves to a slot of its own, listed as "Quicksave" (`quicksav.ecs`), without
asking, as DOS saves without asking; Options > Gameplay > Confirm Quick Save
brings the question back. F9 loads the quicksave, asking first. Saving and
loading say so on the message line, in the original's words: "Game Quicksave
saved." and "Game ... retrieved." (GitHub #54). Saves are
listed in the order they were made, so savegam10 follows savegam9 (GitHub #43,
#45). A weapon is always picked up, even a duplicate with its ammunition full,
as GetBonus never refuses one (GitHub #48).

Graphics > **Lighting** chooses how the world is shaded (GitHub #57).
**Original**, the default, is the original's own model, read out of
CORR7CD.EXE rather than tuned to look like it:

- Walls and sprites are darkened by whole palette steps, 0 to 16 of them,
  chosen from the projected height (`heightnumerator / (nx >> 8)` with the
  320-wide projection, 223232): the table at DS:c0a2 is 16 at height index 0
  and one less every five entries to 0 at 76. Walls index it with
  `height >> 3`, sprites with `height >> 1`, so a wall is unshaded inside
  about 1.4 tiles and at shade 11 by five, while sprites stay unshaded out to
  about five tiles -- which is why the original's aliens look fullbright at
  fighting range. A texel stepped to or past the first entry of its 24-entry
  ramp becomes black; indices 0-15 and 208-255 (the EGA block and every lamp)
  are never shaded. The weapon is drawn at shade 0.
- The muzzle flash adds 8 to the height index, and **Light Level** adds the
  original's 0-10 brightness (its `=` and `-` keys, kept in CONFIG.DAT; 0 in a
  fresh game). The visors change only the palette, as the original's do, so
  infrared shows what the shading leaves in a ramp's upper two thirds.
- The floor and ceiling are the original's screen-space pattern: two adjacent
  palette entries alternating in four-pixel groups, swapping every row and
  stepping one entry every three rows -- the ceiling darkening from the top of
  the view, the floor holding its darkest pair for 48 rows below the horizon
  before brightening toward you. The four colors per floor are MAPINFO's
  `C7Planes` (ceiling start and limit, floor start and limit): 38/18 and
  184/200 on most floors, red 76/66 and 66/76 or green 122/114 and 114/122 on
  MAP20-MAP26 and MAP29, as the executable sets them. A map pack that changes
  its flats without giving `C7Planes` after them keeps the Enhanced plane
  shading for those flats.

**Enhanced** is the light model the port used before: ECWolf's distance fade
tuned so MAP01 looked right, with the plane gradient reconstructed from
captures. Both renderers draw both models identically. The 3D view is the
original's 160 lines in either: the line ECWolf leaves above Wolfenstein's
status bar is not left black above Corridor 7's.

**Fullbright Sprites** draws aliens and props unshaded at any distance (GitHub
#47). **Red Access Card Icon** cycles the red card's status-bar icon in the red
ramp: in DOS it cycles blue, though the card lying in the world cycles red
(GitHub #46).
The status bar's card and floor-plan icons colour-cycle as in DOS (GitHub #44),
and dying with the visor on no longer tints the death page and menus (#41).

Ammo packs raise bullet capacity by 500, up to 999, without supplying rounds;
surplus packs are consumed as in DOS. Capacity survives save/load and travel.

The Adrenaline Boost raises the health *maximum* by 300, up to 999, and then
adds 300 health up to it (CORR7CD.EXE 13fd9). Medic packs, the med bays and the
health chambers all heal up to that maximum, so after a boost they work above
100 (GitHub #32). Each campaign floor puts the maximum back to 100 and caps
health at it, while wounded players keep their health; a same-floor save keeps
the boost.

Alien weapons come with no charge. Picking one up, new or a duplicate, sets the
energy capacity back to 100 (13ec1), and charge regenerates up to capacity two
points a frame once any weapon above the M-16 is owned. Lowering capacity never
lowers the charge: regeneration only stops while charge is at or above it, so
charge built up above 100 survives a new floor (216b4) and a new alien weapon.
The port used to cut charge to capacity every tic, which emptied it at every
elevator (GitHub #55). An Alien Charge Pack
adds 100 capacity, up to 999, and is left lying at 999 (140f6) (GitHub #34).
It never adds charge. Capacity is not on the HUD, and the charge gauge stops
at 100, so a pack picked up with charge above 100 shows nothing, and one picked
up below it fills the gauge to exactly 100 -- both as in DOS. An alien weapon
needs capacity as well as charge: one whose capacity is spent cannot be fired or
selected, whatever charge is left (2163:1a30). The port used to let it fire on
an empty capacity, which is how a capacity of zero went unnoticed (GitHub #67).
Each pack is used up as it is taken. Like every CustomInventory item without a
Use state, it goes away once its Pickup state succeeds, as in ZDoom; ECWolf
used to keep it in the inventory, which made every later pack a refused
duplicate that ran again each tic (GitHub #39).

Body armor adds 200 a suit and stops at 999; a suit found at 999 is still
picked up (13f7c, GitHub #38).
President uses its native fifth alien-health row, independently of Major's
shared population filter. Major's existing health row is unchanged.
